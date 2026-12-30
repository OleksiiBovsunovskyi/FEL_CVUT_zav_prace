using AppView.CustomControlls.CollumGraph;
using Avalonia.Controls;

namespace AppHost.Stats;

/// <summary>
/// One column per frame sample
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
        GpuGraph.Clear();
        CpuGraph.Clear();
        if (_stats is null) return;

        foreach (FrameSample sample in _stats.History) Append(sample);
        _stats.SampleAdded += Append;
    }

    private void Append(FrameSample sample)
    {
        GpuGraph.AppendColumn(ToSegments(sample.GpuTimings), sample.GpuTotalMs);
        CpuGraph.AppendColumn(ToSegments(sample.CpuTimings), sample.CpuTotalMs);
    }

    private static ColumnSegment[] ToSegments(IReadOnlyList<StatValue> timings) =>
        timings.Select((timing, i) => new ColumnSegment(StatsPalette.ColorAt(i), timing.Value)).ToArray();
}
