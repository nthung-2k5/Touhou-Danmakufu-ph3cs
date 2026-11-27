namespace Danmakufu.Host;

/// <summary>
/// For the engine's "which objects ..." functions, which fill a caller's array with handles: one buffer for all of them (the engine
/// is only ever called from the game's thread) and the wrappers made from what came back.
/// </summary>
internal static class StageHandles
{
    // More than the stage can hold of any one kind (10000 shots)
    public static readonly int[] Buffer = new int[16384];

    /// <summary>Wrappers for the first <paramref name="count"/> handles in <see cref="Buffer"/>.</summary>
    public static T[] Wrap<T>(int count, Func<int, T> wrap) where T : StgObject
    {
        if (count <= 0) return [];
        var objects = new T[Math.Min(count, Buffer.Length)];
        for (int i = 0; i < objects.Length; i++) objects[i] = wrap(Buffer[i]);
        return objects;
    }
}
