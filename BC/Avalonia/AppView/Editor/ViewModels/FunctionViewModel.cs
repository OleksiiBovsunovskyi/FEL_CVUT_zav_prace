using System.Text;
using System.Text.Json;
using System.Windows.Input;
using AppView.Editor.Model;

namespace AppView.Editor.ViewModels;

/// <summary>Reflected function; <see cref="ResultText"/> shows the last call as `field = value` lines or the error.</summary>
public sealed class FunctionViewModel : ViewModelBase
{
    private readonly EditorClient _client;
    private readonly ObjectHandle _handle;
    private string? _resultType;
    private string _resultText = "";

    public FunctionViewModel(EditorClient client, ObjectHandle handle, EditorFunction function)
    {
        _client = client;
        _handle = handle;
        Name = function.Name;
        _resultType = function.Result;
        Call = new DelegateCommand(Invoke);
    }

    public string Name { get; }

    /// <summary>Type name of the returned value, null for a void function.</summary>
    public string? ResultType
    {
        get => _resultType;
        private set => SetField(ref _resultType, value);
    }

    public string ResultText
    {
        get => _resultText;
        private set => SetField(ref _resultText, value);
    }

    public ICommand Call { get; }

    public void Apply(EditorFunction function) => ResultType = function.Result;

    private void Invoke()
    {
        EditorRequestId id = _client.Call(_handle, Name);
        void OnResult(EditorRequestId replyId, EditorCallResult result)
        {
            if (replyId != id) return;
            _client.CallResultReceived -= OnResult;
            ResultText = Format(result);
        }
        _client.CallResultReceived += OnResult;
        _client.RequestSnapshot();
    }

    private static string Format(EditorCallResult result)
    {
        if (result.Error is not null) return $"error: {result.Error}";
        if (result.Type is null) return "ok";

        var text = new StringBuilder();
        foreach (EditorField field in result.Fields)
        {
            if (text.Length > 0) text.Append('\n');
            string value = field.Value.ValueKind == JsonValueKind.String
                ? field.Value.GetString() ?? ""
                : field.Value.GetRawText();
            text.Append(field.Name).Append(" = ").Append(value);
        }
        return text.ToString();
    }
}
