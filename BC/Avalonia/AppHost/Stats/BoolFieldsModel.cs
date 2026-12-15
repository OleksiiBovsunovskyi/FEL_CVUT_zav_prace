using AppView.Editor.Model;
using Avalonia.Threading;

namespace AppHost.Stats;

/// <summary>One named bool field of an editor function reply.</summary>
public readonly record struct BoolField(string Name, bool Value);

/// <summary>
/// Polls one editor function every <see cref="StatsModel.PollInterval"/>, from creation until disposal.
/// Keeps the Bool fields of its latest reply.
/// </summary>
public sealed class BoolFieldsModel : IDisposable
{
    private readonly EditorFunctionPoller _poller;
    private readonly DispatcherTimer _pollTimer;

    /// <param name="client">channel the calls go through</param>
    /// <param name="function">name of the editor function to call</param>
    public BoolFieldsModel(EditorClient client, string function)
    {
        _poller = new EditorFunctionPoller(client, function);
        _poller.ResultReceived += OnResult;
        _pollTimer = new DispatcherTimer { Interval = StatsModel.PollInterval };
        _pollTimer.Tick += (_, _) => _poller.Poll();
        _pollTimer.Start();
    }

    /// <summary>Bool fields of the latest reply, in engine order; null until the first reply.</summary>
    public IReadOnlyList<BoolField>? Latest { get; private set; }

    public void Dispose()
    {
        _pollTimer.Stop();
        _poller.ResultReceived -= OnResult;
        _poller.Dispose();
    }

    private void OnResult(EditorCallResult result) =>
        Latest = result.Fields
            .Where(f => f.Kind == EditorValueKind.Bool)
            .Select(f => new BoolField(f.Name, f.Value.GetBoolean()))
            .ToList();
}
