using System.Text.Json;
using AppView.Editor.Model;
using AppView.Editor.ViewModels;

namespace AppHost.Objects;

/// <summary>
/// One reflected property. Value setters write through <see cref="ObjectPropertiesModel"/>;
/// values applied from a snapshot are not written back.
/// </summary>
public abstract class PropertyVM : ViewModelBase
{
    private readonly ObjectPropertiesModel _model;
    private bool _applyingSnapshot;

    protected PropertyVM(ObjectPropertiesModel model, string name, EditorValueKind kind)
    {
        _model = model;
        Name = name;
        Kind = kind;
    }

    public string Name { get; }

    public EditorValueKind Kind { get; }

    /// <summary>Copies the snapshot value into this view model; notifies only the fields that changed.</summary>
    public void Apply(EditorProperty property)
    {
        _applyingSnapshot = true;
        try { ApplyValue(property); }
        finally { _applyingSnapshot = false; }
    }

    /// <returns>a view model for the property's kind, null for a kind without an editor</returns>
    public static PropertyVM? Create(ObjectPropertiesModel model, EditorProperty property) =>
        property.Kind switch
        {
            EditorValueKind.Bool => new BoolPropertyVM(model, property.Name),
            EditorValueKind.Int => new IntPropertyVM(model, property.Name),
            EditorValueKind.Float => new FloatPropertyVM(model, property.Name),
            EditorValueKind.Enum => new EnumPropertyVM(model, property.Name),
            _ => null,
        };

    protected abstract void ApplyValue(EditorProperty property);

    /// <summary>Sends a user edit; edits that originate from <see cref="Apply"/> are dropped.</summary>
    protected void Commit(Action<ObjectPropertiesModel, string> send)
    {
        if (_applyingSnapshot) return;
        send(_model, Name);
    }

    protected bool IsApplyingSnapshot => _applyingSnapshot;
}

public sealed class BoolPropertyVM(ObjectPropertiesModel model, string name)
    : PropertyVM(model, name, EditorValueKind.Bool)
{
    private bool _value;

    public bool Value
    {
        get => _value;
        set
        {
            if (!SetField(ref _value, value)) return;
            Commit((m, n) => m.SetBool(n, value));
        }
    }

    protected override void ApplyValue(EditorProperty property) =>
        Value = property.Value.ValueKind == JsonValueKind.True;
}

public sealed class IntPropertyVM(ObjectPropertiesModel model, string name)
    : PropertyVM(model, name, EditorValueKind.Int)
{
    private int _value;

    /// <summary>Decimal because NumericVariableField.Value is decimal; a cleared field is ignored.</summary>
    public decimal? Value
    {
        get => _value;
        set
        {
            if (value is null)
            {
                Notify();
                return;
            }
            int next = (int)Math.Clamp(Math.Round(value.Value), int.MinValue, int.MaxValue);
            if (!SetField(ref _value, next)) return;
            Commit((m, n) => m.SetInt(n, next));
        }
    }

    protected override void ApplyValue(EditorProperty property) =>
        Value = property.Value.ValueKind == JsonValueKind.Number && property.Value.TryGetInt32(out int v) ? v : 0;
}

public sealed class FloatPropertyVM(ObjectPropertiesModel model, string name)
    : PropertyVM(model, name, EditorValueKind.Float)
{
    private float _value;

    /// <summary>Decimal because NumericVariableField.Value is decimal; a cleared field is ignored.</summary>
    public decimal? Value
    {
        get => float.IsFinite(_value) ? (decimal)_value : 0m;
        set
        {
            if (value is null)
            {
                Notify();
                return;
            }
            if (value == Value) return;
            float next = (float)value.Value;
            if (!SetField(ref _value, next)) return;
            Commit((m, n) => m.SetFloat(n, next));
        }
    }

    protected override void ApplyValue(EditorProperty property) =>
        SetField(ref _value, property.Value.ValueKind == JsonValueKind.Number ? property.Value.GetSingle() : 0f, nameof(Value));
}

public sealed class EnumPropertyVM(ObjectPropertiesModel model, string name)
    : PropertyVM(model, name, EditorValueKind.Enum)
{
    private IReadOnlyList<EditorEnumerator> _enumerators = [];
    private EditorEnumerator? _selected;

    public IReadOnlyList<EditorEnumerator> Enumerators
    {
        get => _enumerators;
        private set => SetField(ref _enumerators, value);
    }

    public EditorEnumerator? Selected
    {
        get => _selected;
        set
        {
            if (value is null)
            {
                if (!IsApplyingSnapshot) Notify();
                return;
            }
            if (!SetField(ref _selected, value)) return;
            Commit((m, n) => m.SetEnum(n, value.Value));
        }
    }

    protected override void ApplyValue(EditorProperty property)
    {
        if (!_enumerators.SequenceEqual(property.Enumerators))
            Enumerators = property.Enumerators;

        long wanted = property.Value.ValueKind == JsonValueKind.Number ? property.Value.GetInt64() : 0;
        Selected = _enumerators.FirstOrDefault(e => e.Value == wanted);
    }
}
