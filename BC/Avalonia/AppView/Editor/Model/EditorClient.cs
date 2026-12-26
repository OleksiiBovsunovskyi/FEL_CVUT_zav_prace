using System.Numerics;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace AppView.Editor.Model;

/// <summary>
/// Typed access to the native editor channel: queues property writes and calls, and parses the JSON replies.
/// Events are raised on the UI thread.
/// </summary>
public sealed class EditorClient
{
    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        PropertyNameCaseInsensitive = true,
        Converters = { new JsonStringEnumConverter() },
    };

    private readonly NativeRenderer _renderer;
    private ulong _lastRequestId;

    internal EditorClient(NativeRenderer renderer) => _renderer = renderer;

    /// <summary>Raised after <see cref="Objects"/> is replaced.</summary>
    public event Action<EditorObjectList>? ObjectsReceived;

    /// <summary>Raised when the reply to a <see cref="RequestProperties"/> arrives.</summary>
    public event Action<EditorObjectProperties>? PropertiesReceived;

    /// <summary>Raised when the reply to a <see cref="Call"/> arrives.</summary>
    public event Action<EditorRequestId, EditorCallResult>? CallResultReceived;

    /// <summary>Latest object list; empty until the first reply to <see cref="RequestObjects"/>.</summary>
    public EditorObjectList Objects { get; private set; } = new();

    /// <summary>Queues an object list request, answered only when the engine's list differs from <see cref="Objects"/>.</summary>
    public void RequestObjects() => _renderer.EditorRequestObjects(new ObjectsRevision(Objects.Revision));

    /// <summary>Queues a request for the object's property values; the reply raises <see cref="PropertiesReceived"/>.</summary>
    public void RequestProperties(ObjectHandle obj) => _renderer.EditorRequestProperties(obj);

    public void SetBool(ObjectHandle obj, string property, bool value) =>
        _renderer.EditorSetBool(obj, property, value);

    public void SetInt(ObjectHandle obj, string property, int value) =>
        _renderer.EditorSetInt(obj, property, value);

    public void SetFloat(ObjectHandle obj, string property, float value) =>
        _renderer.EditorSetFloat(obj, property, value);

    public void SetEnum(ObjectHandle obj, string property, long value) =>
        _renderer.EditorSetEnum(obj, property, value);

    public void SetVec3(ObjectHandle obj, string property, Vector3 value) =>
        _renderer.EditorSetVec3(obj, property, value);

    /// <param name="value">rotation; the engine normalizes it</param>
    public void SetQuat(ObjectHandle obj, string property, Quaternion value) =>
        _renderer.EditorSetQuat(obj, property, value);

    public void Rename(ObjectHandle obj, string name) => _renderer.EditorRename(obj, name);

    /// <summary>Queues a function call; the reply raises <see cref="CallResultReceived"/> with the returned id.</summary>
    public EditorRequestId Call(ObjectHandle obj, string function)
    {
        var id = new EditorRequestId(++_lastRequestId);
        _renderer.EditorCall(obj, function, id);
        return id;
    }

    internal void ReceiveObjectsJson(string json)
    {
        EditorObjectList? objects = Parse<EditorObjectList>(json);
        if (objects is null) return;
        Objects = objects;
        ObjectsReceived?.Invoke(objects);
    }

    internal void ReceivePropertiesJson(string json)
    {
        EditorObjectProperties? properties = Parse<EditorObjectProperties>(json);
        if (properties is not null) PropertiesReceived?.Invoke(properties);
    }

    internal void ReceiveCallResultJson(EditorRequestId id, string json)
    {
        EditorCallResult? result = Parse<EditorCallResult>(json);
        if (result is not null) CallResultReceived?.Invoke(id, result);
    }

    private static T? Parse<T>(string json) where T : class
    {
        try
        {
            return JsonSerializer.Deserialize<T>(json, JsonOptions);
        }
        catch (JsonException ex)
        {
            Console.Error.WriteLine($"Editor JSON rejected: {ex.Message}");
            return null;
        }
    }
}
