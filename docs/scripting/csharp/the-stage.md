# The stage (C#)

The objects of a stage, the bullets and the events, from C#. What C# and Luau share (coordinates, draw layers, `.anim` files, hit
areas, the table of stage events, replays) is in [The engine](../engine.md); every member is in the [API reference](api-reference.md).

## Stage objects

The old functions are members of these; each one's tooltip names the function it replaces, and [Porting from
Danmakufu](../porting-from-dnh.md#functions-by-family) lists them by family.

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
| Score, graze, random numbers, slow motion, the frame count | `Stage` (`Score`, `Rand`, `StartSlow`, `StopSlow`, `CurrentFrame` ...) |
| The 3D camera, the 2D camera, fog | `Camera`, `Camera2D`, `Fog` |
| Keyboard, mouse, virtual keys | `Input` (and `Actions`, below) |
| Window, monitor, frame rate, clock | `GameSystem` |
| Drawing: sprites, primitives, text, meshes, particles | `Sprite2D`, `Sprite3D`, `SpriteList2D`, `Primitive2D`/`3D`, `Text`, `Mesh`, `ParticleList2D`/`3D`, `Trajectory3D` |
| Render targets, hiding layers | `RenderTexture` (with [draw layer ranges](../engine.md#draw-layers)) |
| Your own shaders; scene transitions | `Shader`, `Material` ([Shaders](../shaders.md)), `Transition` |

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
- An enemy's hit shapes are **attached** once: `Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24))`; the player's
  is `Player.Collider(Collider.Circle(1), graze: 20)`. See [Hit areas](../engine.md#hit-areas).
- The **built-in items** (power, point ...) are always drawn the same way: only `SetVisible` changes how they look. Custom items take
  colour, alpha, scale and angle.
- `Input`'s keyboard and mouse, and everything in `GameSystem`, are **not part of a replay**. Decide nothing in a stage by them
  ([Determinism and replays](../engine.md#determinism-and-replays)).
- A sprite's poses can be an animation file: `Boss.Animate(ScriptDirectory + "ExRumia.anim")` and then only values
  ([Sprite animations](../engine.md#sprite-animations)).

## Firing bullets

A pattern is described once and fired in **one native call**, however many bullets it makes: a style (a graphic id converts to a
`BulletStyle`; `new BulletStyle(graphic, Delay: 30)` adds the spawn effect), a `Motion` and a `Shape`.

```csharp
private static readonly Shape Ring = Shape.Ring(24);
private static readonly Motion SlowThenAim =
    Motion.Accel(speed: 5, accel: -0.1f, max: 1).After(60, Motion.Change(speed: 3, angle: 0, aim: true));

Shot.Fire(x, y, new BulletStyle(DS.RICE_S_BLUE, Delay: 30), SlowThenAim, Ring);
```

- Shapes: `Shape.Single()` (the default), `Shape.Ring(n)`, `Shape.Spread(n, arc)`, each with `angle`, `radius` (start that far out),
  `stack` and `stackSpeed` (copies of each bullet, each faster).
- Motions: `Motion.Linear(speed, angle)`, `Motion.Accel(speed, angle, accel, max, spin)`; `aim: true` measures the angle from the
  line to the player. `.After(frames, m)` changes later: a `Linear` there zeroes everything else, an `Accel` sets all five numbers,
  `Motion.Change(...)` only what it gives (with `aim`, relative to the player at that moment).
- Any number may be `Rng.Range(a, b)` or `Rng.Angle()`: **each bullet draws its own** from the stage's random generator when it is
  fired (speed, then angle, then the rest, bullet by bullet in shape order), so replays stay the same.

A description moves its shots as the old `CreateShotA1` / `A2` and `ObjMove_AddPatternA1..A5` did with the same numbers (the same
encoding as the Luau library's); those calls are gone. `Shot.Fire` returns the shots it made (fewer at the shot cap); `Shot.FireOne`
returns one, never null: at the cap it is a dead shot, deleted already, on which every call does nothing. Lasers and player shots have
their own calls: `Shot.CreateLooseLaser`, `CreateStraightLaser`, `CreateCurveLaser`, `CreatePlayerShot`.

An **emitter** fires a description from an object on its own, natively, for as long as the object exists:

```csharp
Shot ball = Shot.FireOne(x, y, DS.BALL_L_BLUE, Motion.Linear(speed: 2, angle: 90));
Emitter emitter = ball.Emit(DS.BALL_S_BLUE, Motion.Linear(speed: Rng.Range(0.5, 1.5), angle: Rng.Angle()), times: 300);
```

`every` is the frames between fires (default 1), `times` how many (0: until stopped). The first fire is in the same frame, right
after the scripts, from where the object is then. `emitter.Stop()`, `emitter.IsActive`, and `yield return emitter.Done` waits for it.
Called from a task, the emitter counts as that task's work: the script is not over while it still fires.

`PatternShot` is the old `ObjPatternShot` (patterns with transforms); `BulletProgram` runs bullets by a program of their own ([Bullet programs](../bullet-programs.md)).

## Events

What happens on the stage (the old `@Event`) arrives as **signals** in `Events`; any script, the player or a boss step connects to
the ones it cares about, and a task can wait for one. The signals, their values and the old event of each are listed in
[Stage events](../engine.md#stage-events).

```csharp
public override void Initialize()
{
    Events.Graze.Connect(e => _grazed++);
    Events.PlayerHit.Connect(by => AddTask(Flash()), owner: Boss);   // ends by itself once the boss is deleted
}

var by = new Result<StgObject?>();
yield return Events.PlayerHit.Next(by);                               // the next hit, and what hit
var (shot, x, y) = await Events.Graze;                                // in an async routine
```

`await Events.Graze` in a loop gives only the first graze of a frame. A stream keeps every one until it is read:

```csharp
using var grazes = Events.Graze.Stream();
while (true)
{
    var (shot, x, y) = await grazes;                                  // in an iterator: yield return grazes.Next(result);
    ...
}
```

A listener cannot yield: start a task for anything that takes time. One that throws is logged (as `Events.Graze listener`), and the
others still run. Every connection is dropped when a stage starts, so connect in `Initialize` (a player, in `Create`). The engine fires
the events at the start of the next frame, before any script task runs; a task started by a listener runs at once, up to its first
wait.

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

### Events of your own

`new Signal<T>()` (or `Signal` for none) makes signals of your own: `Connect(listener, owner)` (the owner: any object, or an
`ITaskOwner` of your own) returns a connection that `Dispose()` ends, `Fire(value)` calls the listeners in order, `Next()` is a wait.
Give it a name (`new Signal("Boss.Enraged")`) and a throwing listener is reported under it.

The old `NotifyEvent` is such a signal: inside one DLL, a static one (or an ordinary C# `event`) that both sides can see. A player
script and a stage script are separate DLLs that cannot see each other's types, and there is no message channel between them:
`CommonData` shares values, but does not notify anyone.

## What happens in a boss fight

A `BossStep` is also told about itself. (Its life, timer and spell data, the old `EV_REQUEST_*` answers, are its virtual properties:
`Life`, `Lives`, `TimerSeconds`, `IsSpell`, `SpellScore`, `IsLastSpell`, `IsDurable`, `RequireAllDown`; the old `EV_START_BOSS_STEP` is
`Initialize`.)

| `BossStep` method | Old event | When |
| --- | --- | --- |
| `OnSpellStarted()` | `EV_START_BOSS_SPELL` | the step becomes a spell card: right after `Initialize` if `IsSpell`, otherwise inside your call to `StartSpell()` |
| `OnTimeout()` | `EV_TIMEOUT` | the timer runs out; the bosses' life has just been set to 0 |
| `OnSpellGained(bonus)` | `EV_GAIN_SPELL` | the spell card is captured; the bonus is already in the score. For a durable spell ended by its timer, in the same frame as `OnTimeout` |
| `OnStepEnded()` | `EV_END_BOSS_STEP` | the bosses are deleted and the next step is about to start; not called if the whole stage is stopped mid-step |

These are methods of the step itself (override them), not stage events. One may call `AddTask`, even after the step's `MainLoop` has
returned. Code outside the step, such as the stage script, can listen to the scene itself, which has ordinary C# events:
`scene.SpellStarted`, `scene.SpellGained` and `scene.StepEnded`.

## Pausing

### The pause menu

A stage started from the script list has the engine's pause menu, as Luau stages do: **Esc** (the pause key) holds the stage (shots,
boss, timer, everything native) and dims its area, and the menu offers to carry on, stop (back to the script list) or start the stage
again. Cancel or the pause key again carries on. There is nothing to write for it: `StageRun` ticks the menu (`PauseMenu.cs`) outside
the stage's own frames, so it runs while the stage is held. A package that starts stages itself (`StartStage`) gets no menu and handles
the pause key as it likes, as does a stage that plays back a replay, which cannot be held.

### Pause events

`Events.PauseEnter` (`EV_PAUSE_ENTER`) and `Events.PauseLeave` (`EV_PAUSE_LEAVE`) fire when the engine's pause menu comes up, and when
the player carries on. Stopping or restarting the stage from the menu fires no `PauseLeave`. A package that handles the pause key itself
gets neither.

These two run outside the stage's frames, and a replay never pauses. So **change nothing the game depends on** in them: no gameplay
state, no gameplay random numbers, and no task that does either, or the replay of that run will go differently. Sound and looks are fine.

## Players from parts

A player script is configured from parts rather than written as one state machine (see `managed/Scripts/DefaultPlayer/RumiaPlayer.cs`):

- **Input actions**: `Actions.Shot.IsDown` (pressed or held), `IsPressed`, `IsHeld`, `IsReleased`, `IsFree` and
  `State`; the menu keys are actions too (`Actions.Ok`, `Cancel`, `Pause`, `Up` ...). `Actions.Focus.Key` is the virtual key behind an
  action, and a game may point it elsewhere. Replays record the keys, so actions replay too.
- **Its sprite** is an animation: `Player.Animate(Dir + "Rumia.anim")` with rules such as `when key.left -> left`
  ([Sprite animations](../engine.md#sprite-animations)).
- **The shot controller**: `new BurstFire { Period = 5, Length = 30, OffsetY = -16, Unfocused = [...], Focused = [...] }` fires a burst
  of `Length` frames, a volley every `Period`, on a press of shot (a tap still fires a whole burst; holding starts the next one right
  after). A volley lists `VolleyShot(speed, angle, damage, penetration, graphic)`, fired in order; `OnFocusedBurst` and `OnUnfocused`
  hook what else happens (the default player's homing shot). Add `burst.Run(Player)` as a task in `Run`.
- **The bomb is a scene**: `StartScene(new RumiaBomb(...))` from `Events.PlayerSpell`; a `PlayerScript` starts scenes among its tasks
  (`Tasks`, the stage framework's). What the bomb adds with `AddTask` is its own and ends with it. `SpellArea` is the bomb's hit area.
- **Hit, shootdown and rebirth** are signals too: `Events.PlayerHit.Connect(...)` in `Create`. The stage drops every connection when
  it starts, so a player connects in `Create`, after that.

## Common data

`CommonData` keeps named values every script of a game sees, in areas (the old `SetAreaCommonData` and friends); a value is a
number, enum (kept as its number), bool or string, or an array or list of those: `int[]`, `List<string>`, an `object[]` that mixes kinds, arrays of arrays. A named area is reached through the **indexer** `CommonData.Areas["Score"]` (C# has no
static indexer, so it hangs off `Areas`); the area-less `SetCommonData` family are separate `...Default` functions on `CommonData`
itself, for the area called `"default"`, with no indexer. The data stays while you play the same game again, and is cleared when a script
of another game (another folder under `script/`) starts:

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
| `SaveCommonDataAreaToReplayFile(area)` / `LoadCommonDataAreaFromReplayFile(area)` | `Areas[area].SaveToReplay()` / `Areas[area].LoadFromReplay()` |

`Areas[name]` is only the area's name (a small struct), so it is fine to keep it in a variable (`var score = CommonData.Areas["Score"];`)
and the area need not exist yet; the first `Set` or a successful `Load` makes it. `Get` returns the fallback for a missing key or one of
another type. Numbers are kept exactly: a whole number (any integer type, or an enum) as a 64-bit integer, a `decimal` as a `decimal`,
`float` and `double` as a `double`, so `long.MaxValue` or a price of `19.99m` comes back to the last digit, from a file too. A stored
number converts to any numeric type or enum that can hold it (cut toward zero for the whole-number ones), and gives the fallback if it
cannot (300 asked for as a `byte`). Read as `object`, or as an item of an `object[]`, a whole number is a `long` (a `ulong` past
`long.MaxValue`), not a `double`. An array comes back as the
array or list type asked for, `Get("stages", Array.Empty<int>())` or `Get("names", new List<string>())` (the list interfaces work too),
and as the fallback if any item is not of that type. What is stored is a copy, and so is an array handed out: changing either changes
nothing in the data. `Load` returns `false`, leaving the area as it was, for a
missing or invalid file; `Save` throws an `IOException` if it cannot write. Without a path the file is `CommonData.DefaultPath(area)`,
`data/<SaveName>/<area>.dat` in the engine folder. `CommonData.SaveName` starts as the name of the folder under `script/` that holds the
script you started, so `script/MyGame/MyGame.dll` saves in `data/MyGame/` (a package's stages save there too); set it to use another
name. A name set by a script lasts until its last script ends. Older versions saved `data/<SaveName>_common_<area>.dat` (`game` when no
name was set): `Load` still reads such a file while there is no new one, and `Save` writes the new one and leaves the old one alone. The
file format is this engine's own: neither the classic engine's files nor the Luau backend's (the same place, but another format) can be
read.

```csharp
var score = CommonData.Areas["Score"];
score.Load();                                                      // A1: data/<SaveName>/Score.dat; false if there is none yet
long best = score.Get("High_Score", 0L);
score.Set("High_Score", Math.Max(best, points));
score.Save();

CommonData.SetDefault("Continues", 2);                             // the default area, no indexer
score.Set("Stages", new[] { 1, 2, 4 });
int[] stages = score.Get("Stages", Array.Empty<int>());
```

### Typed areas

Instead of keys as strings and a fallback at every `Get`, a class can declare an area's keys as properties: mark a `partial` class
`[CommonDataArea("Score")]` and declare `static partial` properties, and the build writes their bodies (the generator of
[Assets and build checks](build-checks.md)). Each property reads and writes the key of its name in `CommonData.Areas["Score"]`:

```csharp
using System.ComponentModel;

[CommonDataArea("Score")]
public static partial class ScoreData
{
    [DefaultValue(3)] public static partial int Lives { get; set; }            // 3 while the key is missing
    [CommonDataKey("High_Score")] public static partial long HighScore { get; set; }
    public static partial List<string> SpellsGot { get; set; }                 // an empty list while missing
    public static partial int? Continues { get; set; }                         // null while missing; = null removes the key
    [DefaultValue(Difficulty.Normal)] public static partial Difficulty Level { get; set; }   // an enum, kept as its number
}

ScoreData.Area.Load();                     // Area: CommonData.Areas["Score"], for Save, Load, Clear ...
ScoreData.HighScore = Math.Max(ScoreData.HighScore, points);
ScoreData.Area.Save();
```

- A missing key, or one holding another type, gives the `[DefaultValue]` (a constant of the property's type), else 0, `false`, `""`,
  an empty array or list, or `null` for a nullable property. Setting a nullable property to `null` removes its key.
- A property's type is one `Get` accepts: a number, enum, bool or string, an array or list of those (`object[]` mixes kinds), or a
  nullable number, enum or bool. An enum is kept as its number, so a file, a replay or a Luau script sees the number; its
  `[DefaultValue]` is one of its names (or a number). `[CommonDataArea]` without a name is the default area.
- The data is the area's, not the class's: a script that uses `CommonData.Areas["Score"].Get("High_Score", 0L)` sees the same value.
- The build reports a class that is not `partial`, a property that is not `static` or of a type the data cannot hold, two properties
  with one key, and a `[DefaultValue]` that does not fit (DMK1101 to DMK1105).

## Textures

A sprite loads its picture when it is made, which can stall that frame. `Texture` loads files earlier (the old `LoadTexture` and
`LoadTextureInLoadThread`). `Texture.PreloadAsync(path)` decodes on a worker thread and uploads a little each frame, so the game keeps
drawing. It returns an `AssetLoad` to wait for, which knows whether the file loaded. `Texture.Preload(path)` loads right now on the calling
thread and returns `false` if it cannot. `Texture.Pending` is how many background loads are not ready yet (a failed one counts as done).
`Texture.Unload(path)` lets go of a kept file (they are not released when the script ends):

```csharp
AssetLoad boss = Texture.PreloadAsync(ScriptDirectory + "boss.png");
AssetLoad music = Sound.PreloadAsync(ScriptDirectory + "theme.ogg");
yield return AssetLoad.All(boss, music);   // show "Loading..." meanwhile if you like
if (!boss.Succeeded) { /* missing, or not a picture */ }
```

One load is `yield return boss.Done;`, or `if (!await boss)` in an `async DanmakuTask`. A load is not a task: it goes on when the task that
waits for it stops. How many frames it takes differs from run to run, so load before the stage starts (in the package), or let nothing in
the game depend on when it is done; otherwise a replay will not play back the same.

3D models work the same way: `Mesh.PreloadAsync(path)`, `Mesh.Preload(path)` and `Mesh.Unload(path)`. A model's pictures are loaded with it.

`Texture.Size(path)` is the old `GetTextureWidth` / `GetTextureHeight`; `Texture.Save` and `Texture.Encode` write a texture or render
target to a file or to bytes.

## Fonts

`text.FontFamily = "Arial";` picks the font of a `Text` by custom alias, loaded font path, or installed OS family name (the old
`ObjText_SetFontType`). Custom fonts shipped with a game (including inside archives) can be loaded once with
`Text.LoadFont(path, alias)` and then selected by alias, OpenType family name, or path at any size:

```csharp
Text.LoadFont(ScriptDirectory + "MyFont.ttf", alias: "ui");
var label = new Text { Content = "Spell Card", FontFamily = "ui", FontSize = 24 };
```

If no loaded or installed font matches, the font is unchanged and the getter keeps returning the previous name;
`text.TrySetFontFamily("Yu Mincho")` returns `false` in that case, letting a script try a few names in turn. Real Bold/Italic OS
faces are used when installed (otherwise `FontBold` and `FontItalic` style the regular face). Non-default fonts automatically fall
back to the engine's default font for missing glyphs (such as CJK characters inside a Latin font).

## Sound

`Sound.PlaySe(path)` and `Sound.PlayBgm(path, loopStart, loopEnd)` play a file (the old `PlaySE`, `PlayBGM`); `Sound.Stop(path)` and
`Sound.StopAll()` stop them, with an optional fade in milliseconds. `Sound.Preload(path)` / `Sound.Unload(path)` load a file
ahead, and `Sound.PreloadAsync(path)` does it in the background (see [Textures](#textures)). `Sound.Create(path, division)` is a sound object of your own (the old `ObjSound_*`): `Play()`, `Pause()`, `Stop()`, `Volume` and
`Pan` (fractions, 0 to 1 and -1 to 1, not the old percentages), `Loop`, `SetLoopTime(start, end)`, `Seek(seconds)`, `Fade(rate)`,
`LengthSeconds` ... It is `IDisposable`. `Sound.SetDivisionVolume(division, volume)` sets the volume of the BGM, sound-effect or voice
division.

When a stage that a package started ends, only **stage-scoped** sound objects and drawn objects are torn down; package-owned sound
objects (such as menu/package BGM) and package-owned UI survive across stages. Preloaded files stay in memory until `Sound.Unload`,
or when the package itself closes. A WAV file is kept uncompressed, so unload long ones that are done with.

## Degrees

Angles in the engine are degrees, and `Math`/`MathF` take radians. `MathDeg` is the old language's `sin`/`cos`/`atan2` on `float`, the
type the engine's own API uses, so there is nothing to cast: `Sin`, `Cos`, `Tan`, `Asin`, `Acos`, `Atan`, `Atan2(y, x)`, `SinCos` (both
at once: `var (s, c) = MathDeg.SinCos(a);`), `ToRadians` and `ToDegrees`. Quarter turns are exact (`MathDeg.Cos(90)` is `0`, not
`-4e-8`). `Direction(angle)` is the unit vector pointing that way (`Direction(angle, length)` scales it) and `Angle(vector)` is the
way back. `Deg` is the same on `double`.

```csharp
sprite.Position = new Vector2(cx + MathDeg.Cos(angle) * radius, cy + MathDeg.Sin(angle) * radius);
float toPlayer = MathDeg.Atan2(player.Y - Boss.Y, player.X - Boss.X);
Vector2 step = MathDeg.Direction(toPlayer, speed);          // the same as (Cos, Sin) * speed
float heading = MathDeg.Angle(target - from);               // the way back
```
