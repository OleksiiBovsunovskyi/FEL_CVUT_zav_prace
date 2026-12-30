using Avalonia.Data.Converters;
using Avalonia.Media;

namespace AppHost.Stats;

/// <summary>
/// Collor palette used for stats rows.
/// </summary>
public static class StatsPalette
{
    private static readonly Color[] Colors =
    [
        Avalonia.Media.Colors.Red, Avalonia.Media.Colors.Orange, Avalonia.Media.Colors.MediumPurple,
        Avalonia.Media.Colors.Gold, Avalonia.Media.Colors.DeepSkyBlue, Avalonia.Media.Colors.ForestGreen,
        Avalonia.Media.Colors.DodgerBlue, Avalonia.Media.Colors.HotPink, Avalonia.Media.Colors.LightGray,
    ];

    /// <param name="index">index in FrameSample.GpuTimings or FrameSample.CpuTimings</param>
    public static Color ColorAt(int index) => Colors[index % Colors.Length];

    /// <summary>Converts a palette index to a brush; </summary>
    public static readonly IValueConverter BrushConverter = new FuncValueConverter<int?, IBrush>(
        index => index is { } i ? new SolidColorBrush(ColorAt(i)) : Brushes.Transparent);
}
