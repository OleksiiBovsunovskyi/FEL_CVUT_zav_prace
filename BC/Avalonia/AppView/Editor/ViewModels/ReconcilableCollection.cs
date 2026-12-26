using System.Collections.ObjectModel;
using System.Collections.Specialized;
using System.ComponentModel;

namespace AppView.Editor.ViewModels;

/// <summary>Observable collection that can be updated to a desired list of items.</summary>
public sealed class ReconcilableCollection<T> : ObservableCollection<T> where T : class
{
    /// <summary>Most items added and removed with a notification each; more raise one Reset.</summary>
    private const int MaxSingleEdits = 64;

    /// <summary>
    /// Makes the collection hold the same items in the same order as <paramref name="desired"/>.
    /// Items already present are moved, not recreated.
    /// </summary>
    public void Reconcile(IReadOnlyList<T> desired)
    {
        var present = new HashSet<T>(Items, ReferenceEqualityComparer.Instance);
        var wanted = new HashSet<T>(desired, ReferenceEqualityComparer.Instance);
        int edits = Items.Count(item => !wanted.Contains(item)) + desired.Count(item => !present.Contains(item));
        if (edits > MaxSingleEdits)
        {
            ReplaceAll(desired);
            return;
        }

        for (int i = Count - 1; i >= 0; i--)
            if (!wanted.Contains(this[i])) RemoveAt(i);

        for (int i = 0; i < desired.Count; i++)
        {
            if (i < Count && ReferenceEquals(this[i], desired[i])) continue;
            if (present.Contains(desired[i])) Move(IndexOf(desired[i]), i);
            else Insert(i, desired[i]);
        }
    }

    private void ReplaceAll(IReadOnlyList<T> desired)
    {
        CheckReentrancy();
        Items.Clear();
        foreach (T item in desired) Items.Add(item);
        OnPropertyChanged(new PropertyChangedEventArgs(nameof(Count)));
        OnPropertyChanged(new PropertyChangedEventArgs("Item[]"));
        OnCollectionChanged(new NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction.Reset));
    }
}
