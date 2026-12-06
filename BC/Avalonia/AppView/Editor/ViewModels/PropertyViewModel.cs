using System.Text.Json;
using AppView.Editor.Model;

namespace AppView.Editor.ViewModels;

/// <summary>
/// One reflected property. Value setters send the matching editor_set_* call and request a snapshot;
/// values applied from a snapshot are not sent back.
/// </summary>
public abstract class PropertyViewModel : ViewModelBase
{
    private readonly EditorClient _client;
    private readonly ObjectHandle _handle;
    private bool _applyingSnapshot;

    protected PropertyViewModel(EditorClient client, ObjectHandle handle, string name, EditorValueKind kind)
    {
        _client = client;
        _handle = handle;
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

    public static PropertyViewModel? Create(EditorClient client, ObjectHandle handle, EditorProperty property) =>
        property.Kind switch
        {
            EditorValueKind.Bool => new BoolPropertyViewModel(client, handle, property.Name),
            EditorValueKind.Int => new IntPropertyViewModel(client, handle, property.Name),
            EditorValueKind.Float => new FloatPropertyViewModel(client, handle, property.Name),
            EditorValueKind.Enum => new EnumPropertyViewModel(client, handle, property.Name),
            _ => null,
        };

    protected abstract void ApplyValue(EditorProperty property);

    /// <summary>Sends a user edit; edits that originate from <see cref="Apply"/> are dropped.</summary>
    protected void Commit(Action<EditorClient, ObjectHandle, string> send)
    {
        if (_applyingSnapshot) return;
        send(_client, _handle, Name);
        _client.RequestSnapshot();
    }

    protected bool IsApplyingSnapshot => _applyingSnapshot;
}

public sealed class BoolPropertyViewModel(EditorClient client, ObjectHandle handle, string name)
    : PropertyViewModel(client, handle, name, EditorValueKind.Bool)
{
    private bool _value;

    public bool Value
    {
        get => _value;
        set
        {
            if (!SetField(ref _value, value)) return;
            Commit((c, h, n) => c.SetBool(h, n, value));
        }
    }

    protected override void ApplyValue(EditorProperty property) =>
        Value = property.Value.ValueKind == JsonValueKind.True;
}

public sealed class IntPropertyViewModel(EditorClient client, ObjectHandle handle, string name)
    : PropertyViewModel(client, handle, name, EditorValueKind.Int)
{
    private int _value;

    /// <summary>Decimal because NumericUpDown.Value is decimal; a cleared field is ignored.</summary>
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
            Commit((c, h, n) => c.SetInt(h, n, next));
        }
    }

    protected override void ApplyValue(EditorProperty property) =>
        Value = property.Value.ValueKind == JsonValueKind.Number && property.Value.TryGetInt32(out int v) ? v : 0;
}

public sealed class FloatPropertyViewModel(EditorClient client, ObjectHandle handle, string name)
    : PropertyViewModel(client, handle, name, EditorValueKind.Float)
{
    private float _value;

    /// <summary>Decimal because NumericUpDown.Value is decimal; a cleared field is ignored.</summary>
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
            Commit((c, h, n) => c.SetFloat(h, n, next));
        }
    }

    protected override void ApplyValue(EditorProperty property) =>
        SetField(ref _value, property.Value.ValueKind == JsonValueKind.Number ? property.Value.GetSingle() : 0f, nameof(Value));
}

public sealed class EnumPropertyViewModel(EditorClient client, ObjectHandle handle, string name)
    : PropertyViewModel(client, handle, name, EditorValueKind.Enum)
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
            Commit((c, h, n) => c.SetEnum(h, n, value.Value));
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
