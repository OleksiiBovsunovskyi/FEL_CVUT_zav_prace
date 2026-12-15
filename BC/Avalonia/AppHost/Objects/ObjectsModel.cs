using AppView.Editor.Model;
using Avalonia.Threading;

namespace AppHost.Objects;

/// <summary>
/// Reflected objects from reflection system.
/// </summary>
public sealed class ObjectsModel : IDisposable
{
    public static readonly TimeSpan RefreshInterval = TimeSpan.FromSeconds(1);

    private readonly EditorClient _client;
    private readonly DispatcherTimer _refreshTimer;

    /// <param name="client">Client of the editor</param>
    public ObjectsModel(EditorClient client)
    {
        _client = client;
        _client.SnapshotReceived += ApplySnapshot;
        _refreshTimer = new DispatcherTimer { Interval = RefreshInterval };
        _refreshTimer.Tick += (_, _) => Refresh();
        _refreshTimer.Start();
        Refresh();
    }

    /// <summary>Raised on the UI thread after object is changed.</summary>
    public event Action? Changed;

    /// <summary>Objects of the latest snapshot, in engine order.</summary>
    public IReadOnlyList<EditorObject> Objects { get; private set; } = [];

    /// <returns>the object with this handle in the latest snapshot, null when it is absent</returns>
    public EditorObject? Find(ObjectHandle handle) => Objects.FirstOrDefault(o => o.Handle == handle);

    /// <summary>Queues a snapshot request;.</summary>
    public void Refresh() => _client.RequestSnapshot();

    public void Dispose()
    {
        _refreshTimer.Stop();
        _client.SnapshotReceived -= ApplySnapshot;
    }

    private void ApplySnapshot(EditorSnapshot snapshot)
    {
        Objects = snapshot.Objects;
        Changed?.Invoke();
    }
}
