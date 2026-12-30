using AppView;

namespace AppHostNoEditor;

internal static class Program
{
    /// <param name="args">see <see cref="RendererApp.Run{TApp}"/></param>
    [STAThread]
    public static int Main(string[] args) => RendererApp.Run<App>(args);
}
