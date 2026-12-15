using AppView.Editor.Model;

namespace AppHost.Objects;

/// <summary>
/// One reflected object: its state in the latest <see cref="ObjectsModel"/> snapshot, and writes and calls to it.
/// Every write and call is followed by a snapshot request.
/// </summary>
public sealed class ObjectPropertiesModel : IDisposable
{
    private readonly EditorClient _client;
    private readonly ObjectsModel _objects;
    private readonly Dictionary<EditorRequestId, TaskCompletionSource<EditorCallResult>> _pendingCalls = [];

    /// <param name="client">channel the writes and calls go through</param>
    /// <param name="objects">snapshots the object's state is read from</param>
    /// <param name="handle">object to read, write and call</param>
    public ObjectPropertiesModel(EditorClient client, ObjectsModel objects, ObjectHandle handle)
    {
        _client = client;
        _objects = objects;
        Handle = handle;
        Source = objects.Find(handle);
        _objects.Changed += OnObjectsChanged;
        _client.CallResultReceived += OnCallResult;
    }

    /// <summary>Raised on the UI thread after <see cref="Source"/> is replaced by a new snapshot.</summary>
    public event Action? Changed;

    public ObjectHandle Handle { get; }

    /// <summary>The object in the latest snapshot; null when the snapshot no longer holds it.</summary>
    public EditorObject? Source { get; private set; }

    public void SetBool(string property, bool value)
    {
        _client.SetBool(Handle, property, value);
        _objects.Refresh();
    }

    public void SetInt(string property, int value)
    {
        _client.SetInt(Handle, property, value);
        _objects.Refresh();
    }

    public void SetFloat(string property, float value)
    {
        _client.SetFloat(Handle, property, value);
        _objects.Refresh();
    }

    public void SetEnum(string property, long value)
    {
        _client.SetEnum(Handle, property, value);
        _objects.Refresh();
    }

    /// <summary>Queues a call of the named function.</summary>
    /// <returns>the reply, completed on the UI thread; never completed when the model is disposed first</returns>
    public Task<EditorCallResult> Call(string function)
    {
        var reply = new TaskCompletionSource<EditorCallResult>();
        _pendingCalls[_client.Call(Handle, function)] = reply;
        _objects.Refresh();
        return reply.Task;
    }

    public void Dispose()
    {
        _objects.Changed -= OnObjectsChanged;
        _client.CallResultReceived -= OnCallResult;
        _pendingCalls.Clear();
    }

    private void OnObjectsChanged()
    {
        Source = _objects.Find(Handle);
        Changed?.Invoke();
    }

    private void OnCallResult(EditorRequestId id, EditorCallResult result)
    {
        if (_pendingCalls.Remove(id, out TaskCompletionSource<EditorCallResult>? reply)) reply.SetResult(result);
    }
}
