using System.Collections.ObjectModel;
using AppView.Editor.Model;
using AppView.Editor.ViewModels;

namespace AppHost.Objects;

/// <summary>
/// ViewModel for the reflected objects.
/// </summary>
public sealed class ObjectsVM : ViewModelBase, IDisposable
{
    private readonly ObjectsModel _model;
    private ObjectRowVM? _selected;
    private bool _applyingSnapshot;
    private bool _selectionDroppedByList;

    public ObjectsVM(ObjectsModel model)
    {
        _model = model;
        _model.Changed += ApplyObjects;
        ApplyObjects();
    }

    /// <summary>Raised with the handle of the newly selected object, null when nothing is selected.</summary>
    public event Action<ObjectHandle?>? SelectionChanged;

    /// <summary>One row per object, in engine order.</summary>
    public ObservableCollection<ObjectRowVM> Rows { get; } = [];

    public ObjectRowVM? Selected
    {
        get => _selected;
        set
        {
            if (_applyingSnapshot)
            {
                _selectionDroppedByList |= !ReferenceEquals(value, _selected);
                return;
            }
            if (SetField(ref _selected, value)) SelectionChanged?.Invoke(value?.Handle);
        }
    }

    public void Dispose() => _model.Changed -= ApplyObjects;

    /// <summary>Updates rows without clearing the selection; </summary>
    private void ApplyObjects()
    {
        var desired = new List<ObjectRowVM>(_model.Objects.Count);
        foreach (EditorObject source in _model.Objects)
        {
            ObjectRowVM row = Rows.FirstOrDefault(r => r.Handle == source.Handle) ?? new ObjectRowVM(source.Handle);
            row.Apply(source);
            desired.Add(row);
        }

        _applyingSnapshot = true;
        _selectionDroppedByList = false;
        try { Rows.Reconcile(desired); }
        finally { _applyingSnapshot = false; }

        ObjectRowVM? kept = _selected is not null && desired.Contains(_selected) ? _selected : null;
        if (!ReferenceEquals(kept, _selected)) Selected = kept;
        else if (_selectionDroppedByList) Notify(nameof(Selected));
    }
}
