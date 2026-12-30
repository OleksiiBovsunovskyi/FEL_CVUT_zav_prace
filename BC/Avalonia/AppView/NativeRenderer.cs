using System.Numerics;
using System.Runtime.InteropServices;
using AppView.Editor.Model;

namespace AppView;

internal readonly record struct ExternalSlotHandles(
    IntPtr MemoryHandle,
    ulong MemorySize,
    ulong MemoryOffset,
    IntPtr RenderDoneSemaphoreHandle,
    IntPtr AvaloniaDoneSemaphoreHandle);

/// <summary>
/// Manages one native app thread and its Presentation Bridge C ABI callbacks.
/// </summary>
internal sealed class NativeRenderer : IDisposable
{
    private const string Library = "app";

    private IntPtr _app;
    private IntPtr _bridge;
    private IntPtr _editor;

    // Pinned delegate references kept alive for the lifetime of the native worker thread.
    private readonly EditorJsonCallback _onEditorObjects;
    private readonly EditorJsonCallback _onEditorProperties;
    private readonly EditorCallResultCallback _onEditorCallResult;
    private readonly LevelCallback _onLevelLoaded;
    private readonly LevelCallback _onLevelSaved;
    private readonly TargetsCreatedCallback _onTargetsCreated;
    private readonly TargetsDestroyedCallback _onTargetsDestroyed;
    private readonly PresentCallback _onPresent;
    private readonly ErrorCallback _onError;
    private readonly RendererStateCallback _onRendererState;

    static NativeRenderer()
    {
        NativeLibrary.SetDllImportResolver(typeof(NativeRenderer).Assembly, (name, _, _) =>
            name == Library ? NativeLibrary.Load(Path.Combine(RendererView.ResolveDataRoot(), Library+".dll")) : IntPtr.Zero);
    }

    public unsafe NativeRenderer(
        string dataRoot,
        string levelFile,
        uint width,
        uint height,
        byte[]? deviceUuid,
        Action<ExternalSlotHandles[], int, int> onTargetsCreated,
        Action onTargetsDestroyed,
        Action<uint> onPresent,
        Action<string> onError,
        Action<string> onRendererStateUpdated,
        Action<string> onEditorObjects,
        Action<string> onEditorProperties,
        Action<EditorRequestId, string> onEditorCallResult,
        Action<string, bool> onLevelLoaded,
        Action<string, bool> onLevelSaved)
    {
        _onEditorObjects = (_, jsonPtr) => onEditorObjects(Marshal.PtrToStringUTF8(jsonPtr) ?? string.Empty);
        _onEditorProperties = (_, jsonPtr) => onEditorProperties(Marshal.PtrToStringUTF8(jsonPtr) ?? string.Empty);
        _onEditorCallResult = (_, id, jsonPtr) =>
            onEditorCallResult(id, Marshal.PtrToStringUTF8(jsonPtr) ?? string.Empty);
        _onLevelLoaded = (_, filePtr, succeeded) =>
            onLevelLoaded(Marshal.PtrToStringUTF8(filePtr) ?? string.Empty, succeeded != 0);
        _onLevelSaved = (_, filePtr, succeeded) =>
            onLevelSaved(Marshal.PtrToStringUTF8(filePtr) ?? string.Empty, succeeded != 0);
        _onTargetsCreated = (_, targetsPtr) =>
        {
            if (targetsPtr == IntPtr.Zero) return;
            EngineTargetSet targetSet = *(EngineTargetSet*)targetsPtr;
            var slots = new ExternalSlotHandles[targetSet.SlotCount];
            var nativeSlots = (EngineExternalSlotHandles*)targetSet.Slots;
            for (int i = 0; i < slots.Length; i++)
            {
                EngineExternalSlotHandles s = nativeSlots[i];
                slots[i] = new ExternalSlotHandles(
                    s.MemoryHandle,
                    s.MemorySize,
                    s.MemoryOffset,
                    s.RenderDoneSemaphoreHandle,
                    s.AvaloniaDoneSemaphoreHandle);
            }
            onTargetsCreated(slots, (int)targetSet.Width, (int)targetSet.Height);
        };
        _onTargetsDestroyed = _ => onTargetsDestroyed();
        _onPresent = (_, slotIndex) => onPresent(slotIndex);
        _onError = (_, messagePtr) => onError(Marshal.PtrToStringUTF8(messagePtr) ?? "unknown native error");
        _onRendererState = (_, statePtr) =>
            onRendererStateUpdated(Marshal.PtrToStringUTF8(statePtr) ?? string.Empty);

        IntPtr rootUtf8 = Marshal.StringToCoTaskMemUTF8(dataRoot);
        IntPtr levelUtf8 = Marshal.StringToCoTaskMemUTF8(levelFile);
        try
        {
            fixed (byte* uuidPtr = deviceUuid)
            {
                var config = new AppStartConfig
                {
                    DataRoot = rootUtf8,
                    LevelFile = levelUtf8,
                    Width = width,
                    Height = height,
                    DeviceUuid = deviceUuid is { Length: 16 } ? (IntPtr)uuidPtr : IntPtr.Zero,
                    Callbacks = new EngineHostCallbacks
                    {
                        UserData = IntPtr.Zero,
                        OnTargetsCreated = Marshal.GetFunctionPointerForDelegate(_onTargetsCreated),
                        OnTargetsDestroyed = Marshal.GetFunctionPointerForDelegate(_onTargetsDestroyed),
                        OnPresent = Marshal.GetFunctionPointerForDelegate(_onPresent),
                        OnError = Marshal.GetFunctionPointerForDelegate(_onError),
                        OnRendererStateUpdated = Marshal.GetFunctionPointerForDelegate(_onRendererState),
                    },
                    EditorCallbacks = new EditorHostCallbacks
                    {
                        UserData = IntPtr.Zero,
                        OnObjects = Marshal.GetFunctionPointerForDelegate(_onEditorObjects),
                        OnProperties = Marshal.GetFunctionPointerForDelegate(_onEditorProperties),
                        OnCallResult = Marshal.GetFunctionPointerForDelegate(_onEditorCallResult),
                        OnLevelLoaded = Marshal.GetFunctionPointerForDelegate(_onLevelLoaded),
                        OnLevelSaved = Marshal.GetFunctionPointerForDelegate(_onLevelSaved),
                    }
                };

                IntPtr app = Start(ref config);
                if (app == IntPtr.Zero)
                    throw new InvalidOperationException(LastError());
                _bridge = Bridge(app);
                _editor = EditorChannel(app);
                _app = app;
            }
        }
        finally
        {
            Marshal.FreeCoTaskMem(rootUtf8);
            Marshal.FreeCoTaskMem(levelUtf8);
        }
    }

    public void ReleaseSlot(uint slotIndex)
    {
        IntPtr bridge = _bridge;
        if (bridge != IntPtr.Zero) ReleaseSlot(bridge, slotIndex);
    }

    /// <summary>Returns a presented slot that was never handed to the compositor; its RenderDone stays signalled.</summary>
    public void DiscardSlot(uint slotIndex)
    {
        IntPtr bridge = _bridge;
        if (bridge != IntPtr.Zero) DiscardSlot(bridge, slotIndex);
    }

    /// <summary>Reports a presented slot whose semaphores are in an unknown state; the engine recreates its targets.</summary>
    public void RejectSlot(uint slotIndex)
    {
        IntPtr bridge = _bridge;
        if (bridge != IntPtr.Zero) RejectSlot(bridge, slotIndex);
    }

    public void Resize(uint width, uint height)
    {
        IntPtr bridge = _bridge;
        if (bridge != IntPtr.Zero) Resize(bridge, width, height);
    }

    public void Key(byte ascii, bool down)
    {
        IntPtr bridge = _bridge;
        if (bridge != IntPtr.Zero) Key(bridge, ascii, down ? 1 : 0);
    }

    public void MouseMove(float dx, float dy)
    {
        IntPtr bridge = _bridge;
        if (bridge != IntPtr.Zero) MouseMove(bridge, dx, dy);
    }

    public void MouseWheel(float notches)
    {
        IntPtr bridge = _bridge;
        if (bridge != IntPtr.Zero) MouseWheel(bridge, notches);
    }

    public void EditorRequestObjects(ObjectsRevision known)
    {
        IntPtr editor = _editor;
        if (editor != IntPtr.Zero) EditorRequestObjects(editor, known);
    }

    public void EditorRequestProperties(ObjectHandle obj)
    {
        IntPtr editor = _editor;
        if (editor != IntPtr.Zero) EditorRequestProperties(editor, obj);
    }

    public void EditorSetBool(ObjectHandle obj, string property, bool value)
    {
        IntPtr editor = _editor;
        if (editor != IntPtr.Zero) EditorSetBool(editor, obj, property, value ? 1 : 0);
    }

    public void EditorSetInt(ObjectHandle obj, string property, int value)
    {
        IntPtr editor = _editor;
        if (editor != IntPtr.Zero) EditorSetInt(editor, obj, property, value);
    }

    public void EditorSetFloat(ObjectHandle obj, string property, float value)
    {
        IntPtr editor = _editor;
        if (editor != IntPtr.Zero) EditorSetFloat(editor, obj, property, value);
    }

    public void EditorSetEnum(ObjectHandle obj, string property, long value)
    {
        IntPtr editor = _editor;
        if (editor != IntPtr.Zero) EditorSetEnum(editor, obj, property, value);
    }

    public void EditorSetVec3(ObjectHandle obj, string property, Vector3 value)
    {
        IntPtr editor = _editor;
        if (editor != IntPtr.Zero) EditorSetVec3(editor, obj, property, value.X, value.Y, value.Z);
    }

    public void EditorSetQuat(ObjectHandle obj, string property, Quaternion value)
    {
        IntPtr editor = _editor;
        if (editor != IntPtr.Zero) EditorSetQuat(editor, obj, property, value.X, value.Y, value.Z, value.W);
    }

    public void EditorSetString(ObjectHandle obj, string property, string value)
    {
        IntPtr editor = _editor;
        if (editor != IntPtr.Zero) EditorSetString(editor, obj, property, value);
    }

    public void EditorCall(ObjectHandle obj, string function, EditorRequestId id)
    {
        IntPtr editor = _editor;
        if (editor != IntPtr.Zero) EditorCall(editor, obj, function, id);
    }

    public void EditorRename(ObjectHandle obj, string name)
    {
        IntPtr editor = _editor;
        if (editor != IntPtr.Zero) EditorRename(editor, obj, name);
    }

    /// <param name="file">full path of the level file</param>
    public void EditorSaveLevel(string file)
    {
        IntPtr editor = _editor;
        if (editor != IntPtr.Zero) EditorSaveLevel(editor, file);
    }

    public void Dispose()
    {
        IntPtr app = Interlocked.Exchange(ref _app, IntPtr.Zero);
        if (app == IntPtr.Zero) return;
        _bridge = IntPtr.Zero;
        _editor = IntPtr.Zero;
        Stop(app);
    }

    public static string LastError() => Marshal.PtrToStringUTF8(LastErrorPtr()) ?? "unknown error";

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void EditorJsonCallback(IntPtr userData, IntPtr json);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void EditorCallResultCallback(IntPtr userData, EditorRequestId id, IntPtr json);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void LevelCallback(IntPtr userData, IntPtr file, int succeeded);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void TargetsCreatedCallback(IntPtr userData, IntPtr targets);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void TargetsDestroyedCallback(IntPtr userData);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void PresentCallback(IntPtr userData, uint slotIndex);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void ErrorCallback(IntPtr userData, IntPtr message);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void RendererStateCallback(IntPtr userData, IntPtr newState);

    [StructLayout(LayoutKind.Sequential)]
    private struct EngineExternalSlotHandles
    {
        public IntPtr MemoryHandle;
        public ulong MemorySize;
        public ulong MemoryOffset;
        public IntPtr RenderDoneSemaphoreHandle;
        public IntPtr AvaloniaDoneSemaphoreHandle;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct EngineTargetSet
    {
        public uint SlotCount;
        public uint Width;
        public uint Height;
        public IntPtr Slots;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct EngineHostCallbacks
    {
        public IntPtr UserData;
        public IntPtr OnTargetsCreated;
        public IntPtr OnTargetsDestroyed;
        public IntPtr OnPresent;
        public IntPtr OnError;
        public IntPtr OnRendererStateUpdated;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct EditorHostCallbacks
    {
        public IntPtr UserData;
        public IntPtr OnObjects;
        public IntPtr OnProperties;
        public IntPtr OnCallResult;
        public IntPtr OnLevelLoaded;
        public IntPtr OnLevelSaved;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct AppStartConfig
    {
        public IntPtr DataRoot;
        public IntPtr LevelFile;
        public uint Width;
        public uint Height;
        public IntPtr DeviceUuid;
        public EngineHostCallbacks Callbacks;
        public EditorHostCallbacks EditorCallbacks;
    }

    [DllImport(Library, EntryPoint = "app_start", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr Start(ref AppStartConfig config);

    [DllImport(Library, EntryPoint = "app_stop", CallingConvention = CallingConvention.Cdecl)]
    private static extern void Stop(IntPtr app);

    [DllImport(Library, EntryPoint = "app_bridge", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr Bridge(IntPtr app);

    [DllImport(Library, EntryPoint = "app_editor", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr EditorChannel(IntPtr app);

    [DllImport(Library, EntryPoint = "engine_release_slot", CallingConvention = CallingConvention.Cdecl)]
    private static extern void ReleaseSlot(IntPtr bridge, uint slotIndex);

    [DllImport(Library, EntryPoint = "engine_discard_slot", CallingConvention = CallingConvention.Cdecl)]
    private static extern void DiscardSlot(IntPtr bridge, uint slotIndex);

    [DllImport(Library, EntryPoint = "engine_reject_slot", CallingConvention = CallingConvention.Cdecl)]
    private static extern void RejectSlot(IntPtr bridge, uint slotIndex);

    [DllImport(Library, EntryPoint = "engine_resize", CallingConvention = CallingConvention.Cdecl)]
    private static extern void Resize(IntPtr bridge, uint width, uint height);

    [DllImport(Library, EntryPoint = "engine_key", CallingConvention = CallingConvention.Cdecl)]
    private static extern void Key(IntPtr bridge, byte ascii, int down);

    [DllImport(Library, EntryPoint = "engine_mouse_move", CallingConvention = CallingConvention.Cdecl)]
    private static extern void MouseMove(IntPtr bridge, float dx, float dy);

    [DllImport(Library, EntryPoint = "engine_mouse_wheel", CallingConvention = CallingConvention.Cdecl)]
    private static extern void MouseWheel(IntPtr bridge, float notches);

    [DllImport(Library, EntryPoint = "editor_request_objects", CallingConvention = CallingConvention.Cdecl)]
    private static extern void EditorRequestObjects(IntPtr editor, ObjectsRevision known);

    [DllImport(Library, EntryPoint = "editor_request_properties", CallingConvention = CallingConvention.Cdecl)]
    private static extern void EditorRequestProperties(IntPtr editor, ObjectHandle obj);

    [DllImport(Library, EntryPoint = "editor_set_bool", CallingConvention = CallingConvention.Cdecl)]
    private static extern void EditorSetBool(
        IntPtr editor, ObjectHandle obj, [MarshalAs(UnmanagedType.LPUTF8Str)] string property, int value);

    [DllImport(Library, EntryPoint = "editor_set_int", CallingConvention = CallingConvention.Cdecl)]
    private static extern void EditorSetInt(
        IntPtr editor, ObjectHandle obj, [MarshalAs(UnmanagedType.LPUTF8Str)] string property, int value);

    [DllImport(Library, EntryPoint = "editor_set_float", CallingConvention = CallingConvention.Cdecl)]
    private static extern void EditorSetFloat(
        IntPtr editor, ObjectHandle obj, [MarshalAs(UnmanagedType.LPUTF8Str)] string property, float value);

    [DllImport(Library, EntryPoint = "editor_set_enum", CallingConvention = CallingConvention.Cdecl)]
    private static extern void EditorSetEnum(
        IntPtr editor, ObjectHandle obj, [MarshalAs(UnmanagedType.LPUTF8Str)] string property, long value);

    [DllImport(Library, EntryPoint = "editor_set_vec3", CallingConvention = CallingConvention.Cdecl)]
    private static extern void EditorSetVec3(
        IntPtr editor, ObjectHandle obj, [MarshalAs(UnmanagedType.LPUTF8Str)] string property,
        float x, float y, float z);

    [DllImport(Library, EntryPoint = "editor_set_quat", CallingConvention = CallingConvention.Cdecl)]
    private static extern void EditorSetQuat(
        IntPtr editor, ObjectHandle obj, [MarshalAs(UnmanagedType.LPUTF8Str)] string property,
        float x, float y, float z, float w);

    [DllImport(Library, EntryPoint = "editor_set_string", CallingConvention = CallingConvention.Cdecl)]
    private static extern void EditorSetString(
        IntPtr editor, ObjectHandle obj, [MarshalAs(UnmanagedType.LPUTF8Str)] string property,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string value);

    [DllImport(Library, EntryPoint = "editor_call", CallingConvention = CallingConvention.Cdecl)]
    private static extern void EditorCall(
        IntPtr editor, ObjectHandle obj, [MarshalAs(UnmanagedType.LPUTF8Str)] string function, EditorRequestId id);

    [DllImport(Library, EntryPoint = "editor_rename", CallingConvention = CallingConvention.Cdecl)]
    private static extern void EditorRename(
        IntPtr editor, ObjectHandle obj, [MarshalAs(UnmanagedType.LPUTF8Str)] string name);

    [DllImport(Library, EntryPoint = "editor_save_level", CallingConvention = CallingConvention.Cdecl)]
    private static extern void EditorSaveLevel(IntPtr editor, [MarshalAs(UnmanagedType.LPUTF8Str)] string file);

    [DllImport(Library, EntryPoint = "engine_last_error",CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr LastErrorPtr();
}
