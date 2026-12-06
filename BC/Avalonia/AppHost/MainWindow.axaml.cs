using AppHost.Stats;
using AppView.Editor.Model;
using AppView.Editor.ViewModels;
using Avalonia.Controls;

namespace AppHost;

public partial class MainWindow : Window
{
    private ReflectedObjectsViewModel? _objects;
    private StatsVM? _stats;

    public MainWindow()
    {
        InitializeComponent();
        Renderer.CursorCapturedChanged += UpdateInputState;
        UpdateInputState(Renderer.IsCursorCaptured);
        Renderer.RendererStateUpdated += UpdateRendererStatus;

        Renderer.EditorAvailable += ConnectEditor;
        if (Renderer.Editor is { } editor) ConnectEditor(editor);
    }

    protected override void OnClosed(EventArgs e)
    {
        _stats?.Dispose();
        _stats = null;
        _objects?.Dispose();
        _objects = null;
        base.OnClosed(e);
    }

    private void ConnectEditor(EditorClient editor)
    {
        _objects?.Dispose();
        _objects = new ReflectedObjectsViewModel(editor);
        ObjectsPanel.DataContext = _objects;

        _stats?.Dispose();
        _stats = new StatsVM(editor);
        StatsGraph.DataContext = _stats;
        StatsTable.DataContext = _stats;
    }

    private void UpdateInputState(bool captured) =>
        InputState.Text = $"Input state (TAB): {(captured ? "Captured" : "Released")}";

    private void UpdateRendererStatus(string state) =>
        RendererStatus.Text = $"Renderer: {state}";
}
