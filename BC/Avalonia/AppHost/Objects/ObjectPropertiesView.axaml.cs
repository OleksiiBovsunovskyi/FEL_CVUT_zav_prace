using Avalonia.Controls;
using Avalonia.Data;
using Avalonia.Input;

namespace AppHost.Objects;

/// <summary>Editor per property and button per function of the selected reflected object.</summary>
public partial class ObjectPropertiesView : UserControl
{
    public ObjectPropertiesView() => InitializeComponent();

    private void OnStringKeyDown(object? sender, KeyEventArgs e)
    {
        if (e.Key != Key.Enter || sender is not TextBox field) return;
        BindingOperations.GetBindingExpressionBase(field, TextBox.TextProperty)?.UpdateSource();
        e.Handled = true;
    }
}
