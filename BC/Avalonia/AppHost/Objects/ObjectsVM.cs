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
    private Dictionary<ObjectHandle, ObjectRowVM> _rowsByHandle = [];
    private bool _applyingObjects;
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
    public ReconcilableCollection<ObjectRowVM> Rows { get; } = [];

    public ObjectRowVM? Selected
    {
        get => _selected;
        set
        {
            if (_applyingObjects)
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
        var rowsByHandle = new Dictionary<ObjectHandle, ObjectRowVM>(_model.Objects.Count);
        foreach (EditorObject source in _model.Objects)
        {
            ObjectRowVM row = _rowsByHandle.GetValueOrDefault(source.Handle) ?? new ObjectRowVM(source.Handle);
            row.Apply(source);
            desired.Add(row);
            rowsByHandle.Add(source.Handle, row);
        }
        _rowsByHandle = rowsByHandle;

        _applyingObjects = true;
        _selectionDroppedByList = false;
        try { Rows.Reconcile(desired); }
        finally { _applyingObjects = false; }

        ObjectRowVM? kept = _selected is not null && rowsByHandle.ContainsKey(_selected.Handle) ? _selected : null;
        if (!ReferenceEquals(kept, _selected)) Selected = kept;
        else if (_selectionDroppedByList) Notify(nameof(Selected));
    }
}
