using System.Collections.ObjectModel;

namespace AppView.Editor.ViewModels;

public static class ObservableCollectionExtensions
{
    /// <summary>
    /// Makes the collection hold the same items in the same order as <paramref name="desired"/>.
    /// Items already present are moved, not recreated.
    /// </summary>
    public static void Reconcile<T>(this ObservableCollection<T> target, IReadOnlyList<T> desired) where T : class
    {
        var wanted = new HashSet<T>(desired, ReferenceEqualityComparer.Instance as IEqualityComparer<T>);
        for (int i = target.Count - 1; i >= 0; i--)
            if (!wanted.Contains(target[i])) target.RemoveAt(i);

        for (int i = 0; i < desired.Count; i++)
        {
            if (i < target.Count && ReferenceEquals(target[i], desired[i])) continue;
            int current = target.IndexOf(desired[i]);
            if (current >= 0) target.Move(current, i);
            else target.Insert(i, desired[i]);
        }
    }
}
