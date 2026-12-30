using Avalonia;
using Avalonia.Vulkan;

namespace AppView;

/// <summary>Starts a desktop application that shows a <see cref="RendererView"/>.</summary>
public static class RendererApp
{
    /// <summary>Sets the data folder and start level of <see cref="RendererView"/>, then runs the application until its main window closes.</summary>
    /// <param name="args">folder holding app.dll, Shaders and Assets; level file to load.</param>
    /// <returns>exit code of the process</returns>
    public static int Run<TApp>(string[] args) where TApp : Application, new()
    {
        if (args.Length < 2)
            throw new ArgumentException("Expected two arguments: the folder holding app.dll and a level file");
        RendererView.DataRoot = Path.GetFullPath(args[0]);
        RendererView.StartLevel = Path.GetFullPath(args[1]);
        return Build<TApp>().StartWithClassicDesktopLifetime(args);
    }

    public static AppBuilder Build<TApp>() where TApp : Application, new() =>
        AppBuilder.Configure<TApp>()
            .UsePlatformDetect()
            .With(new Win32PlatformOptions
            {
                //Render with Vulkan to match engine backend
                RenderingMode = [Win32RenderingMode.Vulkan]
            })
            .With(new VulkanOptions
            {
                VulkanDeviceCreationOptions = new VulkanDeviceCreationOptions { PreferDiscreteGpu = true }
            });
}
