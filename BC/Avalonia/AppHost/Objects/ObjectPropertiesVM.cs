using AppView.Editor.Model;
using AppView.Editor.ViewModels;

namespace AppHost.Objects;

/// <summary>
/// Name, type, properties and functions of the object picked with <see cref="Show"/>.
/// Collections are rebuilt when the shown object changes and updated in place on each engine reply.
/// </summary>
public sealed class ObjectPropertiesVM : ViewModelBase, IDisposable
{
    private readonly EditorClient _client;
    private readonly ObjectsModel _objects;
    private ObjectPropertiesModel? _model;
    private bool _hasObject;
    private string _name = "";
    private string _typeName = "";

    /// <param name="client">channel the shown object's writes and calls go through</param>
    /// <param name="objects">list the shown object's name and type are read from</param>
    public ObjectPropertiesVM(EditorClient client, ObjectsModel objects)
    {
        _client = client;
        _objects = objects;
    }

    /// <summary>True while the shown object is present in the latest object list.</summary>
    public bool HasObject { get => _hasObject; private set => SetField(ref _hasObject, value); }

    public string Name { get => _name; private set => SetField(ref _name, value); }

    public string TypeName { get => _typeName; private set => SetField(ref _typeName, value); }

    public ReconcilableCollection<PropertyVM> Properties { get; } = [];

    public ReconcilableCollection<FunctionVM> Functions { get; } = [];

    /// <param name="handle">object to show, null to show nothing</param>
    public void Show(ObjectHandle? handle)
    {
        if (_model?.Handle == handle) return;

        ReleaseModel();
        Properties.Clear();
        Functions.Clear();
        if (handle is { } shown)
        {
            _model = new ObjectPropertiesModel(_client, _objects, shown);
            _model.Changed += ApplySource;
        }
        ApplySource();
    }

    public void Dispose() => ReleaseModel();

    private void ReleaseModel()
    {
        if (_model is null) return;
        _model.Changed -= ApplySource;
        _model.Dispose();
        _model = null;
    }

    private void ApplySource()
    {
        EditorObject? source = _model?.Source;
        HasObject = source is not null;
        Name = source?.Name ?? "";
        TypeName = source?.Type ?? "";
        if (_model is null || source is null)
        {
            Properties.Clear();
            Functions.Clear();
            return;
        }

        var properties = new List<PropertyVM>(_model.Properties.Count);
        foreach (EditorProperty property in _model.Properties)
        {
            PropertyVM? viewModel = Properties.FirstOrDefault(p => p.Name == property.Name && p.Kind == property.Kind)
                                    ?? PropertyVM.Create(_model, property);
            if (viewModel is null) continue;
            viewModel.Apply(property);
            properties.Add(viewModel);
        }
        Properties.Reconcile(properties);

        IReadOnlyList<EditorFunction> sourceFunctions = _model.Functions;
        var functions = new List<FunctionVM>(sourceFunctions.Count);
        foreach (EditorFunction function in sourceFunctions)
            functions.Add(Functions.FirstOrDefault(f => f.Name == function.Name) ?? new FunctionVM(_model, function.Name));
        Functions.Reconcile(functions);
    }
}
