using Avalonia.Controls;

namespace AppHost.Stats;

/// <summary>Table of GPU timings, GPU total and counters with current, average, min and max.</summary>
public partial class StatsRendererView : UserControl
{
    public StatsRendererView() => InitializeComponent();
}
