using AppView.Editor.Model;
using Avalonia.Threading;

namespace AppHost.Stats;

/// <summary>One named measurement of a frame.</summary>
public readonly record struct StatValue(string Name, double Value);

/// <summary>
/// One getFrameMetrics reply
/// </summary>
/// <param name="Frame">engine frame the reply measures</param>
public sealed record FrameSample(long Frame, IReadOnlyList<StatValue> GpuTimings, IReadOnlyList<StatValue> CpuTimings,
                                 IReadOnlyList<StatValue> Counters)
{
    public double GpuTotalMs { get; } = GpuTimings.Sum(t => t.Value);
    public double CpuTotalMs { get; } = CpuTimings.Sum(t => t.Value);
}

/// <summary>
/// Polls the engine's FrameMetrics through getFrameMetrics every <see cref="PollInterval"/>, from creation until disposal.
/// Parses each reply into a <see cref="FrameSample"/>.
/// </summary>
public sealed class StatsModel : IDisposable
{
    private const string FrameMetricsFunction = "getFrameMetrics";
    private const string FrameField = "frame";
    private const string CpuFieldPrefix = "cpu.";
    public static readonly TimeSpan PollInterval = TimeSpan.FromMilliseconds(16);

    private readonly EditorFunctionPoller _poller;
    private readonly DispatcherTimer _pollTimer;

    /// <param name="client">channel the calls go through</param>
    public StatsModel(EditorClient client)
    {
        _poller = new EditorFunctionPoller(client, FrameMetricsFunction);
        _poller.ResultReceived += OnResult;
        _pollTimer = new DispatcherTimer { Interval = PollInterval };
        _pollTimer.Tick += (_, _) => _poller.Poll();
        _pollTimer.Start();
    }

    /// <summary>Raised on the UI thread with each parsed reply.</summary>
    public event Action<FrameSample>? SampleReceived;

    public void Dispose()
    {
        _pollTimer.Stop();
        _poller.ResultReceived -= OnResult;
        _poller.Dispose();
    }

    private void OnResult(EditorCallResult result) => SampleReceived?.Invoke(Parse(result));

    /// TODO: Do this properly, discrimiting by field name, or separating sources on the engine side.
    private static FrameSample Parse(EditorCallResult result)
    {
        long frame = 0;
        var gpuTimings = new List<StatValue>();
        var cpuTimings = new List<StatValue>();
        var counters = new List<StatValue>();
        foreach (EditorField field in result.Fields)
        {
            if (field.Name == FrameField)
            {
                frame = field.Value.GetInt64();
                continue;
            }
            switch (field.Kind)
            {
                case EditorValueKind.Float:
                    bool isCpu = field.Name.StartsWith(CpuFieldPrefix, StringComparison.Ordinal);
                    (isCpu ? cpuTimings : gpuTimings).Add(new(field.Name, field.Value.GetDouble()));
                    break;
                case EditorValueKind.Int: counters.Add(new(field.Name, field.Value.GetInt64())); break;
            }
        }
        return new FrameSample(frame, gpuTimings, cpuTimings, counters);
    }
}
