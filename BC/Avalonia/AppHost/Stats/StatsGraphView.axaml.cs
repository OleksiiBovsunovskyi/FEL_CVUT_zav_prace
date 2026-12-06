using AppView.CustomControlls.CollumGraph;
using Avalonia.Controls;

namespace AppHost.Stats;

/// <summary>
/// One graph column per frame sample
/// </summary>
public partial class StatsGraphView : UserControl
{
    private StatsVM? _stats;

    public StatsGraphView() => InitializeComponent();

    protected override void OnDataContextChanged(EventArgs e)
    {
        base.OnDataContextChanged(e);
        if (_stats is not null) _stats.SampleAdded -= Append;

        _stats = DataContext as StatsVM;
        Graph.Clear();
        if (_stats is null) return;

        foreach (FrameSample sample in _stats.History) Append(sample);
        _stats.SampleAdded += Append;
    }

    private void Append(FrameSample sample)
    {
        var segments = new ColumnSegment[sample.Timings.Count];
        for (int i = 0; i < segments.Length; i++)
            segments[i] = new ColumnSegment(StatsPalette.ColorAt(i), sample.Timings[i].Value);
        Graph.AppendColumn(segments, sample.GpuTotalMs);
    }
}
