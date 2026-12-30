using System.Diagnostics;
using System.Globalization;
using AppView.Editor.Model;

namespace AppHost.Stats;

/// <summary>
/// Appends one CSV row per engine frame seen through <see cref="StatsVM.SampleAdded"/>:
/// frame, milliseconds since launch, GPU timings, CPU timings, counters, then debug flags and renderer settings as 1/0.
/// A sample of a frame already written is skipped.
/// The header is written once, to an empty file.
/// Rows are skipped until debug flags and renderer settings have both replied.
/// </summary>
public sealed class CsvView : IDisposable
{
    private const string DebugFlagsFunction = "getDebugFlags";
    private const string RendererSettingsFunction = "getRendererSettings";

    private static readonly long LaunchTimestamp = Stopwatch.GetTimestamp();

    /// <summary>File of this launch: metrics/frame_metrics_&lt;launch time&gt;.csv beside the executable.</summary>
    public static readonly string LaunchFilePath = Path.Combine(
        AppContext.BaseDirectory, "metrics", $"frame_metrics_{DateTime.Now:yyyyMMdd_HHmmss}.csv");

    private readonly StatsVM _stats;
    private readonly BoolFieldsModel _debugFlags;
    private readonly BoolFieldsModel _rendererSettings;
    private readonly StreamWriter _writer;
    private long? _lastFrame;

    /// <param name="stats">samples to write</param>
    /// <param name="client">channel debug flags and renderer settings are polled through</param>
    /// <param name="path">CSV file to append to</param>
    public CsvView(StatsVM stats, EditorClient client, string path)
    {
        _stats = stats;
        _debugFlags = new BoolFieldsModel(client, DebugFlagsFunction);
        _rendererSettings = new BoolFieldsModel(client, RendererSettingsFunction);
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        _writer = new StreamWriter(new FileStream(path, FileMode.Append, FileAccess.Write, FileShare.Read))
        {
            AutoFlush = true,
        };
        _stats.SampleAdded += WriteRow;
    }

    public void Dispose()
    {
        _stats.SampleAdded -= WriteRow;
        _debugFlags.Dispose();
        _rendererSettings.Dispose();
        _writer.Dispose();
    }

    private void WriteRow(FrameSample sample)
    {
        if (sample.Frame == _lastFrame) return;
        if (_debugFlags.Latest is not { } flags || _rendererSettings.Latest is not { } settings) return;
        _lastFrame = sample.Frame;

        IEnumerable<BoolField> boolFields = flags.Concat(settings);

        if (_writer.BaseStream.Length == 0)
            _writer.WriteLine(string.Join(',',
                new[] { "frame", "timeMs" }
                    .Concat(sample.GpuTimings.Select(v => v.Name))
                    .Concat(sample.CpuTimings.Select(v => v.Name))
                    .Concat(sample.Counters.Select(v => v.Name))
                    .Concat(boolFields.Select(f => f.Name))));

        double timeMs = Stopwatch.GetElapsedTime(LaunchTimestamp).TotalMilliseconds;
        _writer.WriteLine(string.Join(',',
            new[] { sample.Frame.ToString(CultureInfo.InvariantCulture), Format(timeMs) }
                .Concat(sample.GpuTimings.Select(v => Format(v.Value)))
                .Concat(sample.CpuTimings.Select(v => Format(v.Value)))
                .Concat(sample.Counters.Select(v => Format(v.Value)))
                .Concat(boolFields.Select(f => f.Value ? "1" : "0"))));
    }

    private static string Format(double value) => value.ToString("R", CultureInfo.InvariantCulture);
}
