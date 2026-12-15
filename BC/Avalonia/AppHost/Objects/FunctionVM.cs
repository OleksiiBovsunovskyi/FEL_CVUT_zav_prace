using System.Text;
using System.Text.Json;
using System.Windows.Input;
using AppView.Editor.Model;
using AppView.Editor.ViewModels;

namespace AppHost.Objects;

/// <summary>Reflected function; <see cref="ResultText"/> shows the last call as `field = value` lines or the error.</summary>
public sealed class FunctionVM : ViewModelBase
{
    private readonly ObjectPropertiesModel _model;
    private string _resultText = "";

    public FunctionVM(ObjectPropertiesModel model, string name)
    {
        _model = model;
        Name = name;
        Call = new DelegateCommand(Invoke);
    }

    public string Name { get; }

    public string ResultText
    {
        get => _resultText;
        private set => SetField(ref _resultText, value);
    }

    public ICommand Call { get; }

    private async void Invoke() => ResultText = Format(await _model.Call(Name));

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
