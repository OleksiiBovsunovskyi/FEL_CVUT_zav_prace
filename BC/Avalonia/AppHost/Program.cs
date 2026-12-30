using AppView;
using Avalonia;

namespace AppHost;

internal static class Program
{
    /// <param name="args">see <see cref="RendererApp.Run{TApp}"/></param>
    [STAThread]
    public static int Main(string[] args) => RendererApp.Run<App>(args);

    /// <summary>Called by the XAML previewer.</summary>
    public static AppBuilder BuildAvaloniaApp() => RendererApp.Build<App>();
}
