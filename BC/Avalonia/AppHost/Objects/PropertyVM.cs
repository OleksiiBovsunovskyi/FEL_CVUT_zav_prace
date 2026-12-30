using System.Numerics;
using System.Runtime.CompilerServices;
using System.Text.Json;
using AppView.Editor.Model;
using AppView.Editor.ViewModels;

namespace AppHost.Objects;

/// <summary>
/// One reflected property. Value setters write through <see cref="ObjectPropertiesModel"/>;
/// values applied from an engine reply are not written back.
/// </summary>
public abstract class PropertyVM : ViewModelBase
{
    private readonly ObjectPropertiesModel _model;
    private bool _applyingEngineValue;

    protected PropertyVM(ObjectPropertiesModel model, string name, EditorValueKind kind)
    {
        _model = model;
        Name = name;
        Kind = kind;
    }

    public string Name { get; }

    public EditorValueKind Kind { get; }

    /// <summary>Copies the engine's value into this view model; notifies only the fields that changed.</summary>
    public void Apply(EditorProperty property)
    {
        _applyingEngineValue = true;
        try { ApplyValue(property); }
        finally { _applyingEngineValue = false; }
    }

    /// <returns>a view model for the property's kind, null for a kind without an editor</returns>
    public static PropertyVM? Create(ObjectPropertiesModel model, EditorProperty property) =>
        property.Kind switch
        {
            EditorValueKind.Bool => new BoolPropertyVM(model, property.Name),
            EditorValueKind.Int => new IntPropertyVM(model, property.Name),
            EditorValueKind.Float => new FloatPropertyVM(model, property.Name),
            EditorValueKind.Enum => new EnumPropertyVM(model, property.Name),
            EditorValueKind.Vec3 => new Vec3PropertyVM(model, property.Name),
            EditorValueKind.Quat => new RotationPropertyVM(model, property.Name),
            EditorValueKind.String => new StringPropertyVM(model, property.Name),
            _ => null,
        };

    protected abstract void ApplyValue(EditorProperty property);

    /// <summary>Sends a user edit; edits that originate from <see cref="Apply"/> are dropped.</summary>
    protected void Commit(Action<ObjectPropertiesModel, string> send)
    {
        if (_applyingEngineValue) return;
        send(_model, Name);
    }

    protected bool IsApplyingEngineValue => _applyingEngineValue;

    /// <returns>value as shown by a NumericVariableField; 0 when decimal cannot hold it</returns>
    protected static decimal ToFieldValue(float value) => MathF.Abs(value) < (float)decimal.MaxValue ? (decimal)value : 0m;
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
        get => ToFieldValue(_value);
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

/// <summary>Three numbers edited one at a time and sent together.</summary>
public abstract class VectorPropertyVM(ObjectPropertiesModel model, string name, EditorValueKind kind)
    : PropertyVM(model, name, kind)
{
    private Vector3 _value;

    /// <summary>Decimal because NumericVariableField.Value is decimal; a cleared field is ignored.</summary>
    public decimal? X { get => ToFieldValue(_value.X); set => SetAxis(0, value); }

    /// <inheritdoc cref="X"/>
    public decimal? Y { get => ToFieldValue(_value.Y); set => SetAxis(1, value); }

    /// <inheritdoc cref="X"/>
    public decimal? Z { get => ToFieldValue(_value.Z); set => SetAxis(2, value); }

    protected Vector3 Value => _value;

    protected abstract void Send(ObjectPropertiesModel model, string name, Vector3 value);

    /// <summary>Replaces the shown numbers without sending them.</summary>
    protected void Show(Vector3 value)
    {
        Vector3 previous = _value;
        _value = value;
        if (previous.X != value.X) Notify(nameof(X));
        if (previous.Y != value.Y) Notify(nameof(Y));
        if (previous.Z != value.Z) Notify(nameof(Z));
    }

    /// <returns>number at index in the property's JSON array, 0 when it is absent</returns>
    protected static float Component(EditorProperty property, int index) =>
        property.Value.ValueKind == JsonValueKind.Array && index < property.Value.GetArrayLength() &&
        property.Value[index].ValueKind == JsonValueKind.Number
            ? property.Value[index].GetSingle()
            : 0f;

    private void SetAxis(int axis, decimal? field, [CallerMemberName] string? axisName = null)
    {
        if (field is null)
        {
            Notify(axisName);
            return;
        }
        if (field == ToFieldValue(_value[axis])) return;
        Vector3 next = _value;
        next[axis] = (float)field.Value;
        _value = next;
        Notify(axisName);
        Commit((m, n) => Send(m, n, next));
    }
}

public sealed class Vec3PropertyVM(ObjectPropertiesModel model, string name)
    : VectorPropertyVM(model, name, EditorValueKind.Vec3)
{
    protected override void ApplyValue(EditorProperty property) =>
        Show(new Vector3(Component(property, 0), Component(property, 1), Component(property, 2)));

    protected override void Send(ObjectPropertiesModel model, string name, Vector3 value) => model.SetVec3(name, value);
}

/// <summary>Quaternion shown and edited as <see cref="EulerRotation"/> degrees.</summary>
public sealed class RotationPropertyVM(ObjectPropertiesModel model, string name)
    : VectorPropertyVM(model, name, EditorValueKind.Quat)
{
    /// <summary>Typed degrees stay on screen while the engine holds the rotation they describe.</summary>
    protected override void ApplyValue(EditorProperty property)
    {
        var rotation = new Quaternion(
            Component(property, 0), Component(property, 1), Component(property, 2), Component(property, 3));
        if (!EulerRotation.Describes(Value, rotation)) Show(EulerRotation.ToDegrees(rotation));
    }

    protected override void Send(ObjectPropertiesModel model, string name, Vector3 value) =>
        model.SetQuat(name, EulerRotation.ToQuaternion(value));
}

public sealed class StringPropertyVM(ObjectPropertiesModel model, string name)
    : PropertyVM(model, name, EditorValueKind.String)
{
    private string _value = "";

    public string? Value
    {
        get => _value;
        set
        {
            string next = value ?? "";
            if (!SetField(ref _value, next)) return;
            Commit((m, n) => m.SetString(n, next));
        }
    }

    protected override void ApplyValue(EditorProperty property) =>
        Value = property.Value.ValueKind == JsonValueKind.String ? property.Value.GetString() : "";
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
                if (!IsApplyingEngineValue) Notify();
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
