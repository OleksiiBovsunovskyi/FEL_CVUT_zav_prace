using System.Text.Json;
using System.Text.Json.Serialization;

namespace AppView.Editor.Model;

/// <summary>Parses the JSON replies of the native editor channel.</summary>
internal static class EditorJson
{
    private static readonly JsonSerializerOptions Options = new()
    {
        PropertyNameCaseInsensitive = true,
        Converters = { new JsonStringEnumConverter() },
    };

    /// <returns>null, after logging the error, when the JSON is not a <typeparamref name="T"/></returns>
    public static T? Parse<T>(string json) where T : class
    {
        try
        {
            return JsonSerializer.Deserialize<T>(json, Options);
        }
        catch (JsonException ex)
        {
            Console.Error.WriteLine($"Editor JSON rejected: {ex.Message}");
            return null;
        }
    }
}
