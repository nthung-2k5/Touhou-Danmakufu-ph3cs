# Assets and build checks

The `Danmakufu.Host` package brings a compiler plug-in with the API (`Danmakufu.Analyzers`). It does two things while a script
builds, in `dotnet build` and in the editor alike:

- it **generates classes from your assets**, so a picture, a sound, an animation clip or a shot graphic is a name the compiler checks
  instead of a string or a number that only fails once the engine tries to load it;
- it writes the bodies of **typed common data** properties ([Typed areas](the-stage.md#typed-areas));
- it **reports frame-task and replay mistakes**: code that compiles but freezes the engine, throws at the first `await`, does nothing at
  all, or plays differently when the run is replayed.

Nothing has to be set up: a project made from the template has both. Every message has an id (`DMK...`), listed
[below](#every-diagnostic).

## The Assets class

Every file under the project's `assets/` folder is a property of the generated `Assets` class, holding the file's **full path**: the
DLL's folder (`Scheduler.DirectoryOf` of the script's assembly) and the file's path in it. A folder is a nested class.

| File | Member | Value, once built |
| --- | --- | --- |
| `assets/boss.png` | `Assets.Boss_png` | `<DLL folder>boss.png` |
| `assets/sfx/shot.wav` | `Assets.Sfx.Shot_wav` | `<DLL folder>sfx/shot.wav` |
| `assets/default_system/img/x.png` | `Assets.Default_system.Img.X_png` | `<DLL folder>default_system/img/x.png` |

```csharp
sprite.SetTexture(Assets.Boss_png);       // instead of ScriptDirectory + "boss.png"
Sound.PlaySe(Assets.Sfx.Shot_wav);
```

It works anywhere: in a player script (which has no `ScriptDirectory`), in a static field, in a helper class. A file that is renamed or
removed fails the build where it is used.

**Names.** The file's name with its extension, made into an identifier: a character an identifier cannot hold becomes `_`, the first
letter is upper-cased, and a name starting with a digit gets a leading `_` (`boss (2).png` is `Boss_2_png`, `3way.png` is `_3way_png`).
Letters of any script are kept (`星符.jpg` is `星符_jpg`). Two files that come out the same are numbered (`A_b_png`, `A_b_png_2`, with
the information message DMK1004), and a member is never called like the class it is in (CS0542): a folder `img` in a folder `img` is
`Assets.Img.Img_`.

The class is `internal` and `partial`, in the project's `RootNamespace`. `<DanmakufuAssetsClass>Files</DanmakufuAssetsClass>` in the
project renames it; `<DanmakufuGenerateAssets>false</DanmakufuGenerateAssets>` turns it off.

### Sprite animations

An `.anim` file ([Sprite animations](../engine.md#sprite-animations)) also gets a class of its own, named after the file with `Anim`
appended, with its path, its clips and the values its rules read:

```
# assets/Boss.anim
texture Boss.png
frame idle  0 0 64 64
frame cast  64 0 128 64
clip  idle  idle
clip  cast  cast
when spell and not moving -> cast
when speed == 0 -> idle
```

```csharp
Boss.Animate(BossAnim.Path);
Boss.Anim.Set(BossAnim.Values.Spell, true);
if (Boss.Anim.IsPlaying(BossAnim.Clips.Cast)) ...
```

`Values` holds the names the script sets: `speed`, `angle`, `vx`, `vy` and the `key.` names come from the stage and are left out (a
file with no others has no `Values` class). The file is checked by the engine's own rules while building: one the engine would refuse
is warning DMK1001 with its line and reason (the class then has only its path), and a texture missing from the assets is DMK1002.

### Shot and item sheets

The engine skips keys it does not know in a sheet, so a `ShotData` or `ItemData` block may carry a `name` (a word or a string). A sheet
with named graphics gets a class, named after the file, of their ids:

```
// assets/MyShots.txt
ShotData { id = 1  name = Needle   rect = (0, 0, 16, 16) }
ShotData { id = 2  name = "big ball" rect = (16, 0, 48, 32) }
ShotData { id = 3  rect = (48, 0, 64, 16) }       // no name: no constant
```

```csharp
Shot.LoadEnemyShotData(MyShots.Path);
Shot.Fire(x, y, MyShots.Needle, Motion.Linear(3, angle));
Shot.Fire(x, y, MyShots.Big_ball, Motion.Linear(2, angle));
```

A sheet without names gets no class (its path is still in `Assets`). Hovering over a
constant shows what the graphic is like: `Needle, id 1: 16 x 16, ALPHA, default hit circle of radius 2.33`.

Every sheet among the assets is checked, with or without names:

- a key the engine does not know, which it skips without a word: `colision = (3)` leaves the bullet with its default hit area (DMK1006,
  once per key and sheet);
- two graphics with the same `id` (DMK1007: the engine keeps the later one) or the same `name` (DMK1003);
- a graphic with a `name` and no `id`, which the engine skips (DMK1008);
- a `rect`, `out` or `animation_data` that goes outside the picture (DMK1009). The picture has to be a `.png` or `.bmp` among the assets,
  given relative to the sheet (`./` or `../`).

A sheet that keeps keys for another tool can do without the first warning: `<NoWarn>$(NoWarn);DMK1006</NoWarn>` in the project.

`ClassName` on an asset renames its class. Declare the file in the project with it, and the SDK leaves it out of the folder's own
list: `<DanmakufuAsset Include="assets/Boss.anim" ClassName="BossPoses" />` (with `AssetPath="bosses/Boss.anim"` for a file in a
subfolder of `assets/`).

### Assets outside the assets folder

The SDK declares the `assets/` folder as `DanmakufuAsset` items; any file can be declared the same way, with the path it is served at
next to the DLL (its `AssetPath`, else its `Link`, else its file name):

```xml
<ItemGroup>
  <DanmakufuAsset Include="../shared/boss.png" AssetPath="img/boss.png" />   <!-- Assets.Img.Boss_png -->
</ItemGroup>
```

A declared file does not have to exist when building: only `.anim` files and sheets (`.txt`) are read, every other file only gives
its path. (Declaring an asset does not copy it; copying is up to the project, as the `assets/` folder's `None` items do.)

## Frame tasks

A script runs one frame at a time on the engine's thread ([Scripts and tasks](scripts-and-tasks.md)). These compile, and fail when
they run:

| Id | Severity | What | Fix |
| --- | --- | --- | --- |
| DMK2001 | warning | `while (true)`, `for (;;)` or `do ... while (true)` with no `await`, no `yield return` and no way out (`break` of this loop, `return`, `throw`, `yield break`, `goto`): it never ends within the frame, and the engine freezes | wait inside: `await Wait.Frame` / `yield return Wait.Frame` |
| DMK2002 | **error** | awaiting a .NET `Task` (or anything that is not a frame wait, routine, signal or DanmakuTask) inside an `async DanmakuTask`: it throws there | `Wait.Frames(n)`; the code fix turns `await Task.Delay(1000)` into `await Wait.Frames(60)` |
| DMK2003 | **error** | a frame wait, routine, signal or DanmakuTask awaited in an `async` method that returns `Task`, `ValueTask` or `void` (an `async` lambda given to `Connect`, for one): it throws there | return `DanmakuTask`; the code fix changes the method's return type |
| DMK2004 | warning | an `async` method that is not a DanmakuTask at all: after its first `await` it carries on on the thread pool, where the script API must not be used | as DMK2003; suppress it for .NET work that never touches the engine |
| DMK2005 | warning | a DanmakuTask or an iterator routine called and thrown away (`Volley();` or `_ = Volley();`): it is cold, so none of its code runs | the code fixes: `AddTask(Volley());` (where the script's `AddTask` is in reach), `await Volley();` in a DanmakuTask, `yield return Volley();` in an iterator |

For DMK2005 the compiler's own CS4014 ("not awaited, so it carries on") is hidden on a DanmakuTask: a DanmakuTask that is not awaited
does not carry on, it does not start. A `Yield` is not a routine: `_ = Boss.MoveTo(...)` starts the move and is fine.

## Replays

A replay holds the keys pressed and the seed of the stage's random generator; everything else has to come out the same by itself
([Determinism and replays](../engine.md#determinism-and-replays)). These do not:

| Id | What | Instead |
| --- | --- | --- |
| DMK2006 | `new Random()`, `Random.Shared`, `Guid.NewGuid()`, `RandomNumberGenerator` | `Stage.Rand(min, max)`, `Stage.RandInt(min, max)` |
| DMK2007 | `DateTime.Now`, `UtcNow`, `Today`, `DateTimeOffset.Now`, `Environment.TickCount`, `Stopwatch`, `TimeProvider.System` | count frames |
| DMK2008 | `Task.Run`, `Task.Factory.StartNew`, `Parallel`, `ThreadPool`, `new Thread`, timers | do it in a task, a frame at a time |

They are warnings: suppress one where it cannot change what happens in a stage, such as the date written into a replay file:

```csharp
#pragma warning disable DMK2007 // the date shown in the replay list
var file = new ReplayFile { PlayerName = PlayerName, Date = DateTime.Now };
#pragma warning restore DMK2007
```

`Stage.Rand` and `Stage.RandInt` include both ends. Where a `Random` is the right thing (a menu, a tool, an effect a replay need not
match), `RandomExtensions` gives it what it lacks: `NextInc(1, 6)`, C# ranges (`Next(0..items.Length)` leaves the end out as
ranges do, `NextInc(1..6)` keeps it), and real numbers between two values, `NextSingle(0.5f, 1.5f)` and `NextDouble(min, max)` up
to the maximum, `NextSingleInc` and `NextDoubleInc` with it.

## Every diagnostic

| Id | Severity | From | Meaning |
| --- | --- | --- | --- |
| DMK0001 | warning | the SDK | no engine is known (`dotnet run` and deploying need one) |
| DMK0002, DMK0003 | error | the SDK | `dotnet run` / `DanmakufuDeploy` without an engine |
| DMK1001 | warning | assets | an `.anim` file the engine refuses, with its line |
| DMK1002 | warning | assets | an `.anim` file's texture is not among the assets |
| DMK1003 | warning | assets | two graphics of a sheet have the same name |
| DMK1004 | info | assets | a generated name was numbered to keep it unique |
| DMK1005 | warning | assets | an `.anim` file is declared but cannot be read |
| DMK1006 | warning | assets | a sheet has a key the engine does not know, and skips |
| DMK1007 | warning | assets | two graphics of a sheet have the same id |
| DMK1008 | warning | assets | a named graphic of a sheet has no id |
| DMK1009 | warning | assets | a graphic of a sheet goes outside its picture |
| DMK1101 | error | common data | a `[CommonDataArea]` class (or a class it is in) is not `partial`, or is generic |
| DMK1102 | error | common data | a partial property of it is not `static` |
| DMK1103 | error | common data | a property's type is not one common data holds |
| DMK1104 | warning | common data | two properties read and write the same key |
| DMK1105 | warning | common data | a `[DefaultValue]` that is not a constant of the property's type (left out) |
| DMK2001 – DMK2005 | | frame tasks | [above](#frame-tasks) |
| DMK2006 – DMK2008 | warning | replays | [above](#replays) |

Change a severity in the project's `.editorconfig` like any other analyzer's: `dotnet_diagnostic.DMK2007.severity = none`.
