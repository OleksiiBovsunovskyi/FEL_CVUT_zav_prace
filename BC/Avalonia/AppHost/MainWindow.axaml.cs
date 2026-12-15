using AppHost.Objects;
using AppHost.Stats;
using AppView.Editor.Model;
using Avalonia.Controls;

namespace AppHost;

public partial class MainWindow : Window
{
    private ObjectsModel? _objectsModel;
    private ObjectsVM? _objects;
    private ObjectPropertiesVM? _objectProperties;
    private StatsVM? _stats;
    private CsvView? _csv;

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
        _csv?.Dispose();
        _csv = null;
        _stats?.Dispose();
        _stats = null;
        ReleaseObjects();
        base.OnClosed(e);
    }

    private void ConnectEditor(EditorClient editor)
    {
        ReleaseObjects();
        _objectsModel = new ObjectsModel(editor);
        _objects = new ObjectsVM(_objectsModel);
        _objectProperties = new ObjectPropertiesVM(editor, _objectsModel);
        _objects.SelectionChanged += _objectProperties.Show;
        ObjectsList.DataContext = _objects;
        ObjectProperties.DataContext = _objectProperties;

        _csv?.Dispose();
        _stats?.Dispose();
        _stats = new StatsVM(editor);
        _csv = new CsvView(_stats, new DebugFlagsModel(editor), CsvView.LaunchFilePath);
        StatsGraph.DataContext = _stats;
        StatsTable.DataContext = _stats;
    }

    private void ReleaseObjects()
    {
        if (_objects is not null && _objectProperties is not null)
            _objects.SelectionChanged -= _objectProperties.Show;
        _objectProperties?.Dispose();
        _objectProperties = null;
        _objects?.Dispose();
        _objects = null;
        _objectsModel?.Dispose();
        _objectsModel = null;
    }

    private void UpdateInputState(bool captured) =>
        InputState.Text = $"Input state (TAB): {(captured ? "Captured" : "Released")}";

    private void UpdateRendererStatus(string state) =>
        RendererStatus.Text = $"Renderer: {state}";
}
