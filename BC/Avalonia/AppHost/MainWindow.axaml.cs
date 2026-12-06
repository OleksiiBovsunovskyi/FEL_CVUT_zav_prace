using AppView;
using AppView.CustomControlls.CollumGraph;
using AppView.Editor.Model;
using AppView.Editor.ViewModels;
using Avalonia.Controls;
using Avalonia.Media;

namespace AppHost;

public partial class MainWindow : Window
{
   private const string FrameMetricsFunction = "getFrameMetrics";

    private static readonly Color[] SegmentColors =
    [
        Colors.Red, Colors.Orange, Colors.MediumPurple, Colors.Gold, Colors.DeepSkyBlue, Colors.ForestGreen,
        Colors.DodgerBlue,
    ];

    private ReflectedObjectsViewModel? _objects;
    private EditorFunctionPoller? _frameMetrics;
    private bool _closed;

    public MainWindow()
    {
        InitializeComponent();
        Renderer.CursorCapturedChanged += UpdateInputState;
        UpdateInputState(Renderer.IsCursorCaptured);
        Renderer.RendererStateUpdated += UpdateRendererStatus;
        TestGraph.ValueMax = 16; //16ms frame budget, probably will expose setting to control this.

        Renderer.EditorAvailable += ConnectEditor;
        if (Renderer.Editor is { } editor) ConnectEditor(editor);
        RequestAnimationFrame(PollFrameMetrics);
    }

    protected override void OnClosed(EventArgs e)
    {
        _closed = true;
        _frameMetrics?.Dispose();
        _frameMetrics = null;
        _objects?.Dispose();
        _objects = null;
        base.OnClosed(e);
    }

    private void ConnectEditor(EditorClient editor)
    {
        _objects?.Dispose();
        _objects = new ReflectedObjectsViewModel(editor);
        ObjectsPanel.DataContext = _objects;

        _frameMetrics?.Dispose();
        _frameMetrics = new EditorFunctionPoller(editor, FrameMetricsFunction);
        _frameMetrics.ResultReceived += AppendStatsColumn;
    }

    private void PollFrameMetrics(TimeSpan _)
    {
        if (_closed) return;
        _frameMetrics?.Poll();
        RequestAnimationFrame(PollFrameMetrics);
    }

    private void AppendStatsColumn(EditorCallResult metrics)
    {
        var segments = new List<ColumnSegment>();
        double total = 0;
        foreach (EditorField field in metrics.Fields)
        {
            if (field.Kind != EditorValueKind.Float) continue;
            double milliseconds = field.Value.GetDouble();
            segments.Add(new(SegmentColors[segments.Count % SegmentColors.Length], milliseconds));
            total += milliseconds;
        }

        TestGraph.AppendColumn(segments, total);
    }

    private void UpdateInputState(bool captured) =>
        InputState.Text = $"Input state (TAB): {(captured ? "Captured" : "Released")}";

    private void UpdateRendererStatus(string state) =>
        RendererStatus.Text = $"Renderer: {state}";
}
