using Avalonia;
using Avalonia.Controls;

namespace AppView.CustomControlls.SidePane;

// Openable side panel
public class SidePane : ContentControl
{
    public static readonly StyledProperty<bool> IsOpenProperty =
        AvaloniaProperty.Register<SidePane, bool>(nameof(IsOpen), true);

    /// <summary>Whether the content is shown; 
    /// the button is always shown.</summary>
    public bool IsOpen
    {
        get => GetValue(IsOpenProperty);
        set => SetValue(IsOpenProperty, value);
    }
}
