using System.Collections.ObjectModel;
using Avalonia.Threading;
using AppView.Editor.Model;

namespace AppView.Editor.ViewModels;

/// <summary>
/// Reflected objects of the running engine. Requests a snapshot on creation and once per second,
/// and applies each reply in place.
/// </summary>
public sealed class ReflectedObjectsViewModel : ViewModelBase, IDisposable
{
    private static readonly TimeSpan RefreshInterval = TimeSpan.FromSeconds(1);

    private readonly EditorClient _client;
    private readonly DispatcherTimer _refreshTimer;

    public ReflectedObjectsViewModel(EditorClient client)
    {
        _client = client;
        _client.SnapshotReceived += ApplySnapshot;
        _refreshTimer = new DispatcherTimer { Interval = RefreshInterval };
        _refreshTimer.Tick += (_, _) => _client.RequestSnapshot();
        _refreshTimer.Start();
        _client.RequestSnapshot();
    }

    public ObservableCollection<ReflectedObjectViewModel> Objects { get; } = [];

    public void Dispose()
    {
        _refreshTimer.Stop();
        _client.SnapshotReceived -= ApplySnapshot;
    }

    private void ApplySnapshot(EditorSnapshot snapshot)
    {
        var desired = new List<ReflectedObjectViewModel>(snapshot.Objects.Count);
        foreach (EditorObject source in snapshot.Objects)
        {
            ReflectedObjectViewModel? existing = Objects.FirstOrDefault(o => o.Handle == source.Handle);
            if (existing is null) existing = new ReflectedObjectViewModel(_client, source);
            else existing.Apply(source);
            desired.Add(existing);
        }
        Objects.Reconcile(desired);
    }
}
