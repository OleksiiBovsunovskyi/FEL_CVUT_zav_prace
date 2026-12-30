using System.Runtime.InteropServices;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Media;
using Avalonia.Platform;
using Avalonia.Rendering.Composition;
using Avalonia.Threading;
using AppView.Editor.Model;

namespace AppView;

/// <summary>
/// Composites GPU-shared frames from the native renderer and forwards keys and pointer motion while focused.
/// Clicking captures the cursor; Tab, focus loss, or window deactivation releases it.
/// Other controls can be placed over it.
/// </summary>
public sealed class RendererView : Control
{
    private const int VkImageLayoutShaderReadOnlyOptimal = 5;
    private const int ImportPollMilliseconds = 50;

    private sealed class ImportedSlot
    {
        public required ICompositionImportedGpuImage Image { get; init; }
        public required ICompositionImportedGpuSemaphore RenderDone { get; init; }
        public required ICompositionImportedGpuSemaphore AvaloniaDone { get; init; }
        public Task? PendingUpdate { get; set; }

        public Task ImportCompleted => Task.WhenAll(
            Image.ImportCompleted, RenderDone.ImportCompleted, AvaloniaDone.ImportCompleted);

        public Task DisposeAsync() => Task.WhenAll(
            Image.DisposeAsync().AsTask(),
            RenderDone.DisposeAsync().AsTask(),
            AvaloniaDone.DisposeAsync().AsTask());
    }

    /// <summary>
    /// Imported slots of one engine target set and the hand-over of its frames to the compositor.
    /// One slot at a time is with the compositor; the newest frame presented meanwhile waits in <see cref="WaitingSlot"/>.
    /// </summary>
    private sealed class TargetSet(ImportedSlot[] slots)
    {
        public ImportedSlot[] Slots { get; } = slots;

        /// <summary>Index of the newest presented slot that has not been handed to the compositor.</summary>
        public uint? WaitingSlot { get; set; }

        /// <summary>True from posting a hand-over to the UI thread until the compositor has finished with its slot.</summary>
        public bool HandOverActive { get; set; }
    }

    /// <summary>Guards <see cref="_targets"/> and its members.</summary>
    private readonly object _targetsLock = new();
    private TargetSet? _targets;
    private ICompositionGpuInterop? _interop;
    private CompositionDrawingSurface? _surface;
    private CompositionSurfaceVisual? _surfaceVisual;
    private PixelSize _requested;
    private string? _error;
    private volatile bool _attached;
    private volatile bool _detaching;
    private bool _firstPresentLogged;
    private bool _cursorCaptured;
    private PixelPoint _captureCenter;
    private Window? _window;
    private readonly HashSet<byte> _keysDown = new();
    private EditorClient? _editor;

    public RendererView()
    {
        Focusable = true;
        ClipToBounds = true;
        Options = new EditorModel(CreateRenderer, StartLevel);
    }

    /// <summary>Folder holding app.dll, Shaders and Assets. Set before the first view is shown.</summary>
    public static string? DataRoot { get; set; }

    /// <summary>Full path of the level file loaded at start. Set before the first view is created.</summary>
    public static string StartLevel { get; set; } = "";

    /// <summary>Text of the failure that stopped the renderer, null while it runs.</summary>
    public string? Error => _error;

    /// <summary>Whether the view currently captures the OS cursor for relative pointer deltas.</summary>
    public bool IsCursorCaptured => _cursorCaptured;

    /// <summary>Raised on the UI thread whenever <see cref="IsCursorCaptured"/> changes.</summary>
    public event Action<bool>? CursorCapturedChanged;

    /// <summary>Raised on the UI thread when the native renderer reports a new state description.</summary>
    public event Action<string>? RendererStateUpdated;

    /// <summary>Starts and stops this view's renderer.</summary>
    public EditorModel Options { get; }

    /// <summary>Editor channel of the running renderer, null before it starts and after the view detaches.</summary>
    public EditorClient? Editor => _editor;

    /// <summary>Raised on the UI thread each time a renderer has started and <see cref="Editor"/> is set.</summary>
    public event Action<EditorClient>? EditorAvailable;

    internal static string ResolveDataRoot() =>
        DataRoot ?? Environment.GetEnvironmentVariable("APP_DATA_ROOT") ?? AppContext.BaseDirectory;

    protected override void OnAttachedToVisualTree(VisualTreeAttachmentEventArgs e)
    {
        base.OnAttachedToVisualTree(e);
        _detaching = false;
        _attached = true;
        _window = TopLevel.GetTopLevel(this) as Window;
        if (_window is not null) _window.Deactivated += OnWindowDeactivated;
        _ = InitializeInteropAsync();
    }

    protected override void OnDetachedFromVisualTree(VisualTreeAttachmentEventArgs e)
    {
        _detaching = true;
        _attached = false;
        ReleaseCursor();
        if (_window is not null)
        {
            _window.Deactivated -= OnWindowDeactivated;
            _window = null;
        }
        DisposeSlotsOnUiThread();
        Options.StopRenderer();
        _editor = null;
        ElementComposition.SetElementChildVisual(this, null);
        _surfaceVisual = null;
        _surface?.Dispose();
        _surface = null;
        _interop = null;
        base.OnDetachedFromVisualTree(e);
    }

    protected override Size ArrangeOverride(Size finalSize)
    {
        Size arranged = base.ArrangeOverride(finalSize);
        if (_surfaceVisual is not null)
            _surfaceVisual.Size = new Vector(arranged.Width, arranged.Height);

        PixelSize pixels = PixelSizeFor(arranged);
        if (Options.Renderer is null && _interop is not null && pixels.Width > 0 && pixels.Height > 0)
            Dispatcher.UIThread.Post(StartRenderer);
        else if (Options.Renderer is { } renderer && pixels.Width > 0 && pixels.Height > 0 && pixels != _requested)
        {
            renderer.Resize((uint)pixels.Width, (uint)pixels.Height);
            _requested = pixels;
        }
        return arranged;
    }

    private async Task InitializeInteropAsync()
    {
        try
        {
            Compositor? compositor = ElementComposition.GetElementVisual(this)?.Compositor;
            if (compositor is null)
                throw new InvalidOperationException("Avalonia Compositor is unavailable.");

            ICompositionGpuInterop? interop = await compositor.TryGetCompositionGpuInterop();
            if (interop is null)
                throw new InvalidOperationException("Avalonia GPU interop is unavailable (Vulkan backend required).");

            if (!interop.SupportedImageHandleTypes.Contains(KnownPlatformGraphicsExternalImageHandleTypes.VulkanOpaqueNtHandle) ||
                !interop.SupportedSemaphoreTypes.Contains(KnownPlatformGraphicsExternalSemaphoreHandleTypes.VulkanOpaqueNtHandle))
            {
                throw new InvalidOperationException(
                    $"Avalonia backend does not support VulkanOpaqueNtHandle. Images: [{string.Join(", ", interop.SupportedImageHandleTypes)}], Semaphores: [{string.Join(", ", interop.SupportedSemaphoreTypes)}].");
            }

            if (!_attached) return;

            _interop = interop;
            _surface = compositor.CreateDrawingSurface();
            _surfaceVisual = compositor.CreateSurfaceVisual();
            _surfaceVisual.Surface = _surface;
            _surfaceVisual.Size = new Vector(Bounds.Width, Bounds.Height);
            ElementComposition.SetElementChildVisual(this, _surfaceVisual);

            PixelSize initial = PixelSizeFor(Bounds.Size);
            if (initial.Width > 0 && initial.Height > 0)
                StartRenderer();
            else
                InvalidateArrange();
        }
        catch (Exception ex)
        {
            _error = ex.Message;
            await Console.Error.WriteLineAsync($"RendererView init failed: {ex}");
        }
    }


    private void StartRenderer()
    {
        PixelSize size = PixelSizeFor(Bounds.Size);
        if (Options.Renderer is not null || _interop is null || !_attached || size.Width <= 0 || size.Height <= 0)
            return;
        Options.StartRenderer();
    }


    private NativeRenderer? CreateRenderer(string levelFile)
    {
        try
        {
            if (_interop is not { } interop) throw new InvalidOperationException("Avalonia GPU interop is unavailable.");
            PixelSize size = PixelSizeFor(Bounds.Size);
            if (size.Width > 0 && size.Height > 0) _requested = size;
            Console.Error.WriteLine(
                $"RendererView: starting renderer at {_requested.Width}x{_requested.Height}, {MillisecondsSinceProcessStart()} ms after process start");
            var renderer = new NativeRenderer(
                ResolveDataRoot(),
                levelFile,
                (uint)_requested.Width,
                (uint)_requested.Height,
                interop.DeviceUuid,
                OnTargetsCreated,
                OnTargetsDestroyed,
                OnPresent,
                OnNativeError,
                OnRendererStateUpdated,
                OnEditorObjects,
                OnEditorProperties,
                OnEditorCallResult,
                OnLevelLoaded,
                OnLevelSaved);
            _error = null;
            _editor = new EditorClient(renderer);
            EditorAvailable?.Invoke(_editor);
            return renderer;
        }
        catch (Exception ex)
        {
            OnNativeError(ex.Message);
            return null;
        }
    }

    /**
     * Imports the slots and blocks the native thread until every import has completed.
     * @note The engine closes the handles once this returns.
     */
    private void OnTargetsCreated(ExternalSlotHandles[] handles, int width, int height)
    {
        if (_detaching) return;
        ImportedSlot[] imported = Dispatcher.UIThread.Invoke(() => ImportSlotsOnUiThread(handles, width, height));
        WaitForImports(imported);
    }

    /**
     * Blocks until every object of the slots is imported, the import failed, or the view detaches.
     */
    private void WaitForImports(ImportedSlot[] slots)
    {
        Task imports = Task.WhenAll(slots.Select(slot => slot.ImportCompleted));
        try
        {
            while (!imports.Wait(ImportPollMilliseconds))
                if (_detaching) return;
        }
        catch (AggregateException ex)
        {
            Console.Error.WriteLine($"RendererView: slot import failed: {ex.InnerException}");
        }
    }

    private ImportedSlot[] ImportSlotsOnUiThread(ExternalSlotHandles[] handles, int width, int height)
    {
        ICompositionGpuInterop? interop = _interop;
        if (interop is null || _detaching) return [];

        var imported = new ImportedSlot[handles.Length];
        for (int i = 0; i < handles.Length; i++)
        {
            ExternalSlotHandles slot = handles[i];
            var imageProps = new PlatformGraphicsExternalImageProperties
            {
                Width = width,
                Height = height,
                Format = PlatformGraphicsExternalImageFormat.B8G8R8A8UNorm,
                MemorySize = slot.MemorySize,
                MemoryOffset = slot.MemoryOffset,
                TopLeftOrigin = true,
                VulkanProperties = new PlatformGraphicsExternalImageVulkanProperties
                {
                    Layout = VkImageLayoutShaderReadOnlyOptimal
                }
            };

            ICompositionImportedGpuImage image = interop.ImportImage(
                new PlatformHandle(slot.MemoryHandle, KnownPlatformGraphicsExternalImageHandleTypes.VulkanOpaqueNtHandle),
                imageProps);
            ICompositionImportedGpuSemaphore renderDone = interop.ImportSemaphore(
                new PlatformHandle(slot.RenderDoneSemaphoreHandle, KnownPlatformGraphicsExternalSemaphoreHandleTypes.VulkanOpaqueNtHandle));
            ICompositionImportedGpuSemaphore avaloniaDone = interop.ImportSemaphore(
                new PlatformHandle(slot.AvaloniaDoneSemaphoreHandle, KnownPlatformGraphicsExternalSemaphoreHandleTypes.VulkanOpaqueNtHandle));

            imported[i] = new ImportedSlot
            {
                Image = image,
                RenderDone = renderDone,
                AvaloniaDone = avaloniaDone
            };
        }

        lock (_targetsLock)
            _targets = new TargetSet(imported);
        return imported;
    }

    private void OnTargetsDestroyed()
    {
        if (_detaching) return;
        Dispatcher.UIThread.Invoke(DisposeSlotsOnUiThread);
    }

    /**
     * Detaches the current target set; each slot is disposed once its pending compositor update has finished.
     * @note Pending updates complete on a later composition pass, which needs the UI thread to be free.
     */
    private void DisposeSlotsOnUiThread()
    {
        ImportedSlot[] oldSlots;
        lock (_targetsLock)
        {
            oldSlots = _targets?.Slots ?? [];
            _targets = null;
        }

        TaskScheduler uiScheduler = TaskScheduler.FromCurrentSynchronizationContext();
        foreach (ImportedSlot slot in oldSlots)
        {
            Task pending = slot.PendingUpdate ?? Task.CompletedTask;
            _ = pending.ContinueWith(
                _ => slot.DisposeAsync(),
                CancellationToken.None,
                TaskContinuationOptions.None,
                uiScheduler).Unwrap();
        }
    }

    private static long MillisecondsSinceProcessStart() =>
        (long)(DateTime.Now - System.Diagnostics.Process.GetCurrentProcess().StartTime).TotalMilliseconds;

    /**
     * Makes the slot the one waiting for the compositor and discards the slot it replaces.
     * Called on the native thread right after the present is submitted, so _targets holds the presented target set.
     */
    private void OnPresent(uint slotIndex)
    {
        TargetSet? targets;
        bool startHandOver = false;
        lock (_targetsLock)
        {
            targets = _detaching || slotIndex >= _targets?.Slots.Length ? null : _targets;
            if (targets is not null)
            {
                if (targets.WaitingSlot is { } replaced) Options.Renderer?.DiscardSlot(replaced);
                targets.WaitingSlot = slotIndex;
                startHandOver = !targets.HandOverActive;
                targets.HandOverActive = true;
            }
        }

        if (targets is null)
        {
            Options.Renderer?.RejectSlot(slotIndex);
            return;
        }

        if (!_firstPresentLogged)
        {
            _firstPresentLogged = true;
            Console.Error.WriteLine($"RendererView: first frame presented {MillisecondsSinceProcessStart()} ms after process start");
        }

        if (startHandOver) PostHandOver(targets);
    }

    private void PostHandOver(TargetSet targets) =>
        Dispatcher.UIThread.Post(() => HandOverWaitingSlot(targets), DispatcherPriority.Render);

    /**
     * Hands the waiting slot's image to the compositor.
     * @note A slot of a destroyed target set is neither handed over nor released; the engine reset its slots on recreation.
     */
    private void HandOverWaitingSlot(TargetSet targets)
    {
        uint slotIndex;
        lock (_targetsLock)
        {
            if (!ReferenceEquals(_targets, targets) || targets.WaitingSlot is not { } waiting) return;
            targets.WaitingSlot = null;
            slotIndex = waiting;
        }

        CompositionDrawingSurface? surface = _surface;
        if (_detaching || surface is null)
        {
            Options.Renderer?.RejectSlot(slotIndex);
            return;
        }

        ImportedSlot slot = targets.Slots[slotIndex];
        Task update = surface.UpdateWithSemaphoresAsync(slot.Image, slot.RenderDone, slot.AvaloniaDone);
        slot.PendingUpdate = update;

        _ = update.ContinueWith(
            t => FinishHandOver(targets, slotIndex, t),
            CancellationToken.None,
            TaskContinuationOptions.ExecuteSynchronously,
            TaskScheduler.Default);
    }

    /**
     * Releases the slot once the compositor signalled AvaloniaDone and starts the hand-over of the waiting slot.
     * A slot whose update faulted is rejected: its RenderDone and AvaloniaDone were not consumed.
     */
    private void FinishHandOver(TargetSet targets, uint slotIndex, Task update)
    {
        if (update.IsFaulted)
            Console.Error.WriteLine($"UpdateWithSemaphoresAsync faulted: {update.Exception}");

        bool handOverNext;
        lock (_targetsLock)
        {
            if (!ReferenceEquals(_targets, targets)) return;
            if (update.IsFaulted)
            {
                Options.Renderer?.RejectSlot(slotIndex);
                return;
            }
            Options.Renderer?.ReleaseSlot(slotIndex);
            handOverNext = targets.WaitingSlot is not null;
            targets.HandOverActive = handOverNext;
        }
        if (handOverNext) PostHandOver(targets);
    }

    public override void Render(DrawingContext context)
    {
        context.FillRectangle(Brushes.Transparent, new Rect(Bounds.Size));
    }

    private void OnNativeError(string message)
    {
        _error = message;
        Console.Error.WriteLine($"Native renderer error: {message}");
        Dispatcher.UIThread.Post(() =>
        {
            InvalidateVisual();
            Options.ReceiveError(message);
        });
    }

    private void OnEditorObjects(string json)
    {
        if (_detaching) return;
        Dispatcher.UIThread.Post(() =>
        {
            if (_detaching) return;
            _editor?.ReceiveObjectsJson(json);
        });
    }

    private void OnEditorProperties(string json)
    {
        if (_detaching) return;
        Dispatcher.UIThread.Post(() =>
        {
            if (_detaching) return;
            _editor?.ReceivePropertiesJson(json);
        });
    }

    private void OnEditorCallResult(EditorRequestId id, string json)
    {
        if (_detaching) return;
        Dispatcher.UIThread.Post(() =>
        {
            if (_detaching) return;
            _editor?.ReceiveCallResultJson(id, json);
        });
    }

    private void OnLevelLoaded(string file, bool succeeded)
    {
        if (_detaching) return;
        Dispatcher.UIThread.Post(() =>
        {
            if (_detaching) return;
            Options.ReceiveLevelLoaded(file, succeeded);
        });
    }

    private void OnLevelSaved(string file, bool succeeded)
    {
        if (_detaching) return;
        Dispatcher.UIThread.Post(() =>
        {
            if (_detaching) return;
            Options.ReceiveLevelSaved(file, succeeded);
        });
    }

    private void OnRendererStateUpdated(string state)
    {
        if (_detaching || RendererStateUpdated is null) return;
        Dispatcher.UIThread.Post(() =>
        {
            if (_detaching) return;
            RendererStateUpdated?.Invoke(state);
        });
    }

    private void OnWindowDeactivated(object? sender, EventArgs e) => ReleaseCursor();

    private void CaptureCursor()
    {
        if (_cursorCaptured || Bounds.Width <= 0 || Bounds.Height <= 0) return;

        PixelPoint topLeft = this.PointToScreen(new Point(0, 0));
        PixelPoint bottomRight = this.PointToScreen(new Point(Bounds.Width, Bounds.Height));
        _captureCenter = new PixelPoint((topLeft.X + bottomRight.X) / 2, (topLeft.Y + bottomRight.Y) / 2);

        var rect = new Win32Rect(topLeft.X, topLeft.Y, bottomRight.X, bottomRight.Y);
        ClipCursor(ref rect);
        SetCursorPos(_captureCenter.X, _captureCenter.Y);
        Cursor = new Cursor(StandardCursorType.None);
        _cursorCaptured = true;
        CursorCapturedChanged?.Invoke(true);
    }

    private void ReleaseCursor()
    {
        if (!_cursorCaptured) return;
        _cursorCaptured = false;
        Cursor = Cursor.Default;
        ClipCursor(IntPtr.Zero);
        CursorCapturedChanged?.Invoke(false);
    }

    private PixelSize PixelSizeFor(Size logicalSize)
    {
        double scale = TopLevel.GetTopLevel(this)?.RenderScaling ?? 1.0;
        return new PixelSize((int)Math.Ceiling(logicalSize.Width * scale), (int)Math.Ceiling(logicalSize.Height * scale));
    }

    private static byte? AsciiOf(Key key) =>
        key is >= Key.A and <= Key.Z ? (byte)('A' + (key - Key.A)) : null;

    protected override void OnKeyDown(KeyEventArgs e)
    {
        base.OnKeyDown(e);
        if (e.Key == Key.Tab && _cursorCaptured)
        {
            ReleaseCursor();
            e.Handled = true;
            return;
        }
        if (AsciiOf(e.Key) is not { } ascii) return;
        if (_keysDown.Add(ascii)) Options.Renderer?.Key(ascii, true);
        e.Handled = true;
    }

    protected override void OnKeyUp(KeyEventArgs e)
    {
        base.OnKeyUp(e);
        if (AsciiOf(e.Key) is not { } ascii) return;
        if (_keysDown.Remove(ascii)) Options.Renderer?.Key(ascii, false);
        e.Handled = true;
    }

    protected override void OnLostFocus(FocusChangedEventArgs e)
    {
        base.OnLostFocus(e);
        ReleaseCursor();
        foreach (byte ascii in _keysDown) Options.Renderer?.Key(ascii, false);
        _keysDown.Clear();
    }

    protected override void OnPointerPressed(PointerPressedEventArgs e)
    {
        base.OnPointerPressed(e);
        Focus();
        if (!e.GetCurrentPoint(this).Properties.IsLeftButtonPressed) return;
        CaptureCursor();
        e.Handled = true;
    }

    protected override void OnPointerMoved(PointerEventArgs e)
    {
        base.OnPointerMoved(e);
        if (!_cursorCaptured) return;
        PixelPoint screenPos = this.PointToScreen(e.GetPosition(this));
        int dx = screenPos.X - _captureCenter.X;
        int dy = screenPos.Y - _captureCenter.Y;
        if (dx == 0 && dy == 0) return;
        Options.Renderer?.MouseMove(dx, dy);
        SetCursorPos(_captureCenter.X, _captureCenter.Y);
    }

    protected override void OnPointerWheelChanged(PointerWheelEventArgs e)
    {
        base.OnPointerWheelChanged(e);
        if (e.Delta.Y == 0) return;
        Options.Renderer?.MouseWheel((float)e.Delta.Y);
        e.Handled = true;
    }

    [StructLayout(LayoutKind.Sequential)]
    private readonly struct Win32Rect(int left, int top, int right, int bottom)
    {
        public readonly int Left = left;
        public readonly int Top = top;
        public readonly int Right = right;
        public readonly int Bottom = bottom;
    }

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool SetCursorPos(int x, int y);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool ClipCursor(ref Win32Rect rect);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool ClipCursor(IntPtr rect);
}
