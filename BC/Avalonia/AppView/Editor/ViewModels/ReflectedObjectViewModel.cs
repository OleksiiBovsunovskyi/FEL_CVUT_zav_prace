using System.Collections.ObjectModel;
using AppView.Editor.Model;

namespace AppView.Editor.ViewModels;

/// <summary>One reflected object; its property and function collections change only when their membership changes.</summary>
public sealed class ReflectedObjectViewModel : ViewModelBase
{
    private readonly EditorClient _client;
    private string _name;
    private string _typeName;

    public ReflectedObjectViewModel(EditorClient client, EditorObject source)
    {
        _client = client;
        Handle = source.Handle;
        _name = source.Name;
        _typeName = source.Type;
        Apply(source);
    }

    public ObjectHandle Handle { get; }

    public string Name
    {
        get => _name;
        private set => SetField(ref _name, value);
    }

    public string TypeName
    {
        get => _typeName;
        private set => SetField(ref _typeName, value);
    }

    public ObservableCollection<PropertyViewModel> Properties { get; } = [];

    public ObservableCollection<FunctionViewModel> Functions { get; } = [];

    public void Apply(EditorObject source)
    {
        Name = source.Name;
        TypeName = source.Type;

        var properties = new List<PropertyViewModel>(source.Properties.Count);
        foreach (EditorProperty property in source.Properties)
        {
            PropertyViewModel? existing = Properties.FirstOrDefault(p => p.Name == property.Name && p.Kind == property.Kind);
            PropertyViewModel? viewModel = existing ?? PropertyViewModel.Create(_client, Handle, property);
            if (viewModel is null) continue;
            viewModel.Apply(property);
            properties.Add(viewModel);
        }
        Properties.Reconcile(properties);

        var functions = new List<FunctionViewModel>(source.Functions.Count);
        foreach (EditorFunction function in source.Functions)
        {
            FunctionViewModel? existing = Functions.FirstOrDefault(f => f.Name == function.Name);
            if (existing is null) existing = new FunctionViewModel(_client, Handle, function);
            else existing.Apply(function);
            functions.Add(existing);
        }
        Functions.Reconcile(functions);
    }
}
