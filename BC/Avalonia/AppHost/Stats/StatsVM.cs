using System.Collections.ObjectModel;
using System.Diagnostics;
using AppView.Editor.Model;
using AppView.Editor.ViewModels;

namespace AppHost.Stats;

/// <summary>
/// Frame stats for the stats table and graph: the last <see cref="HistoryLength"/> samples and one row per field.
/// Rows refresh every <see cref="RowRefreshInterval"/>; <see cref="SampleAdded"/> fires for every sample.
/// </summary>
public sealed class StatsVM : ViewModelBase, IDisposable
{
    public const int HistoryLength = 240;
    public static readonly TimeSpan RowRefreshInterval = TimeSpan.FromMilliseconds(250);

    private readonly StatsModel? _model;
    private readonly Queue<FrameSample> _history = new();
    private long _lastRowRefresh;
    private double _budgetMs = 16.0;

    public StatsVM(EditorClient client)
    {
        _model = new StatsModel(client);
        _model.SampleReceived += OnSample;
    }

   public StatsVM(IReadOnlyList<FrameSample> history)
    {
        foreach (FrameSample sample in history.TakeLast(HistoryLength)) _history.Enqueue(sample);
        RefreshRows(history[^1]);
    }

    /// <summary>Raised with each sample after it joins <see cref="History"/>.</summary>
    public event Action<FrameSample>? SampleAdded;

    /// <summary>Oldest first.</summary>
    public IReadOnlyCollection<FrameSample> History => _history;

    public StatRowVM GpuTotal { get; } = new("GPU timings (ms)", null);
    public StatRowVM CpuTotal { get; } = new("CPU timings (ms)", null);

    /// <summary>One row per GPU timing, in sample order; a row's PaletteIndex is its timing index.</summary>
    public ObservableCollection<StatRowVM> GpuTimings { get; } = [];

    /// <summary>One row per CPU timing, in sample order; a row's PaletteIndex is its timing index.</summary>
    public ObservableCollection<StatRowVM> CpuTimings { get; } = [];

    /// <summary>One row per counter, in sample order.</summary>
    public ObservableCollection<StatRowVM> Counters { get; } = [];

    /// <summary>Frame budget in milliseconds; the full height of each graph.</summary>
    public double BudgetMs { get => _budgetMs; set => SetField(ref _budgetMs, value); }

    public void Dispose()
    {
        if (_model is null) return;
        _model.SampleReceived -= OnSample;
        _model.Dispose();
    }

    private void OnSample(FrameSample sample)
    {
        _history.Enqueue(sample);
        while (_history.Count > HistoryLength) _history.Dequeue();

        if (Stopwatch.GetElapsedTime(_lastRowRefresh) >= RowRefreshInterval)
        {
            _lastRowRefresh = Stopwatch.GetTimestamp();
            RefreshRows(sample);
        }

        SampleAdded?.Invoke(sample);
    }

    private void RefreshRows(FrameSample latest)
    {
        GpuTotal.Apply(latest.GpuTotalMs, _history.Select(s => s.GpuTotalMs));
        CpuTotal.Apply(latest.CpuTotalMs, _history.Select(s => s.CpuTotalMs));
        RefreshSection(GpuTimings, latest.GpuTimings, s => s.GpuTimings, hasPalette: true);
        RefreshSection(CpuTimings, latest.CpuTimings, s => s.CpuTimings, hasPalette: true);
        RefreshSection(Counters, latest.Counters, s => s.Counters, hasPalette: false);
    }

    /// <summary>Recreates the rows when the field names change, then updates every row from the history.</summary>
    private void RefreshSection(ObservableCollection<StatRowVM> rows, IReadOnlyList<StatValue> latest,
                                Func<FrameSample, IReadOnlyList<StatValue>> section, bool hasPalette)
    {
        if (!rows.Select(r => r.Name).SequenceEqual(latest.Select(v => v.Name)))
        {
            rows.Clear();
            for (int i = 0; i < latest.Count; i++)
                rows.Add(new StatRowVM(latest[i].Name, hasPalette ? i : null));
        }

        for (int i = 0; i < latest.Count; i++)
        {
            string name = latest[i].Name;
            rows[i].Apply(latest[i].Value, _history.Select(s => ValueOf(section(s), name)).OfType<double>());
        }
    }

    private static double? ValueOf(IReadOnlyList<StatValue> values, string name)
    {
        foreach (StatValue value in values)
            if (value.Name == name) return value.Value;
        return null;
    }
}
