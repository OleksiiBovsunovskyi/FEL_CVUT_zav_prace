using System.Windows.Input;
using AppView.Editor.Model;
using AppView.Editor.ViewModels;

namespace AppHost.Levels;

/// <summary>Interactions with the levels.</summary>
public sealed class LevelsVM : ViewModelBase, IDisposable
{
    private readonly EditorModel _editor;
    private string _levelFile;
    private string _status;
    private State _state = State.Busy;

    public LevelsVM(EditorModel editor)
    {
        _editor = editor;
        _levelFile = editor.CurrentLevel;
        _status = $"Loading {Path.GetFileName(_levelFile)}...";
        Save = new DelegateCommand(() => SaveAs(LevelFile));
        _editor.LevelLoaded += ShowLoaded;
        _editor.LevelSaved += ShowSaved;
        _editor.RendererFailed += ShowFailure;
    }

    private enum State
    {
        Busy,
        Ready,
        RendererStopped,
    }

    public string LevelFile
    {
        get => _levelFile;
        private set
        {
            if (SetField(ref _levelFile, value)) Notify(nameof(CanSave));
        }
    }

    public string Status
    {
        get => _status;
        private set => SetField(ref _status, value);
    }

    public bool CanLoad => _state != State.Busy;

    public bool CanSave => CanSaveAs && LevelFile.Length > 0;

    public bool CanSaveAs => _state == State.Ready;

    public ICommand Save { get; }

    public void Dispose()
    {
        _editor.LevelLoaded -= ShowLoaded;
        _editor.LevelSaved -= ShowSaved;
        _editor.RendererFailed -= ShowFailure;
    }

    /// <param name="file">full path of the level file</param>
    public async Task Load(string file)
    {
        if (!CanLoad) return;
        SetState(State.Busy);
        LevelFile = file;
        Status = $"Loading {Path.GetFileName(file)}...";
        await _editor.LoadLevel(file);
    }

    /// <param name="file">full path of the level file to create or replace</param>
    public void SaveAs(string file)
    {
        if (!CanSaveAs || file.Length == 0 || !_editor.SaveLevel(file)) return;
        SetState(State.Busy);
        Status = $"Saving {Path.GetFileName(file)}...";
    }

    private void SetState(State state)
    {
        _state = state;
        Notify(nameof(CanLoad));
        Notify(nameof(CanSave));
        Notify(nameof(CanSaveAs));
    }

    /// <param name="file">empty after a failure</param>
    private void ShowLoaded(string file)
    {
        SetState(State.Ready);
        Status = file.Length > 0
            ? $"Loaded {Path.GetFileName(file)}"
            : $"Could not load {Path.GetFileName(LevelFile)}, see the log";
        LevelFile = file;
    }

    /// <param name="file">empty after a failure</param>
    private void ShowSaved(string file)
    {
        SetState(State.Ready);
        if (file.Length == 0)
        {
            Status = "Could not save the level, see the log";
            return;
        }
        Status = $"Saved {Path.GetFileName(file)}";
        LevelFile = file;
    }

    private void ShowFailure(string message)
    {
        SetState(State.RendererStopped);
        Status = $"Renderer stopped: {message}";
    }
}
