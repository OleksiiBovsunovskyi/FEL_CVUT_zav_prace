using System.Runtime.InteropServices;
using System.Text.Json;

namespace AppView.Editor.Model;

/// <summary>Reflected object identity; layout matches ObjectHandle in the native editor ABI.</summary>
[StructLayout(LayoutKind.Sequential)]
public readonly record struct ObjectHandle(uint Slot, uint Generation);

/// <summary>
/// Version of the engine's object list, 0 for the empty list a client starts with.
/// Layout matches ObjectsRevision in the native editor ABI.
/// </summary>
[StructLayout(LayoutKind.Sequential)]
public readonly record struct ObjectsRevision(ulong Value);

/// <summary>Identifies one editor_call; layout matches EditorRequestId in the native editor ABI.</summary>
[StructLayout(LayoutKind.Sequential)]
public readonly record struct EditorRequestId(ulong Value);

/// <summary>Value type of a reflected property or call result field.</summary>
public enum EditorValueKind
{
    Bool,
    Int,
    Float,
    Enum,
    /// <summary>JSON array [x,y,z].</summary>
    Vec3,
    /// <summary>JSON array [x,y,z,w].</summary>
    Quat,
    String,
}

public sealed record EditorEnumerator(string Name, long Value);

public sealed record EditorProperty
{
    public string Name { get; init; } = "";
    public EditorValueKind Kind { get; init; }
    public JsonElement Value { get; init; }
    public IReadOnlyList<EditorEnumerator> Enumerators { get; init; } = [];
}

public sealed record EditorFunction
{
    public string Name { get; init; } = "";
    public string? Result { get; init; }
}

/// <summary>Reflected object type with the editor functions of its objects.</summary>
public sealed record EditorObjectType
{
    public string Name { get; init; } = "";
    public IReadOnlyList<EditorFunction> Functions { get; init; } = [];
}

public sealed record EditorObject
{
    public uint Slot { get; init; }
    public uint Generation { get; init; }
    public string Name { get; init; } = "";
    /// <summary>Name of an <see cref="EditorObjectType"/>.</summary>
    public string Type { get; init; } = "";

    public ObjectHandle Handle => new(Slot, Generation);
}

/// <summary>Every reflected object of the engine at one revision.</summary>
public sealed record EditorObjectList
{
    public ulong Revision { get; init; }
    public IReadOnlyList<EditorObjectType> Types { get; init; } = [];
    public IReadOnlyList<EditorObject> Objects { get; init; } = [];
}

/// <summary>Property values of one object.</summary>
public sealed record EditorObjectProperties
{
    public uint Slot { get; init; }
    public uint Generation { get; init; }
    public IReadOnlyList<EditorProperty> Properties { get; init; } = [];

    public ObjectHandle Handle => new(Slot, Generation);
}

public sealed record EditorField
{
    public string Name { get; init; } = "";
    public EditorValueKind Kind { get; init; }
    public JsonElement Value { get; init; }
}

/// <summary>Reply to editor_call: Error is set on failure, Type is null for a void function.</summary>
public sealed record EditorCallResult
{
    public string Function { get; init; } = "";
    public string? Type { get; init; }
    public string? Error { get; init; }
    public IReadOnlyList<EditorField> Fields { get; init; } = [];
}
