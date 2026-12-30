using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.Platform.Storage;

namespace AppHost.Levels;

/// <summary>Loads a level file picked in a file dialog, and saves the level.</summary>
public partial class LevelsUIView : UserControl
{
    private static readonly FilePickerFileType LevelFileType = new("Level") { Patterns = ["*.json"] };

    public LevelsUIView() => InitializeComponent();

    private async void OnLoadClick(object? sender, RoutedEventArgs e)
    {
        if (DataContext is not LevelsVM levels || TopLevel.GetTopLevel(this)?.StorageProvider is not { } storage) return;
        IReadOnlyList<IStorageFile> files = await storage.OpenFilePickerAsync(new FilePickerOpenOptions
        {
            Title = "Load level",
            FileTypeFilter = [LevelFileType],
            SuggestedStartLocation = await FolderOf(levels.LevelFile, storage),
        });
        if (files.Count > 0 && files[0].TryGetLocalPath() is { } file) await levels.Load(file);
    }

    private async void OnSaveAsClick(object? sender, RoutedEventArgs e)
    {
        if (DataContext is not LevelsVM levels || TopLevel.GetTopLevel(this)?.StorageProvider is not { } storage) return;
        IStorageFile? picked = await storage.SaveFilePickerAsync(new FilePickerSaveOptions
        {
            Title = "Save level as",
            FileTypeChoices = [LevelFileType],
            DefaultExtension = "json",
            ShowOverwritePrompt = true,
            SuggestedFileName = Path.GetFileName(levels.LevelFile),
            SuggestedStartLocation = await FolderOf(levels.LevelFile, storage),
        });
        if (picked?.TryGetLocalPath() is { } file) levels.SaveAs(file);
    }

    /// <returns>null when file is empty or its folder does not exist</returns>
    private static async Task<IStorageFolder?> FolderOf(string file, IStorageProvider storage) =>
        Path.GetDirectoryName(file) is { Length: > 0 } folder ? await storage.TryGetFolderFromPathAsync(folder) : null;
}
