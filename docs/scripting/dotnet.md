# Scripting in C# (.NET 11)

C# is the engine's main scripting language; Luau scripts run beside C# ones. C# scripts are precompiled `.dll` files: the
script-select screen lists both kinds side by side, and a stage may use a player of its own kind only (a C# stage lists the C#
players). The C# backend is built with the CMake option `DNH_ENABLE_DOTNET` (off by default, so an engine built without it runs Luau
scripts only), and needs the **.NET 11 SDK** to build and the **.NET 11 runtime** to run. CI builds it on Windows (MinGW and MSVC),
Linux and macOS and runs the host's unit tests there; C# stages have been played, and the C# replay test run, on Windows (MinGW)
only so far.

```
cmake -S . -B build -DDNH_ENABLE_DOTNET=ON
cmake --build build --target DnhExecutor
```

The build leaves, next to the executable:

| Folder | What is there |
| --- | --- |
| `managed/` | `Coral.Managed.dll` and `Danmakufu.Host.dll`: the runtime host and the script API every script references |
| `packages/` | `Danmakufu.Sdk` and `Danmakufu.Host` as NuGet packages, which script projects build with (see below) |
| `template/csharp/` | the `dotnet new` template for script projects |
| `script/ExRumia/`, `script/player/default_player/` | the C# ExRumia stage and the default player (Rumia) |
| `script/hello_cs/` | `HelloSprite`, the smallest script |

## Your own script: the project template

The build copies a `dotnet new` template to `template/csharp/` next to the executable. Install it once, then make a project anywhere:

```
dotnet new install <engine>/template/csharp
dotnet new danmakufu-script -n MyAttack --kind single --engine <engine>   # --kind: single, plural, stage, package, player
cd MyAttack
dotnet run                                                               # builds, then starts the engine on the script
```

**The project needs no engine to build.** It uses the `Danmakufu.Sdk` project SDK (`<Project Sdk="Danmakufu.Sdk/1.0.0">`), which
references the `Danmakufu.Host` package: the API as a reference assembly only, the public types and members without their code, with
its XML documentation. Nothing of it is copied next to the script; the engine runs every script against the `Danmakufu.Host` it loaded
itself. The engine's build puts both packages in `<engine>/packages/`; a project made with `--engine` lists that folder in its
`nuget.config`, one made without restores them from your usual package sources (nuget.org once they are published there).

**`--engine` is optional.** Given, it is written into the project as `DanmakufuEngineDir` (absolute, or relative to the project;
backslashes are fine, the template turns them into `/`) and the engine's `packages/` folder into `nuget.config`. Left out, `dotnet new`
prints a warning, and the project finds an engine when it needs one, in this order:

1. `DanmakufuEngineDir` in the `.csproj`, or `-p:DanmakufuEngineDir=...`;
2. the `DANMAKUFU_ENGINE` environment variable (the engine's folder);
3. the engine started last: an engine with the C# backend writes the path of its executable to `ph3cs/engine.txt` under `%APPDATA%`
   (Windows), `~/Library/Application Support` (macOS) or `$XDG_DATA_HOME`, else `~/.local/share` (others), each time it starts. A game
   started from its `th_dnh.def` package and the replay test write nothing.

When none of them gives an engine, `dotnet build` still builds and warns (`DMK0001`, silenced by `-p:DanmakufuWarnNoEngine=false`), and
`dotnet run` stops with an error saying what to set (`DMK0002`).

| Command | What it does |
| --- | --- |
| `dotnet build` | writes `MyAttack.dll`, its `.pdb` and the assets into `bin/Debug/` |
| `dotnet run` | builds, then starts the engine with `--script-dir <project>/bin/Debug` |
| `dotnet build -t:DanmakufuDeploy` | builds, then copies the output into `<engine>/script/MyAttack/` (`-p:DanmakufuDeployDir=...` elsewhere); a package that a game folder's `th_dnh.def` names has to be there |

**`--script-dir <folder>`** (any number of times) makes the engine list the scripts of a folder outside `script/`: it opens the script
list on that folder, with the Play menu already open when it holds a single script; going up shows it as a folder of the top level, and
its scripts are mixed into every other list (a player script shows in the player select of every C# stage). The script's
`ScriptDirectory` is then its absolute folder.

**API versions.** The packages carry the version of the scripting API (`managed/Danmakufu.Version.props`), not the engine's: the minor
version grows when the API gains something, the major version when it loses or changes something. The engine refuses a script, or a
player, built against an API it does not have (a newer minor version, or another major one) with a message on screen, instead of letting
it fail half-way through a stage. A script built against an older minor version runs.

`--kind` picks what you start from; each gives one small, working source file:

| `--kind` | You get | Run it |
| --- | --- | --- |
| `single` (default) | a boss attack (`BossStep`): a ring of shots aimed at the player | from the script list, as a stage |
| `plural` | one boss scene that plays a normal attack and then a spell card (timer, spell bonus) | from the script list, as a stage |
| `stage` | a stage whose timeline fires falling lines of shots and ends itself | from the script list |
| `package` | a title screen (Start / Quit), one stage, and an end screen (Retry / Title / Quit); no replays or pause (see ExRumia's package for those) | from the script list, or as the `[package]` of a game folder's `th_dnh.def` |
| `player` | a character: three shots forward and a bomb that clears the screen; borrows the default player's picture and shot sheet | it appears in the player-select screen of every C# stage |

A player script reports its bombs and misses with `StageFramework.CountBomb()` and `CountShootdown()` (the template does): a spell
card is only "captured", and its bonus paid, when the player neither bombed nor was shot down during it.

The project comes with a `MyAttack.slnx` solution file, for Rider and the VS Code C# Dev Kit; `dotnet build` works on either. The
documentation in the `Danmakufu.Host` package shows in both editors as tooltips and in completion.

**Assets.** The template has an `assets/` folder; everything under it (subfolders too) is copied by `dotnet build` next to the DLL,
without the `assets/` part: `assets/boss.png` becomes `bin/Debug/boss.png` and `assets/sfx/shot.wav` becomes `bin/Debug/sfx/shot.wav`
(and `<engine>/script/MyAttack/boss.png` once deployed). In a script, stage or boss step load a file with the script's own folder,
`sprite.SetTexture(ScriptDirectory + "boss.png")`. `ScriptDirectory` belongs to a script instance and is empty in a constructor; where
there is none (a static field initializer, a static helper, a player script) ask for the DLL's folder by its assembly:
`static readonly string Dir = Scheduler.DirectoryOf(typeof(MyAttack).Assembly);` (ending with `/`: relative to the engine folder for a
DLL inside it, absolute for one outside it, such as a project's `bin/Debug/`; known before any of your code runs).
`[Script(Image = "./preview.png")]` takes `./` for the DLL's folder. The same goes for sounds, models and data files. The copy rule is in
`Danmakufu.Sdk` (an `Include` of `assets/**` whose `Link` is the file's path without the `assets/` part; `DanmakufuAssetsFolder` names
another folder); the folder's own README is not copied.

**Loading ahead (the old `LoadTextureInLoadThread`).** A sprite loads its picture when it is made, which can stall that frame. `Texture`
loads files earlier. `Texture.PreloadAsync(path)` decodes on a worker thread and uploads a little each frame, so the game keeps drawing;
`Texture.Pending` is how many such loads are not ready yet (a failed one counts as done), and `Texture.Preload(path)` loads right now on the calling thread. Both return
`false` for a file that does not exist (`true` for one already loaded or on its way). `Texture.Unload(path)` lets go of a kept file (they
are not released when the script ends):

```csharp
Texture.PreloadAsync(ScriptDirectory + "boss.png");
Texture.PreloadAsync(ScriptDirectory + "bullets.png");
yield return Wait.Until(() => Texture.Pending == 0);   // show "Loading..." meanwhile if you like
```

Sounds have `Sound.Preload(path)` / `Sound.Unload(path)` (synchronous).

**Common data (`SetAreaCommonData` and friends).** `CommonData` keeps named values every script of the process sees, in areas; a value is a
number, bool, string or an `object[]` of those. A named area is reached through the **indexer** `CommonData.Areas["Score"]` (C# has no
static indexer, so it hangs off `Areas`); the area-less `SetCommonData` family are separate `...Default` functions on `CommonData`
itself, for the area called `"default"`, with no indexer:

| Old function | C# |
| --- | --- |
| `SetAreaCommonData(area, key, v)` / `SetCommonData(key, v)` | `CommonData.Areas[area].Set(key, v)` / `CommonData.SetDefault(key, v)` |
| `GetAreaCommonData(area, key, def)` / `GetCommonData(key, def)` | `Areas[area].Get(key, def)` / `CommonData.GetDefault(key, def)` |
| `IsExistAreaCommonData(area, key)` / `IsExistCommonData(key)` | `Areas[area].Contains(key)` / `CommonData.ContainsDefault(key)` |
| `DeleteAreaCommonData(area, key)` / `DeleteCommonData(key)` | `Areas[area].Remove(key)` / `CommonData.RemoveDefault(key)` |
| `GetCommonDataValueKeyList(area)` / `GetCommonDataKeyList()` | `Areas[area].Keys` / `CommonData.DefaultKeys()` |
| `ClearAreaCommonData(area)` / `ClearCommonData()` | `Areas[area].Clear()` / `CommonData.ClearDefault()` |
| `IsCommonDataAreaExists(area)` / `GetCommonDataAreaKeyList()` | `Areas[area].Exists` (or `Areas.Contains(area)`) / `CommonData.Areas.Names` |
| `SaveCommonDataAreaA1(area)` / `A2(area, path)` | `Areas[area].Save()` / `Areas[area].Save(path)` |
| `LoadCommonDataAreaA1(area)` / `A2(area, path)` | `Areas[area].Load()` / `Areas[area].Load(path)` |

`Areas[name]` is only the area's name (a small struct), so it is fine to keep it in a variable (`var score = CommonData.Areas["Score"];`)
and the area need not exist yet; the first `Set` or a successful `Load` makes it. `Get` returns the fallback for a missing key or one of
another type (and converts a stored number to `int`, `long` or `float`). `Load` returns `false`, leaving the area as it was, for a
missing or invalid file; `Save` throws an `IOException` if it cannot write. Without a path the file is `CommonData.DefaultPath(area)`,
`data/<SaveName>_common_<area>.dat` in the engine folder: set `CommonData.SaveName` once to your game's name (the default is `game`). The
file format is this engine's own: neither the classic engine's files nor the Luau backend's (also `data/<name>_common_<area>.dat`, but
another format) can be read.

```csharp
var score = CommonData.Areas["Score"];
score.Load();                                                      // A1: data/<SaveName>_common_Score.dat; false if there is none yet
long best = score.Get("High_Score", 0L);
score.Set("High_Score", Math.Max(best, points));
score.Save();

CommonData.SetDefault("Continues", 2);                             // the default area, no indexer
```

**Fonts (`ObjText_SetFontType`).** `text.FontFamily = "Arial";` picks the font of a `Text` by family name among the fonts installed on the
machine (the family's regular face; `FontBold` and `FontItalic` style it). A name nothing has leaves the font as it was, so the getter still
shows the previous name; `text.TrySetFontFamily("Yu Mincho")` returns `false` in that case, which lets a script try a few names in turn.
Until you set one, the font is the engine's own choice (MS Gothic where installed). There is no fallback per character: a Latin font such
as Arial draws Japanese text as empty boxes, so keep a CJK family for text that has kanji or kana. Fonts are the player's, not the game's: a
font file shipped with the script is not loadable yet.

**Cleaning up objects.** Everything a script creates stays until it is deleted or the stage ends (then the engine removes it all), and
dropping the C# variable deletes nothing. `obj.Delete()` removes one. The objects a script owns (`Sprite2D`, `Sprite3D`, `SpriteList2D`,
`Text`, `Primitive2D`/`3D`, `Mesh`, `Trajectory3D`, `ParticleList2D`/`3D`) are also `IDisposable` (`Dispose` is `Delete`), so a task can tie
an object to its own life: it is deleted when the task ends, **or when the task is stopped** (`CloseScript()`, the stage closing, the script
unloading), which an explicit `Delete()` at the end of the loop would miss. That goes for every task: a boss step's, those of a script run
with `StartScript`, and those of a stage that a package started. The same is true of any `finally` block; one that throws is logged, and
the others still run.

```csharp
IEnumerable<Yield> Orbit()
{
    using Sprite2D sprite = NewSprite();
    for (int i = 0; i < 150; i++) { /* ... */ yield return Wait.Frame; }
}   // the sprite is gone here, however the task ended
```

Shots, enemies, items, the player and the like are the engine's: they delete themselves (a shot that leaves the screen) and are not
`IDisposable`; use `Delete()` and `IsDeleted` for those. There is no finalizer: letting go of the variable never deletes an object.

**Degrees.** Angles in the engine are degrees, and `Math`/`MathF` take radians. `MathDeg` is the old language's `sin`/`cos`/`atan2` on
`float`, the type the engine's own API uses, so there is nothing to cast: `Sin`, `Cos`, `Tan`, `Asin`, `Acos`, `Atan`, `Atan2(y, x)`,
`SinCos` (both at once: `var (s, c) = MathDeg.SinCos(a);`), `ToRadians` and `ToDegrees`. Quarter turns are exact (`MathDeg.Cos(90)` is
`0`, not `-4e-8`). `Deg` is the same on `double`.

```csharp
sprite.Position = new Vector3(cx + MathDeg.Cos(angle) * radius, cy + MathDeg.Sin(angle) * radius, 0);
float toPlayer = MathDeg.Atan2(player.Y - Boss.Y, player.X - Boss.X);
```

**Hot reload.** The engine loads script DLLs from memory, so a build never meets a locked file, and it watches the DLLs of what is
running: build again while a stage plays and the stage restarts with the new code (F5 or Backspace in the stage restarts it by hand).

**Debugging.** The `.pdb` is loaded along with the DLL, so a debugger can bind breakpoints in your script and stack traces carry line
numbers (`at MyAttack.MyAttack.MainLoop()+MoveNext() in Single.cs:line 21`). Use the Debug build, the default.

| Editor | Build and run | Debug |
| --- | --- | --- |
| **VS Code** (C# Dev Kit or the C# extension) | `Ctrl+Shift+B` builds; the task **run engine** runs `dotnet run` (`.vscode/tasks.json`) | start the engine, then the launch configuration **Attach to engine** (`.vscode/launch.json`) |
| **Rider** | the launch profile **Danmakufu engine** (`Properties/launchSettings.json`) runs the project, as `dotnet run` does | **Run > Attach to Process**, pick `th_dnh_ph3sx.exe` (CoreCLR) |
| **Command line** | `dotnet run` | `dotnet-dump`/`dotnet-trace` attach as to any .NET process |

The template also carries an `.editorconfig` that makes a forgotten case in a `switch` over a union an error (`CS8509`) in your
editor as well as in the build (the SDK makes it an error in the build). Unions are C# 15, so use a recent editor version: an old one may underline `Yield` although the build
is fine. The editor settings were checked to generate and build; the attach flows themselves depend on your editor version, so if one
does not attach, use **Attach to Process** manually and choose the CoreCLR debugger.

Working on the engine's own C# side (the host, its tests, the samples, ExRumia and the default player)? Open `managed/Danmakufu.slnx`
in Rider or VS Code; `dotnet test managed/Danmakufu.Host.Tests` runs the managed unit tests. The scripts in the repository reference
`Danmakufu.Host` as a project, not through the SDK. `managed/Danmakufu.Sdk` is the SDK's source (`Sdk/Sdk.props`, `Sdk/Sdk.targets`).
A change to the public API needs a new `DanmakufuApiVersion` in `managed/Danmakufu.Version.props` and in the template's `.csproj` (a test
checks they agree): NuGet keeps a package version it has seen once in its cache, so a project would go on building against the old API
under the same number.

## How it runs

[Coral](../../external/Coral) (a C++ wrapper over hostfxr, vendored with a few patches, see its `FORK_PATCHES.md`) starts the
runtime inside the executable. `Danmakufu.Host.dll` is loaded once. Every script DLL goes into a collectible load context of its
own, read from memory so that nothing stays locked: rebuilding a DLL while the game runs, then restarting the stage, loads the new
code. The engine's functions reach managed code as function pointers (`Native.g.cs`, generated by `tools/gen_bindings.py` from the
same headers as the Luau bindings), so the executable exports nothing.

## A script

```csharp
using Danmakufu.Host;

[Script(ScriptType.Single, Title = "Hello", Text = "Waits, then loops", Stage = false)]
public sealed class Hello : DanmakufuScript
{
    public override IEnumerable<Yield> MainLoop()
    {
        yield return Wait.Frames(60);          // 60 frames from now
        AddTask(Blink());                      // a task of its own, running from the next frame
        while (true) yield return Wait.Frame;  // the old language's `yield;`
    }

    private bool _go;

    private IEnumerable<Yield> Blink()
    {
        yield return Wait.Until(() => _go);    // when a condition holds
        yield return Wait.Frames(10);
    }
}
```

A script project references `Danmakufu.Host` without copying it (`<Private>false</Private>`, `<ExcludeAssets>runtime</ExcludeAssets>`):
see `managed/Samples/HelloSprite/HelloSprite.csproj`, or start from the project template above.

`[Script(...)]` is read from the assembly's metadata without loading it, which is how the script list is built. `Stage` defaults to
`true`: the engine then runs the script as a stage, with the default player, the HUD and a key recording around it (which is what
the end screen saves a replay from). `Stage = false` is for packages and scripts that only draw.

## Tasks and `Yield`

A task is an iterator method returning `IEnumerable<Yield>`. What it yields says how it wants to be resumed, and `Yield` is a C# 15
**union** of the possible answers, so the scheduler's `switch` over it is checked by the compiler:

| `yield return` | resumes |
| --- | --- |
| `Wait.Frame` | next frame |
| `Wait.Frames(n)` | `n` frames from now (`n <= 0` does not wait) |
| `Wait.Until(() => ...)` | the first frame the condition holds (it is checked right away, then once per frame) |
| another routine, e.g. `Shoot()` | when that routine has ended, as part of the same task |
| `Wait.All(a, b, ...)` | when every one of them has ended |
| `Wait.Any(a, b, ...)` | when the first of them has ended; the others are stopped |

Tasks run in creation order every frame; a task started during a frame first runs on the next one; a script is over when its main
loop and every task it started have ended. Adding a case to `Yield` makes every `switch` that forgets it fail to build
(`CS8509` is an error in `Danmakufu.Host.csproj`).

### Waiting for several things

The branches of `Wait.All` and `Wait.Any` are anything a task can yield, routines and waits alike:

```csharp
yield return Wait.All(MoveIn(), FadeIn());               // both, side by side

var winner = new Result<int>();                          // optional: which branch ended
yield return Wait.Any(winner,
    Attack(),                                            // 0: the pattern runs out,
    Wait.Until(() => Boss.Life <= 0),                    // 1: the boss goes down,
    Wait.Frames(600));                                   // 2: or ten seconds pass
```

- The branches start at once and are part of the task that yields them: stopping that task stops them, and an exception in one ends the
  task and stops the others. Each frame they run in the order listed.
- When a branch of `Wait.Any` ends, the others are stopped **right then**, running their `using` and `finally` blocks, and the task
  carries on in the same frame. If two would end in the same frame the one listed first wins, and the branches after the winner do not
  run that frame: a condition that already holds, listed first, means the later ones never start.
- `Wait.All()` of nothing does not wait; `Wait.Any()` of nothing is an error.
- Only what a branch owns is stopped. A task a branch started with `AddTask` carries on.

### Stopping one task

`AddTask` returns a `TaskHandle` (ignore it if you do not need it). `CloseScript()` still ends the whole script.

```csharp
TaskHandle aim = AddTask(AimAtPlayer());
yield return Wait.Frames(120);
aim.Stop();                                  // its using/finally blocks run now
yield return Wait.Until(() => aim.IsDone);   // (already true here) ended, stopped or failed
```

Stopping another task ends it at once. A task that stops **itself** goes on to its next `yield` and ends there.

### Tasks that belong to an object

`AddTask(routine, owner: obj)` makes a task that **belongs to** a stage object: it ends at the wait it is in once the object is
deleted, and so does every task it adds. Inside a task, `yield return obj.OwnTask();` hands the running task to `obj` from there on
(it ends right there if `obj` is already gone). No more `while (!Boss.IsDeleted)` loops or `if (shot.IsDeleted) break;`:

```csharp
AddTask(Attack(), owner: Boss);              // Attack and the shot tasks it adds end with the boss

private IEnumerable<Yield> Ball(Shot ball)
{
    yield return Wait.Frames(60);
    yield return ball.OwnTask();             // from here on, only while the ball exists
    while (true) { /* ... */ yield return Wait.Frame; }
}
```

`Boss.MoveTo(x, y, frames)` returns a wait of those frames (`yield return Boss.MoveTo(cx, 60, 60);`), and `obj.Deleted` and
`enemy.Defeated` (life down to 0, or deleted) are waits too, for `Wait.Any`. Any other path is a `Motion` given with `obj.Move(motion)`:
it replaces how the object moved (and any changes still to come), starts at once and returns a wait until its last change
(`yield return enemy.Move(Motion.Linear(2, 90).After(60, Motion.Linear(0)));`). An enemy moves by it exactly as a bullet fired with it.

### Getting an answer from a routine

An iterator cannot return a value, so give the routine a `Result<T>` to leave it in:

```csharp
var choice = new Result<int>();
yield return Menu(choice);
if (choice.Value == 2) CloseScript();

private IEnumerable<Yield> Menu(Result<int> choice)
{
    /* ... wait for the player ... */
    choice.Set(picked);
}
```

Reading `Value` throws if nothing was set, for instance because the routine lost a `Wait.Any`; check `HasValue`, or use
`ValueOr(fallback)`. Make a new `Result` for each call.

### Async routines: `await` and return values

A routine can also be an `async` method returning `DanmakuTask` (or `DanmakuTask<T>` for a result). `await` takes the place of
`yield return`, and every wait above can be awaited:

```csharp
protected override async DanmakuTask Work()
{
    await Boss.MoveTo(cx, 60, 60);
    while (true)
    {
        await Wait.Frames(90);
        AddTask(BigBall(0, 135));              // a task of its own
        int hits = await Volley(12);           // part of this task, with its result
    }
}

private async DanmakuTask<int> Volley(int n) { /* ... */ return hits; }
```

- It runs on the script's tasks, a frame at a time, on the engine's thread: no thread pool, no `SynchronizationContext`. It is **cold**:
  calling the method runs nothing; its code starts when a task runs it (`AddTask`, `await`, or `yield return` from an iterator).
  Frame for frame it does what the same iterator would (the C# ExRumia steps are written this way, with the same replay report).
- What can be awaited: any `Yield` (`Wait.Frame`, `Wait.Frames`, `Wait.Until`, `Wait.All`, `Wait.Any`, `obj.MoveTo(...)`,
  `obj.OwnTask()`, `enemy.Defeated` ...), an iterator routine, another `DanmakuTask`, and a signal, for its value
  (`var (shot, x, y) = await Events.Graze;`). Awaiting a `System.Threading.Tasks.Task` throws.
- An awaited `DanmakuTask` that has not started runs as part of the awaiting task; one already running on its own is waited for.
- A stopped task (its owner deleted, `TaskHandle.Stop()`, the script closed) is stopped at the `await` it waits in: that await throws a
  `TaskStoppedException`, so `finally` and `using` blocks run. Do not catch it. An exception reaches the task that awaits; nothing
  awaiting, it ends the task and is logged, as with an iterator.
- A `DanmakuTask` runs once. A method overriding `IEnumerable<Yield> MainLoop()` (or a boss step's routine) may return `DanmakuTask`.
- A wait used without awaiting it, such as a move that should only start, gets a `CS4014` warning: write `_ = Boss.MoveTo(...);`.

### Scenes: one tree with typed results

A `Scene<T>` is a script whose main loop is `async DanmakuTask<T> Play()`: a part of the game that runs on tasks of its own and ends with
a result. `StartScene` runs one alongside the script (as `StartScript` does) and returns a `SceneRun<T>` to await, ask (`IsDone`,
`Result`) or `Close()`; `PlayScene` plays one to its end:

```csharp
public sealed class ExRumiaPlural : Scene<IReadOnlyList<StepResult>>
{
    protected override DanmakuTask<IReadOnlyList<StepResult>> Play() => BossScene.Fight(new ExRumia01(), new ExRumiaSpell01());
}

var fight = StartScene(new ExRumiaPlural());           // in the stage
await Wait.Until(() => fight.IsDone || Player.Current!.State == PlayerState.End);
IReadOnlyList<StepResult> results = await PlayScene(new ExRumiaPlural());   // or wait for the result
StageResult result = await StartStage(new MyStage(), replay);               // a stage run is awaited for its result too
```

The scene is over once `Play` has returned and every task it added has ended; closing it, or stopping the task that started it, stops
them all at once. Like `StartScript`, it first runs next frame. `BossScene.Fight(steps)` plays a boss fight and returns one
`StepResult(Step, Spell, Captured, Bonus)` per step. The ExRumia package awaits its screens for their choices instead of leaving them
in fields.

## The stage and the machine

The old functions are members of these; each one's tooltip names the function it replaces.

| What | Where |
| --- | --- |
| Moving: acceleration, turning, axis velocities, going to a point, queued patterns | any stage object (`Shot`, `Enemy`, `Item`, `Player`) |
| Looks: alpha, colour, blend, scale, angle, hiding | any stage object (`Set...`) |
| What touches what: `IsIntersected`, `IntersectedShots(owner)`, `Intersects(other)` | any stage object |
| Finding objects | `Shot.All` / `InCircle`, `Enemy.All`, `Item.All` / `InCircle`, `Stage.NearestEnemyPositions` |
| Shots: damage, penetration, graze, deletion, hit circles, the spawn animation | `Shot` |
| Lasers, and the nodes of curve lasers | `Shot` (`ConfigureLaser`, `GetNode`, `AddNode` ...) |
| Collecting items; delete areas | `Item`, `Enemy`, `Stage.SetShotAutoDeleteClip` |
| Speed, the area the player stays in, forbidding shots and bombs, respawning | `Player` |
| Slow motion, score hits, shots' render priority | `Stage` (`StartSlow`, `StopSlow` ...) |
| The 3D camera, the 2D camera, fog | `Camera`, `Camera2D`, `Fog` |
| Keyboard, mouse, virtual keys | `Input` |
| Window, monitor, frame rate, clock | `GameSystem` |
| Your own shaders; scene transitions | `Shader`, `Transition` |

```csharp
foreach (Shot shot in Shot.InCircle(ShotOwner.Enemy, player.X, player.Y, 60))
{
    shot.SetColor(new Rgb(120, 120, 255));
    shot.SetAcceleration(-0.1);
    shot.SetMaxSpeed(0.5);
}
```

**Property or `Set...` method?** On stage objects, a property is something the engine can tell you back (`shot.Damage`, `player.WalkSpeed`).
What it can only be told is a method (`shot.SetSpin(4)`). That way a wrapper from a query or an event never shows you a value it only
guessed. The objects you create to draw with (`Sprite2D`, `Text` ...) keep ordinary properties.

Some behaviour of the engine that is easy to trip over:

- `Shot.SetDeleteFrame` **fades** the shot out when its time comes; `SetDeleteFrameEffect` changes that.
- Setting `SpeedX` or `SpeedY` on an object that moves by heading and speed turns its heading and speed to match; it does not start
  moving by axis velocities.
- An enemy's hit shapes are best **attached** once: `Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24))`
  (`hurtbox` meets the player's shots and bombs, `body` the player, `both` either; `Collider.Rect` and `Collider.Capsule` too, with
  offsets from the enemy). They follow the enemy and replace every shape attached before. The player's is
  `Player.Collider(Collider.Circle(1), graze: 20)`. There are no per-frame shapes: attach again to change or turn one.
- The **built-in items** (power, point ...) are always drawn the same way: only `SetVisible` changes how they look. Custom items take
  colour, alpha, scale and angle.
- `Input`'s keyboard and mouse, and everything in `GameSystem`, are **not part of a replay**. Decide nothing in a stage by them.

## Firing bullets

A pattern is described once and fired in **one native call**, however many bullets it makes: a style (a graphic id converts to a
`BulletStyle`; `new BulletStyle(graphic, Delay: 30)` adds the spawn effect), a `Motion` and a `Shape`.

```csharp
private static readonly Shape Ring = Shape.Ring(24);
private static readonly Motion SlowThenAim =
    Motion.Accel(speed: 5, accel: -0.1f, max: 1).After(60, Motion.Change(speed: 3, angle: 0, aim: true));

Shot.Fire(x, y, new BulletStyle(DS.RICE_S_BLUE, Delay: 30), SlowThenAim, Ring);
```

- Shapes: `Shape.Single()` (the default), `Shape.Ring(n)`, `Shape.Spread(n, arc)`, each with `angle`, `radius`, `stack` and
  `stackSpeed`.
- Motions: `Motion.Linear(speed, angle)`, `Motion.Accel(speed, angle, accel, max, spin)`; `aim: true` measures the angle from the
  line to the player. `.After(frames, m)` changes later: a `Linear` there zeroes everything else, an `Accel` sets all five numbers,
  `Motion.Change(...)` only what it gives.
- Any number may be `Rng.Range(a, b)` or `Rng.Angle()`: **each bullet draws its own** from the stage's random generator when it is
  fired (speed, then angle, then the rest, bullet by bullet), so replays stay the same.

A description moves its shots as the old `CreateShotA1` / `A2` and `ObjMove_AddPatternA1..A5` did with the same numbers (the same
encoding as the Luau library's); those calls are gone. `Shot.Fire` returns the shots it made; `Shot.FireOne` returns one, never null: at the shot cap it is a dead shot.

An **emitter** fires a description from an object on its own, natively, for as long as the object exists:

```csharp
Shot ball = Shot.FireOne(x, y, DS.BALL_L_BLUE, Motion.Linear(speed: 2, angle: 90));
Emitter emitter = ball.Emit(DS.BALL_S_BLUE, Motion.Linear(speed: Rng.Range(0.5, 1.5), angle: Rng.Angle()), times: 300);
```

`every` is the frames between fires (default 1), `times` how many (0: until stopped). The first fire is in the same frame, right
after the scripts. `emitter.Stop()`, `emitter.IsActive`, and `yield return emitter.Done` waits for it. Called from a task, the emitter
counts as that task's work: the script is not over while it still fires.

## Drawing order

Objects are drawn on **named draw layers** (`Layers`), not by numbers: `new Sprite2D { DrawLayer = "effects" }`. Each name says
which space it is in (`LayerSpace`), whether the 2D camera moves it, and where it sits among the other names of its space. The spaces
are drawn in this order:

- `Background`, behind the stage frame, in screen pixels: `backdrop`, `panel`, `panel.text`;
- `Frame`, the stage frame, in its own pixels: `background` .. `background.top` (the stage background), `player` and `magiccircle`,
  `enemies` and `items`, `bullets`, `effects`, `effects.top` (all moved by the 2D camera), then `hud`, `hud.top`, which stay put;
- `Screen`, over everything, in screen pixels: `overlay`, `menu`, `menu.highlight`, `transition`.

Objects on the same name are drawn in the order they were made; a new object is drawn with the bullets until it gets a name. A game
adds its own names next to these: `Layers.Define("bomb", above: "bullets")`, or `Layers.Define("cutin", below: "hud", camera: false)`
for one the 2D camera leaves alone. Defining a name again the same way does nothing. `Layers.Describe(name)` gives its space and
camera flag, `Layers.IsBelow(a, b)` the order. The names are the Luau backend's, in the same places.

Render-to-texture and hiding take a `LayerRange`: a name (it converts), `LayerRange.Between("background", "background.top")` (either
end may be null) or `LayerRange.All(LayerSpace.Frame)` - `RenderTexture.Render(target, range)`, `RenderTexture.SetVisible(range,
false)`, `RenderTexture.ShowAll()`. `Stage.SetShotDrawLayers(shots, items)` moves the shots and items made from then on.

### Sprite animations

A sprite's poses are an asset file of frames, clips and rules. `Boss.Animate(ScriptDirectory + "ExRumia.anim")` attaches one to an
enemy, the player or a 2D sprite object; from then on the script only sets values (`Boss.Anim.Set("concentrate", true)`,
`Boss.Anim["phase"] = 2`) and the stage shows the right frame by itself. `Anim.IsPlaying("left")` tells which clip shows. The file is
the one the Luau scripts use:

```
# ExRumia.anim
texture ExRumia.png                     # relative to this file
frame calm    1 1 64 64                 # left top right bottom, in texture pixels
frame stand   64 1 127 64
frame left    128 1 191 64
frame right   192 1 255 64
clip  stand   stand                     # a clip: its frames in order
clip  spin    a b c rate 6              # each frame shown 6 frames (default 1); loops, unless `once`
when speed == 0 and spell and not concentrate -> calm    # rules, tried in order: the first that holds picks the clip
when speed == 0 -> stand
when vx > 0 -> right
when vx < 0 -> left
```

- A condition is `name op number` (`==`, `!=`, `<`, `>`, `<=`, `>=`), `name` (not 0) or `not name` (0), joined by `and`. The object's
  movement gives `speed`, `angle` (degrees), `vx` and `vy`, and the player's keys give `key.left`, `key.right`, `key.up`, `key.down`,
  `key.shot`, `key.bomb` and `key.focus` (1 while pressed or held); every other name is a value the script sets (0 until set).
- When no rule holds the clip stays as it is; before any has held, it is the first clip. A clip that changes starts from its first frame,
  and the sprite is centred on its frame.
- The stage picks the frame once a frame, after everything has moved; it only changes what is drawn, so replays are unaffected. A
  malformed file is refused with its line number (logged).

### Players from parts

A player script is configured from parts rather than written as one state machine (see `Scripts/DefaultPlayer/RumiaPlayer.cs`):

- **Input actions**: `Actions.Shot.IsDown` (pressed or held), `IsPressed`, `IsHeld`, `IsReleased`, `IsFree` and
  `State`; the menu keys are actions too (`Actions.Ok`, `Cancel`, `Pause`, `Up` ...). `Actions.Focus.Key` is the virtual key behind an
  action, and a game may point it elsewhere. Replays record the keys, so actions replay too.
- **Its sprite** is an animation: `Player.Animate(Dir + "Rumia.anim")` with rules such as `when key.left -> left`.
- **The shot controller**: `new BurstFire { Period = 5, Length = 30, OffsetY = -16, Unfocused = [...], Focused = [...] }` fires a burst
  of `Length` frames, a volley every `Period`, on a press of shot (a tap still fires a whole burst; holding starts the next one right
  after). A volley lists `VolleyShot(speed, angle, damage, penetration, graphic)`, fired in order; `OnFocusedBurst` and `OnUnfocused`
  hook what else happens (the default player's homing shot). Add `burst.Run(Player)` as a task in `Run`.
- **The bomb is a scene**: `StartScene(new RumiaBomb(...))` from `Events.PlayerSpell`; a `PlayerScript` starts scenes among its tasks
  (`Tasks`, the stage framework's). What the bomb adds with `AddTask` is its own and ends with it.
- **Hit, shootdown and rebirth** are signals too: `Events.PlayerHit.Connect(...)` in `Create`. The stage drops every connection when
  it starts, so a player connects in `Create`, after that.

## Events

What happens on the stage (the old `@Event`) arrives as **signals** in `Events`; any script, the player or a boss step connects to
the ones it cares about, and a task can wait for one:

```csharp
public override void Initialize()
{
    Events.Graze.Connect(e => _grazed++);
    Events.PlayerHit.Connect(by => AddTask(Flash()), owner: Boss);   // ends by itself once the boss is deleted
}

var by = new Result<StgObject?>();
yield return Events.PlayerHit.Next(by);                               // the next hit, and what hit
```

A listener cannot yield: start a task for anything that takes time. One that throws is logged (as `Events.Graze listener`), and the
others still run. Every connection is dropped when a stage starts, so connect in `Initialize` (a player, in `Create`).

### What happens on the stage

| Signal | Value | Old event | When |
| --- | --- | --- | --- |
| `ShotDeleted` | `(Shot, Effect, ShotDataId, X, Y)` | `EV_DELETE_SHOT_IMMEDIATE`, `_FADE`, `_TO_ITEM` | an enemy shot is removed by the game (not by your own `Delete()`); a laser reports several, one for each item spot along it |
| `PlayerShotDeleted` | `(Shot, ShotDataId, Hit, X, Y)` | `EV_DELETE_SHOT_PLAYER` | a shot of the player ends; `Hit` is the `Enemy` or enemy `Shot` it hit, or null |
| `Graze` | `(Shot, X, Y)` | `EV_GRAZE` | the player grazes a shot (once per shot) |
| `PlayerHit` | `StgObject?` | `EV_HIT` | the player is hit and the deathbomb window opens; the value is the `Shot` or `Enemy` that did it, or null if unknown |
| `PlayerShootdown` | none | `EV_PLAYER_SHOOTDOWN` | the window ran out and a life is lost |
| `PlayerRebirth` | none | `EV_PLAYER_REBIRTH` | the player is back in play |
| `PlayerSpell` | none | `EV_PLAYER_SPELL` | the player bombs |
| `ItemGet` | `(Item, Type, X, Y)` | `EV_GET_ITEM` | the player touches an item |
| `ItemCollect` | `(Item, Type, CollectType, Parameter)` | `EV_COLLECT_ITEM` | an item starts flying to the player |
| `ItemCancel` | `(Item, Type, CancelType)` | `EV_CANCEL_ITEM` | an item is cancelled |
| `PauseEnter`, `PauseLeave` | none | `EV_PAUSE_ENTER`, `EV_PAUSE_LEAVE` | see [Pausing](#pausing) |

Calling `Delete()` on an object yourself raises no event.

The engine queues these as things happen, and they are fired at the start of the next frame, before any script task runs. A task
started by a listener first runs on the frame after.

**The objects in events** are ordinary `Shot`, `Enemy` and `Item` objects:

- **They may be deleted already**: a shot that hit the player usually is. Check `IsDeleted` before relying on one. A deleted object
  stays deleted: setting something on it does nothing, and it never comes to mean another object, however long you keep it.
- **They compare equal to your own.** Two wrappers of one object are `==` and work as the same dictionary key, so you can tell
  whether the grazed shot is one of yours, or keep data per object:

```csharp
private readonly HashSet<Shot> _marked = [];

Events.Graze.Connect(e =>
{
    if (_marked.Contains(e.Shot) && !e.Shot.IsDeleted) e.Shot.DirectionAngle += 180;
});
```

The wrapper is not the very instance you made (use `==`, not `ReferenceEquals`), and what a wrapper only remembers on the C# side
does not travel: call `SetSourceRect` on it before `SetDestCenter`.

If you write a player script, call `StageFramework.CountBomb()` from its `Events.PlayerSpell` listener and
`StageFramework.CountShootdown()` from its `Events.PlayerShootdown` one: that is how a boss scene knows whether a spell card was
captured.

`new Signal<T>()` (or `Signal` for none) makes signals of your own: `Connect(listener, owner)` returns a connection that `Dispose()`
ends, `Fire(value)` calls the listeners in order, `Next()` is a wait. Give it a name (`new Signal("Boss.Enraged")`) and a throwing
listener is reported under it.

### What happens in a boss fight

A `BossStep` is also told about itself. (Its life, timer and spell data, the old `EV_REQUEST_*` answers, are its virtual properties;
the old `EV_START_BOSS_STEP` is `Initialize`.)

| `BossStep` method | Old event | When |
| --- | --- | --- |
| `OnSpellStarted()` | `EV_START_BOSS_SPELL` | the step becomes a spell card: right after `Initialize` if `IsSpell`, otherwise inside your call to `StartSpell()` |
| `OnTimeout()` | `EV_TIMEOUT` | the timer runs out; the bosses' life has just been set to 0 |
| `OnSpellGained(bonus)` | `EV_GAIN_SPELL` | the spell card is captured; the bonus is already in the score. For a durable spell ended by its timer, in the same frame as `OnTimeout` |
| `OnStepEnded()` | `EV_END_BOSS_STEP` | the bosses are deleted and the next step is about to start; not called if the whole stage is stopped mid-step |

These are methods of the step itself (override them), not stage events. One may call `AddTask`, even after the step's `MainLoop` has returned. Code outside the step, such as the stage script, can listen
to the scene itself, which has ordinary C# events: `scene.SpellStarted`, `scene.SpellGained` and `scene.StepEnded`.

### Pausing

`Events.PauseEnter` (`EV_PAUSE_ENTER`) and `Events.PauseLeave` (`EV_PAUSE_LEAVE`) fire when the engine's
[pause menu](#the-pause-menu) comes up, and when the player carries on. Stopping or restarting the stage from the menu fires no
`PauseLeave`. A package that handles the pause key itself gets neither.

These two run outside the stage's frames, and a replay never pauses. So **change nothing the game depends on** in them: no gameplay
state, no gameplay random numbers, and no task that does either, or the replay of that run will go differently. Sound and looks are fine.

### Events of your own

The old `NotifyEvent` is a `Signal` of your own: inside one DLL, a static one (or an ordinary C# `event`) that both sides can see. A player
script and a stage script are separate DLLs that cannot see each other's types, and there is no message channel between them:
`CommonData` shares values, but does not notify anyone.

## Script errors

An exception in a task or a signal listener does not stop the game: the task ends, or the listener's call is abandoned. You are told in two
places:

- **On screen**, a panel at the top shows what was running, the exception, and the file and line of your code (the line needs the
  `.pdb` beside the DLL, which a normal build puts there). The same error again counts up (`x120`) instead of adding lines. The panel
  keeps the newest three, goes away 15 seconds after an error was last seen, and stays up if the stage ends or the script never
  started.
- **In the engine log**, with the full stack trace the first time; an error that keeps coming is then noted at 10, 100, 1000 ... times.
  The log is the console window, and also `th_dnh_ph3sx.log` beside the executable when *Save LogWindow logs to file* is on in the
  configuration tool.

What you print with `Console.WriteLine` or `Console.Error.WriteLine` goes to the engine log too, not onto the screen.

## The pause menu

A stage started from the script list has the engine's pause menu, as Luau stages do: **Esc** (the pause key) holds the stage (shots,
boss, timer, everything native) and dims its area, and the menu offers to carry on, stop (back to the script list) or start the stage
again. Cancel or the pause key again carries on. There is nothing to write for it: `StageRun` ticks the menu (`PauseMenu.cs`) outside
the stage's own frames, so it runs while the stage is held. A package that starts stages itself (`StartStage`) gets no menu and handles
the pause key as it likes, as does a stage that plays back a replay, which cannot be held.

## Replays and the regression test

The C# ExRumia stage plays the committed replay (`tests/replays/exrumia_synthetic.rpy`) to a trace report that is byte-identical to
the one the Luau version produces: the CTest entry `replay_regression_dotnet` checks it (as `replay_regression` does for Luau).
`replay_spell_dotnet` (and `replay_spell` for Luau) play the same replay with the player kept invincible, up to frame 2400: the
player is shot down before the first spell card fires its big balls, so only this run reaches them and their emitters.

## Limits

- No app-local runtime: a machine-wide .NET 11 runtime must be installed.
- The ported `ph3sx` sample scripts exist for Luau only.
- C# 15 unions are a new language feature; check the .NET 11 release notes before relying on details.
