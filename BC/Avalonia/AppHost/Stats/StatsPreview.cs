namespace AppHost.Stats;

/// <summary>Sample frame stats shown by the XAML previewer.</summary>
public static class StatsPreview
{
    private static readonly StatValue[] GpuTimings =
    [
        new("scatterInstances", 0.12), new("buildDrawCommands", 0.35), new("buildDepthPyramid", 0.28),
        new("visibilityPass", 2.4), new("drawPass", 3.1), new("meshDraw", 0), new("drawCallback", 0.05),
    ];

    private static readonly StatValue[] CpuTimings =
    [
        new("cpu.releaseResources", 0.02), new("cpu.input", 0.04), new("cpu.beforeFrameHandler", 0.1),
        new("cpu.sceneTick", 0.6), new("cpu.waitForFrame", 3.8), new("cpu.writeFrameData", 0.05),
        new("cpu.prepareMeshDraw", 0.4), new("cpu.recordPasses", 0.3), new("cpu.submitAndPresent", 0.7),
    ];

    private static readonly StatValue[] Counters =
    [
        new("instances", 12_000), new("instancesDrawn", 3_400), new("instancesCulled", 8_600),
        new("meshletsDrawn", 210_000), new("meshletsCulled", 540_000),
        new("trianglesSubmitted", 26_000_000), new("trianglesDrawn", 9_500_000),
    ];

    /// <summary>Full history of varying timings and constant counters.</summary>
    public static StatsVM Stats { get; } = new(Enumerable.Range(0, StatsVM.HistoryLength).Select(SampleAt).ToArray());

    private static FrameSample SampleAt(int frame) =>
        new(frame, Vary(GpuTimings, frame), Vary(CpuTimings, frame), Counters);

    /// <summary>Moves each timing up to 25% around its base value.</summary>
    private static StatValue[] Vary(StatValue[] timings, int frame) =>
        timings.Select((timing, i) => timing with { Value = timing.Value * (1 + 0.25 * Math.Sin(frame * 0.2 + i)) })
               .ToArray();
}
