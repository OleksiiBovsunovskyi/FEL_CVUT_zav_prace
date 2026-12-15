using AppView.Editor.Model;
using AppView.Editor.ViewModels;

namespace AppHost.Objects;

/// <summary>One entry of the objects list.</summary>
public sealed class ObjectRowVM(ObjectHandle handle) : ViewModelBase
{
    private string _name = "";
    private string _typeName = "";

    public ObjectHandle Handle { get; } = handle;

    public string Name { get => _name; private set => SetField(ref _name, value); }

    public string TypeName { get => _typeName; private set => SetField(ref _typeName, value); }

    public void Apply(EditorObject source)
    {
        Name = source.Name;
        TypeName = source.Type;
    }
}
