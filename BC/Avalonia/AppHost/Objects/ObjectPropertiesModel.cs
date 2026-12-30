using System.Numerics;
using AppView.Editor.Model;
using Avalonia.Threading;

namespace AppHost.Objects;

/// <summary>
/// One reflected object: its entry in <see cref="ObjectsModel"/>, its property values, and writes and calls to it.
/// Property values are requested every <see cref="ObjectsModel.RefreshInterval"/> and after every write and call.
/// </summary>
public sealed class ObjectPropertiesModel : IDisposable
{
    private readonly EditorClient _client;
    private readonly ObjectsModel _objects;
    private readonly DispatcherTimer _refreshTimer;
    private readonly Dictionary<EditorRequestId, TaskCompletionSource<EditorCallResult>> _pendingCalls = [];

    /// <param name="client">channel the writes and calls go through</param>
    /// <param name="objects">list the object's name and type are read from</param>
    /// <param name="handle">object to read, write and call</param>
    public ObjectPropertiesModel(EditorClient client, ObjectsModel objects, ObjectHandle handle)
    {
        _client = client;
        _objects = objects;
        Handle = handle;
        Source = objects.Find(handle);
        _objects.Changed += OnObjectsChanged;
        _client.CallResultReceived += OnCallResult;
        _client.PropertiesReceived += OnPropertiesReceived;
        _refreshTimer = new DispatcherTimer { Interval = ObjectsModel.RefreshInterval };
        _refreshTimer.Tick += (_, _) => Refresh();
        _refreshTimer.Start();
        Refresh();
    }

    /// <summary>Raised on the UI thread after <see cref="Source"/> or <see cref="Properties"/> is replaced.</summary>
    public event Action? Changed;

    public ObjectHandle Handle { get; }

    /// <summary>The object in the latest list; null when the list no longer holds it.</summary>
    public EditorObject? Source { get; private set; }

    /// <summary>Latest property values, bases' properties first; empty until the first reply.</summary>
    public IReadOnlyList<EditorProperty> Properties { get; private set; } = [];

    public IReadOnlyList<EditorFunction> Functions => Source is null ? [] : _objects.FunctionsOf(Source.Type);

    public void SetBool(string property, bool value)
    {
        _client.SetBool(Handle, property, value);
        Refresh();
    }

    public void SetInt(string property, int value)
    {
        _client.SetInt(Handle, property, value);
        Refresh();
    }

    public void SetFloat(string property, float value)
    {
        _client.SetFloat(Handle, property, value);
        Refresh();
    }

    public void SetEnum(string property, long value)
    {
        _client.SetEnum(Handle, property, value);
        Refresh();
    }

    public void SetVec3(string property, Vector3 value)
    {
        _client.SetVec3(Handle, property, value);
        Refresh();
    }

    public void SetQuat(string property, Quaternion value)
    {
        _client.SetQuat(Handle, property, value);
        Refresh();
    }

    public void SetString(string property, string value)
    {
        _client.SetString(Handle, property, value);
        Refresh();
    }

    /// <summary>Queues a call of the named function.</summary>
    /// <returns>the reply, completed on the UI thread; never completed when the model is disposed first</returns>
    public Task<EditorCallResult> Call(string function)
    {
        var reply = new TaskCompletionSource<EditorCallResult>();
        _pendingCalls[_client.Call(Handle, function)] = reply;
        Refresh();
        _objects.Refresh();
        return reply.Task;
    }

    public void Dispose()
    {
        _refreshTimer.Stop();
        _objects.Changed -= OnObjectsChanged;
        _client.CallResultReceived -= OnCallResult;
        _client.PropertiesReceived -= OnPropertiesReceived;
        _pendingCalls.Clear();
    }

    private void Refresh()
    {
        if (Source is not null) _client.RequestProperties(Handle);
    }

    private void OnObjectsChanged()
    {
        Source = _objects.Find(Handle);
        Changed?.Invoke();
    }

    private void OnPropertiesReceived(EditorObjectProperties received)
    {
        if (received.Handle != Handle) return;
        Properties = received.Properties;
        Changed?.Invoke();
    }

    private void OnCallResult(EditorRequestId id, EditorCallResult result)
    {
        if (_pendingCalls.Remove(id, out TaskCompletionSource<EditorCallResult>? reply)) reply.SetResult(result);
    }
}
