using System.Windows.Input;

namespace AppView.Editor.ViewModels;

/// <summary>ICommand that is always executable and runs the given action.</summary>
public sealed class DelegateCommand(Action execute) : ICommand
{
    public event EventHandler? CanExecuteChanged
    {
        add { }
        remove { }
    }

    public bool CanExecute(object? parameter) => true;

    public void Execute(object? parameter) => execute();
}
