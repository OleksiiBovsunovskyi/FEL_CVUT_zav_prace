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

    /// <summary>Raised when a snapshot requested with <see cref="RequestSnapshot"/> arrives.</summary>
    public event Action<EditorSnapshot>? SnapshotReceived;

    /// <summary>Raised when the reply to a <see cref="Call"/> arrives.</summary>
    public event Action<EditorRequestId, EditorCallResult>? CallResultReceived;

    /// <summary>Queues a snapshot request; the reply raises <see cref="SnapshotReceived"/>.</summary>
    public void RequestSnapshot() => _renderer.EditorRequestSnapshot();

    public void SetBool(ObjectHandle obj, string property, bool value) =>
        _renderer.EditorSetBool(obj, property, value);

    public void SetInt(ObjectHandle obj, string property, int value) =>
        _renderer.EditorSetInt(obj, property, value);

    public void SetFloat(ObjectHandle obj, string property, float value) =>
        _renderer.EditorSetFloat(obj, property, value);

    public void SetEnum(ObjectHandle obj, string property, long value) =>
        _renderer.EditorSetEnum(obj, property, value);

    public void Rename(ObjectHandle obj, string name) => _renderer.EditorRename(obj, name);

    /// <summary>Queues a function call; the reply raises <see cref="CallResultReceived"/> with the returned id.</summary>
    public EditorRequestId Call(ObjectHandle obj, string function)
    {
        var id = new EditorRequestId(++_lastRequestId);
        _renderer.EditorCall(obj, function, id);
        return id;
    }

    internal void ReceiveSnapshotJson(string json)
    {
        EditorSnapshot? snapshot = Parse<EditorSnapshot>(json);
        if (snapshot is not null) SnapshotReceived?.Invoke(snapshot);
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
