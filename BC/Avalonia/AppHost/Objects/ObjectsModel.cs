using AppView.Editor.Model;
using Avalonia.Threading;

namespace AppHost.Objects;

/// <summary>
/// Reflected objects of the engine, checked for changes every <see cref="RefreshInterval"/>.
/// </summary>
public sealed class ObjectsModel : IDisposable
{
    public static readonly TimeSpan RefreshInterval = TimeSpan.FromSeconds(1);

    private readonly EditorClient _client;
    private readonly DispatcherTimer _refreshTimer;
    private Dictionary<ObjectHandle, EditorObject> _objectsByHandle = [];

    /// <param name="client">Client of the editor</param>
    public ObjectsModel(EditorClient client)
    {
        _client = client;
        _client.ObjectsReceived += ApplyObjects;
        _refreshTimer = new DispatcherTimer { Interval = RefreshInterval };
        _refreshTimer.Tick += (_, _) => Refresh();
        _refreshTimer.Start();
        ApplyObjects(client.Objects);
        Refresh();
    }

    /// <summary>Raised on the UI thread after objects are added, removed or renamed.</summary>
    public event Action? Changed;

    /// <summary>Objects of the latest list, in engine order.</summary>
    public IReadOnlyList<EditorObject> Objects { get; private set; } = [];

    /// <returns>the object with this handle in the latest list, null when it is absent</returns>
    public EditorObject? Find(ObjectHandle handle) => _objectsByHandle.GetValueOrDefault(handle);

    /// <returns>editor functions of the named type, empty when no listed object has that type</returns>
    public IReadOnlyList<EditorFunction> FunctionsOf(string typeName) =>
        _client.Objects.Types.FirstOrDefault(t => t.Name == typeName)?.Functions ?? [];

    /// <summary>Queues a request for the object list; answered only when the list changed.</summary>
    public void Refresh() => _client.RequestObjects();

    public void Dispose()
    {
        _refreshTimer.Stop();
        _client.ObjectsReceived -= ApplyObjects;
    }

    private void ApplyObjects(EditorObjectList list)
    {
        Objects = list.Objects;
        _objectsByHandle = list.Objects.ToDictionary(o => o.Handle);
        Changed?.Invoke();
    }
}
