namespace Danmakufu.Host;

/// <summary>
/// A file being loaded in the background: what <see cref="Texture.PreloadAsync"/>, <see cref="Sound.PreloadAsync"/> and
/// <see cref="Mesh.PreloadAsync"/> return. The load goes on whether or not anything waits for it, and is not a task: stopping the task that waits does not stop it.
/// <code>
/// AssetLoad boss = Texture.PreloadAsync(ScriptDirectory + "boss.png");
/// if (!await boss) { /* missing or broken */ }     // in an async DanmakuTask
/// yield return boss.Done;                          // in an iterator; then boss.Succeeded
/// await AssetLoad.All(boss, bullets, music);
/// </code>
/// How many frames a load takes differs from run to run: in a stage, don't let what happens in the game depend on it, or a replay will
/// not play back the same.
/// </summary>
public sealed class AssetLoad
{
    // PreloadState (Assets/PreloadList.hpp)
    private const int Loading = 1;
    private const int Ready = 2;

    private readonly Func<string, int> _state;
    private bool? _result;

    internal AssetLoad(string path, Func<string, int> state)
    {
        Path = path;
        _state = state;
    }

    /// <summary>The path that was asked for.</summary>
    public string Path { get; }

    /// <summary>
    /// True once the file is ready, or could not be loaded. (Once seen, the outcome stays: letting go of the file later changes nothing.)
    /// </summary>
    public bool IsDone
    {
        get
        {
            if (_result is null && _state(Path) is var state && state != Loading) _result = state == Ready;
            return _result is not null;
        }
    }

    /// <summary>
    /// True once the file is ready. False while it loads, if it does not exist or cannot be decoded, and if it was let go of
    /// (<c>Unload</c>) before anything saw it ready.
    /// </summary>
    public bool Succeeded => IsDone && _result == true;

    /// <summary>A wait for its end, however it ends, for <c>yield return</c>, <c>Wait.Any</c> and <c>Wait.All</c>.</summary>
    public Yield Done => Wait.Until(() => IsDone);

    /// <summary>Lets an <c>async DanmakuTask</c> wait for it; the value is <see cref="Succeeded"/>: <c>if (!await load) ...</c>.</summary>
    public ResultAwaiter<bool> GetAwaiter() => new(Done, () => Succeeded);

    /// <summary>A wait until every one of <paramref name="loads"/> is done. Ask each for <see cref="Succeeded"/> after it.</summary>
    public static Yield All(params ReadOnlySpan<AssetLoad> loads)
    {
        AssetLoad[] all = loads.ToArray();
        return Wait.Until(() => Array.TrueForAll(all, load => load.IsDone));
    }
}
