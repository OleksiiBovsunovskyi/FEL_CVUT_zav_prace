using AppView;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Media;
using Avalonia.Themes.Fluent;

namespace AppHostNoEditor;

/// <summary>Target without avalonia UI.</summary>
internal sealed class App : Application
{
    public override void Initialize() => Styles.Add(new FluentTheme());

    public override void OnFrameworkInitializationCompleted()
    {
        if (ApplicationLifetime is IClassicDesktopStyleApplicationLifetime desktop)
            desktop.MainWindow = CreateWindow();
        base.OnFrameworkInitializationCompleted();
    }

    private static Window CreateWindow()
    {
        var renderer = new RendererView();
        var window = new Window
        {
            Title = "Render",
            Width = 1280,
            Height = 720,
            Background = Brushes.Black,
            Content = renderer,
        };
        window.Opened += (_, _) => renderer.Focus();
        return window;
    }
}
