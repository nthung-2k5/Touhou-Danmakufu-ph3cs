# Writing scripts

A script is a C# class in a DLL. The engine hosts .NET in-process, finds the classes marked `[Script]` in the DLLs under
`script/`, and runs the one you pick on the select screen. There is no script language to learn and nothing to compile at
run time: you build the DLL with `dotnet build` and the engine loads it.

## Getting started

Install the template once, then create a project next to the engine's folder:

```
dotnet new install managed/Templates/danmakufu-script
dotnet new danmakufu-script -n MyAttack --kind single --engine <path to bin_th_dnh>
cd MyAttack
dotnet build
```

`--kind` is `single` (a boss attack) or `stage` (a stage timeline). The project references `Danmakufu.Host.dll` from the
engine folder and builds into `<engine>/script/MyAttack/`, so after `dotnet build` the script is on the select screen. The
`Danmakufu.Host.xml` beside the DLL gives your editor the documentation of every type used below.

### Hot reload

Script DLLs are loaded from a copy of their bytes, so you can rebuild while a stage is running. About a second after the
file stops changing the stage restarts on the new build. F5 (or Backspace) restarts it by hand, and R goes back to the
select screen. If the old build is still referenced after it ended (a static field, a thread, an event handler), the log
says so ten seconds later.

## The shape of a script

```csharp
using Danmakufu.Host;

[Script(ScriptType.Stage, Title = "My stage", Text = "Shown under the list")]
public sealed class MyStage : DanmakufuScript
{
    public override void Initialize() { }            // once, before the first frame

    public override IEnumerable<object?> MainLoop()  // the script's timeline
    {
        yield return Frames(60);                      // wait one second
        Shot.CreateA1(192, 100, 3, 90, DS.BALL_M_RED, 10);
        yield return null;                            // wait one frame
        CloseStage();
    }
}
```

The `[Script]` attribute is read from the DLL's metadata without running it, so its arguments are constants. `ScriptType`
is `Single`, `Plural`, `Stage`, `Package` or `Player`, the same kinds as the old `#TouhouDanmakufu[...]` header. One DLL
can hold several scripts.

### Tasks

`MainLoop` is a coroutine: each `yield return null` ends the frame for it. `yield return Frames(n)` waits `n` frames.
`AddTask(routine)` starts another coroutine that runs alongside; it starts on the next frame. A script ends when
`MainLoop` and every task it started have finished (a stage script ends with `CloseStage()`).

```csharp
public override void Initialize() => AddTask(Spin());

IEnumerable<object?> Spin()
{
    for (int frame = 0; ; frame++)
    {
        Shot.CreateA1(192, 120, 2, frame * 7, DS.RICE_S_BLUE, 0);
        yield return Frames(3);
    }
}
```

### Boss attacks

A `Single` script derives from `BossStep`. The engine makes the boss (`Boss`), gives it `Life` and runs your `MainLoop`.
Register the hit circles every frame (`Boss.SetIntersectionCircleToShot` for the player's shots,
`SetIntersectionCircleToPlayer` for touching the boss), and call `Boss.Delete()` and `CloseScript()` when `Boss.Life` is
gone. A `Plural` script puts steps in a `BossScene` (`scene.Add(group, new MyStep())`, then `AddTask(scene.Run())`); a stage
starts it with `StartScript(new MyPlural())` and waits for `ChildScript.IsClosed`. `managed/Scripts/ExRumia` is a complete
example of a normal attack, a spell card, a plural script and a stage.

## Events

The stage reports what happens through virtual methods. Override the ones you want on your script, a boss step or a
player script (all derive from `StageEventHandler`):

| Method | When |
| --- | --- |
| `OnGraze` | the player grazed a shot |
| `OnPlayerHit` | the player was hit and the deathbomb window opened |
| `OnPlayerShootdown` / `OnPlayerRebirth` | a life was lost / the player is back |
| `OnPlayerSpell` | the Bomb key started a bomb (a player script performs it, then calls `Player.EndSpell`) |
| `OnShotDeleted` / `OnPlayerShotDeleted` | a shot ended, and how |
| `OnItemGet` / `OnItemCollect` / `OnItemCancel` | item pickup, start of collection, cancel |

The events of a frame are delivered together before any task runs. A handler that throws is logged and does not stop the
stage.

## Data that outlives a script

`CommonData` holds named numbers, bools, strings and arrays in named areas, shared by everything in the process (a package
script can hand values to its stages). `Set`, `Get<T>(key, fallback)`, `Contains`, `Remove`, `ClearArea`, and `Save(path,
area)` / `Load(path, area)` for files. The file format is this engine's own, not the old one's.

## Replays and determinism

Every stage records its keys, so the end scene can save a replay and play it back. Playback re-runs the script with the
same seed and keys, so the script must behave the same way each time. Use `Stage.Rand` / `Stage.RandInt` for random
numbers (not `System.Random`), do not read the clock, and keep state in the script or in `CommonData`. A replay that
diverges is the sign of a script that breaks one of these rules.

## Paths

`ScriptDirectory` is the folder the DLL is in, relative to the engine, ending with `/`; load your own assets with it
(`Boss.SetTexture(ScriptDirectory + "boss.png")`). Other paths are relative to the engine's folder. On Linux, paths are case
sensitive; the engine accepts `\` as a separator and finds a file whose name differs only by case, but it logs a warning
when it has to, so fix the spelling.
