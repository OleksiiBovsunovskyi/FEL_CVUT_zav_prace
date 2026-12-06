namespace AppView.Editor.Model;

/// <summary>
/// Calls one editor function, by name, on the first snapshot object that has it.
/// Keeps at most one call in flight; <see cref="Poll"/> does nothing while a reply is pending.
/// </summary>
public sealed class EditorFunctionPoller : IDisposable
{
    private readonly EditorClient _client;
    private readonly string _function;
    private ObjectHandle? _target;
    private EditorRequestId? _pending;

    /// <param name="client">channel the calls go through</param>
    /// <param name="function">name of the editor function to call</param>
    public EditorFunctionPoller(EditorClient client, string function)
    {
        _client = client;
        _function = function;
        _client.SnapshotReceived += FindTarget;
        _client.CallResultReceived += OnCallResult;
        _client.RequestSnapshot();
    }

    /// <summary>Raised on the UI thread with each successful reply.</summary>
    public event Action<EditorCallResult>? ResultReceived;

    /// <summary>Queues a call unless no object has the function yet or a reply is pending.</summary>
    public void Poll()
    {
        if (_target is not { } target || _pending is not null) return;
        _pending = _client.Call(target, _function);
    }

    public void Dispose()
    {
        _client.SnapshotReceived -= FindTarget;
        _client.CallResultReceived -= OnCallResult;
    }

    private void FindTarget(EditorSnapshot snapshot)
    {
        _target = snapshot.Objects
            .FirstOrDefault(o => o.Functions.Any(f => f.Name == _function))?.Handle;
    }

    private void OnCallResult(EditorRequestId id, EditorCallResult result)
    {
        if (id != _pending) return;
        _pending = null;
        if (result.Error is not null)
        {
            _target = null;
            _client.RequestSnapshot();
            return;
        }
        ResultReceived?.Invoke(result);
    }
}
