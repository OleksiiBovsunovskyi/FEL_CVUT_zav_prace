namespace AppView.Editor.Model;

/// <summary>
/// Calls one editor function, by name, on the first engine object that has it.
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
        _client.ObjectsReceived += FindTarget;
        _client.CallResultReceived += OnCallResult;
        FindTarget(_client.Objects);
        _client.RequestObjects();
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
        _client.ObjectsReceived -= FindTarget;
        _client.CallResultReceived -= OnCallResult;
    }

    private void FindTarget(EditorObjectList list)
    {
        HashSet<string> types = list.Types
            .Where(t => t.Functions.Any(f => f.Name == _function))
            .Select(t => t.Name)
            .ToHashSet();
        _target = types.Count == 0 ? null : list.Objects.FirstOrDefault(o => types.Contains(o.Type))?.Handle;
    }

    private void OnCallResult(EditorRequestId id, EditorCallResult result)
    {
        if (id != _pending) return;
        _pending = null;
        if (result.Error is not null)
        {
            _client.RequestObjects();
            return;
        }
        ResultReceived?.Invoke(result);
    }
}
