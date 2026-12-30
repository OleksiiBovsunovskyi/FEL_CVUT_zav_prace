using AppView.Editor.ViewModels;

namespace AppHost.Stats;

/// <summary>Stats row VM</summary>
public sealed class StatRowVM(string name, int? paletteIndex) : ViewModelBase
{
    /// Values over the sample history.
    private double _current;
    private double _average;
    private double _min;
    private double _max;

    // Name of the row.
    public string Name { get; } = name;

    /// <summary>Graph segment color of this timing;.</summary>
    public int? PaletteIndex { get; } = paletteIndex;

    public double Current { get => _current; private set => SetField(ref _current, value); }
    public double Average { get => _average; private set => SetField(ref _average, value); }
    public double Min { get => _min; private set => SetField(ref _min, value); }
    public double Max { get => _max; private set => SetField(ref _max, value); }

    /// <param name="current">value of the latest sample</param>
    /// <param name="history">values of every sample in the history, the latest included</param>
    public void Apply(double current, IEnumerable<double> history)
    {
        double sum = 0, min = double.MaxValue, max = double.MinValue;
        int count = 0;
        foreach (double value in history)
        {
            sum += value;
            min = Math.Min(min, value);
            max = Math.Max(max, value);
            count++;
        }

        Current = current;
        Average = count > 0 ? sum / count : 0;
        Min = count > 0 ? min : 0;
        Max = count > 0 ? max : 0;
    }
}
