namespace AppView.Editor.Model;
/// <summary>
/// Model for the editor and its options;
/// </summary>
public sealed class EditorModel
{
    /// <summary>
    /// Creates new renderer, with level specified. 
    /// </summary>
    private readonly Func<string, NativeRenderer?> _createRenderer;
    /// <summary>
    /// Currently running renderer instance or null 
    /// </summary>
    private NativeRenderer? _renderer;
    private string _currentLevel;

    /// <param name="createRenderer">starts a renderer with the level file at a full path;
    ///  returns null after reporting a failure</param>
    /// <param name="startLevel">full path of the level file the first renderer loads</param>
    internal EditorModel(Func<string, NativeRenderer?> createRenderer, string startLevel)
    {
        _createRenderer = createRenderer;
        _currentLevel = startLevel;
    }

    /// <summary>Raised when a level load ends, with the full path of its file; empty when the load failed.</summary>
    public event Action<string>? LevelLoaded;
    /// <summary>Raised when a level save ends, with the full path of its file; empty when the save failed.</summary>
    public event Action<string>? LevelSaved;
    /// <summary>Raised with the error that stopped the renderer.</summary>
    public event Action<string>? RendererFailed;

    /// <summary>Full path of the level file loading, loaded or last saved; empty after a failed load.</summary>
    public string CurrentLevel => _currentLevel;

    public bool IsLoadingLevel { get; private set; }
    /// <summary>
    /// Null when renderer is not running. 
    /// </summary>
    internal NativeRenderer? Renderer => _renderer;

    /// <summary>
    /// Queues a save to the specified file, creating or replacing it.
    /// </summary>
    /// <param name="file">full path of the level file</param>
    /// <returns>false when no renderer runs</returns>
    public bool SaveLevel(string file)
    {
        if (_renderer is null) return false;
        _renderer.EditorSaveLevel(file);
        return true;
    }

    /// <summary>
    /// Stops the renderer, then starts a new one with the level file.
    /// Does nothing while a level is loading.
    /// </summary>
    /// <param name="file">full path of the level file</param>
    public async Task LoadLevel(string file)
    {
        if (IsLoadingLevel) return;
        IsLoadingLevel = true;
        _currentLevel = file;

        NativeRenderer? previous = _renderer;
        // The render thread needs a free UI thread to finish.
        if (previous is not null) await Task.Run(previous.Dispose);
        if (ReferenceEquals(_renderer, previous)) StartRenderer();
    }

    /// <summary>Starts a renderer with <see cref="CurrentLevel"/>.</summary>
    internal void StartRenderer()
    {
        IsLoadingLevel = true;
        _renderer = _createRenderer(_currentLevel);
    }

    internal void StopRenderer()
    {
        NativeRenderer? renderer = _renderer;
        _renderer = null;
        renderer?.Dispose();
    }

    /// Callbacks for the renderer.
    /// 
    internal void ReceiveLevelLoaded(string file, bool succeeded)
    {
        IsLoadingLevel = false;
        _currentLevel = succeeded ? file : "";
        LevelLoaded?.Invoke(_currentLevel);
    }

    internal void ReceiveLevelSaved(string file, bool succeeded)
    {
        if (succeeded) _currentLevel = file;
        LevelSaved?.Invoke(succeeded ? file : "");
    }

    internal void ReceiveError(string message)
    {
        IsLoadingLevel = false;
        RendererFailed?.Invoke(message);
    }
}
