namespace Danmakufu.Host;

/// <summary>
/// Something tasks and signal connections can belong to: they end by themselves once it is deleted. Every stage object
/// (<see cref="StgObject"/>: enemies, shots, items ...), every drawn object (<see cref="DanmakufuObject"/>: sprites, text, meshes ...) and
/// every task (<see cref="TaskHandle"/>: gone once it has ended) is one, and a class of your own can be one too, for tasks that should
/// live exactly as long as it does.
/// <code>
/// AddTask(Pulse(title), owner: title);            // ends once the title sprite is deleted
/// AddTask(Aim(), owner: TaskHandle.Current);      // ends once the running task has ended
/// Events.PlayerHit.Connect(by => ..., owner: Boss);
/// </code>
/// It is asked once a frame for each task that belongs to it, and before each call of a listener. Once it says deleted, the tasks
/// and connections that belonged to it are gone even if it later says otherwise.
/// </summary>
public interface ITaskOwner
{
    /// <summary>Whether it is gone: its tasks end at the wait they are in, its connections are not called again.</summary>
    bool IsDeleted { get; }
}
