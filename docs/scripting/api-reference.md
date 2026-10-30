# API reference

Everything here is in the `Danmakufu.Host` namespace (`using Danmakufu.Host;`). The same descriptions are in
`Danmakufu.Host.xml` for your editor. [Concepts](concepts.md) explains the ideas behind the types; this page lists what exists.

Contents: [script classes](#script-classes) - [tasks](#tasks-and-timing) - [boss fights](#boss-fights) - [stage](#stage) -
[player](#player) - [enemies](#enemies) - [movement](#movement-stgobject) - [shots](#shots) - [pattern shots](#pattern-shots) -
[items](#items) - [bomb areas](#bomb-areas) - [events](#events) - [render objects](#render-objects) -
[camera, fog, render-to-texture](#camera-fog-and-render-to-texture) - [sound](#sound) - [common data](#commondata) -
[replays and packages](#replays-and-packages) - [helpers](#helpers-and-constants)

## Script classes

### `[Script]`

`[Script(ScriptType type, ...)]` on a class marks it as a script the select screen lists. Arguments must be constants. A script
without a `Title` is not listed.

| Property | Old header | Meaning |
| --- | --- | --- |
| `Type` (constructor) | `#TouhouDanmakufu[...]` | `Single`, `Plural`, `Stage`, `Package`, `Player` |
| `Id` | `#ID` | Stable id; defaults to the class name |
| `Title` | `#Title` | Name in the list |
| `Text` | `#Text` | Description under the list; supports `[r]` (new line), `[font ..]`, `[ruby ..]` |
| `Image` | `#Image` | Preview image. `./x.png` is relative to the DLL's folder, anything else to the engine's folder |
| `ReplayName` | `#ReplayName` | Name shown for player scripts in replays |
| `Stage` | - | Default `true`: run on the stage (player, HUD, shot sheet). `false` for packages and scripts that only draw |
| `Background` | `#Background` | Only the default IceMountain background is recognised (path containing `IceMountain`) |
| `System` | `#System` | Metadata only |
| `Players` | `#Player` | Player scripts this script offers; empty = the default list |

### `DanmakufuScript`

The base of `Single` (through `BossStep`), `Plural`, `Stage` and `Package` scripts. It is a `StageEventHandler`.

| Member | Description |
| --- | --- |
| `virtual void Initialize()` | Called once, before the first frame of `MainLoop` |
| `abstract IEnumerable<object?> MainLoop()` | The script's first task |
| `string ScriptDirectory` | The DLL's folder relative to the engine, ending in `/` |
| `void AddTask(IEnumerable<object?> routine)` | Starts a task; it first runs next frame |
| `static IEnumerable<object?> Frames(int count)` | `yield return Frames(n);` waits `n` frames |
| `ChildScript StartScript(DanmakufuScript child)` | Runs another script alongside this one |
| `StageRun StartStage(DanmakufuScript main, StageReplay? replay = null, PlayerChoice? player = null)` | Plays `main` as a complete stage (for packages). With an empty `replay` the keys are recorded into it; with a recorded one the stage is played back |
| `void CloseScript()` | Ends this script's tasks at the end of the frame |
| `void CloseStage()` | Ends the whole stage immediately, without the end delay |

`ChildScript`: `bool IsClosed`, `void Close()`.

`StageRun`: `bool IsFinished`, `StageResult Result` (`Running`, `Cleared`, `PlayerDown`, `BrokenOff`), `bool IsReplay`,
`string PlayerReplayName`, `void Terminate()`. After a stage script finishes, the stage stays up for
`StageRun.EndDelayFrames` (300) frames so the last shots clear.

### `PlayerScript`

The base of `Player` scripts (also a `StageEventHandler`).

| Member | Description |
| --- | --- |
| `abstract void Create()` | Create the player object (`Player = Player.Create()`) and load what it needs. Called before the stage script's `Initialize` |
| `abstract void Run(TaskManager tasks)` | Add the player's tasks to `tasks` (the stage framework's task manager) |
| `Player Player` | The player object, valid after `Create` |

`PlayerChoice(string AssemblyPath, string TypeName)` picks a player script for `StartStage`; `PlayerChoice.Default` is the
bundled Rumia. `managed/Scripts/DefaultPlayer/RumiaPlayer.cs` is a full example (shots, slow-move homing shot, bomb,
hit effect).

## Tasks and timing

| Type | Members |
| --- | --- |
| `TaskManager` | `Add(routine)`, `Tick()`, `Count`, `RequestStop()`, `Clear()`. Normally you use `AddTask`; a `TaskManager` is what a player script's `Run` receives |

A routine may `yield return null` (wait a frame) or `yield return` another `IEnumerable<object?>` (run it to completion, then
continue). Any other value acts like `null`.

## Boss fights

### `BossStep : DanmakufuScript`

The base of `Single` scripts and the steps of a `BossScene`. Override the virtual properties you need:

| Member | Default | Description |
| --- | --- | --- |
| `double Life` | 100 | Life of the boss |
| `IReadOnlyList<double> Lives` | `[Life]` | One entry per boss when the step has several |
| `double TimerSeconds` | 0 | Time limit in seconds (0 = none); at zero the bosses' life is set to 0 |
| `bool IsSpell` | false | The step is a spell card |
| `long SpellScore` | 0 | Bonus for capturing it |
| `bool IsLastSpell` | false | A last spell ends as soon as the player is hit |
| `bool IsDurable` | false | Keeps the full bonus however long it took |
| `bool RequireAllDown` | true | Every boss must be down to end the step (false: one is enough) |
| `Enemy Boss` / `IReadOnlyList<Enemy> Bosses` | | The boss objects the scene created |
| `BossScene Scene` | | The scene running the step |
| `void StartSpell()` | | Turns the step into a spell card |

### `BossScene`

| Member | Description |
| --- | --- |
| `void Add(int group, BossStep step)` | Adds a step. Steps of one group are fought together, in order; groups run in order |
| `IEnumerable<object?> Run()` | The task that plays the fight: `AddTask(scene.Run())` |
| `bool IsDeleted` | All steps have been played |
| `static BossScene? Current` | The running scene |
| `IsActive`, `IsSpell`, `IsLastSpell`, `IsDurable`, `PrimaryBoss` | State of the active step |
| `TimerFrames`, `OriginalTimerFrames`, `TimerSeconds`, `SpellScore` | Clock and bonus right now |
| `ShootdownCount`, `BombCount` | Player misses / bombs during the active step |
| `RemainingSteps`, `ActiveStepTotalLife`, `ActiveStepTotalMaxLife`, `ActiveStepLifeRates` | What the boss life bar shows |
| `event Action? SpellStarted`, `event Action<long>? SpellGained`, `event Action? StepEnded` | Notifications |

## Stage

`Stage` (static) holds stage-wide state and the replay-safe random generator.

| Member | Description |
| --- | --- |
| `RectF Frame` (get/set), `FrameWidth`, `FrameHeight` | The playfield on the screen (default x 32, y 16, 384 x 448) |
| `long Score`, `Graze`, `Point` (get/set) and `AddScore`, `AddGraze`, `AddPoint` | The counters |
| `double Rand(double min, double max)`, `int RandInt(int min, int max)` | Random numbers from the stage's generator. Use these, never `System.Random` |
| `uint RandSeed` | The generator's seed (replays restore it) |
| `(float X, float Y)? NearestEnemyPosition(float x, float y)` | The enemy hit area nearest to a point, or null |
| `void Shake(float x, float y)` | Offsets the playfield's contents by pixels (screen shake); `(0, 0)` resets |

`Deg` has `Sin`, `Cos`, `Tan`, `Asin`, `Acos`, `Atan2` (all in degrees) and `ToRadians`. `RectF.FromLTRB(l, t, r, b)` builds a
rectangle from the old left/top/right/bottom form.

## Player

`Player : StgObject`. `Player.Create()` makes the stage's player object (once); `Player.Current` returns it (null before it
exists). The player moves by itself from the arrow keys and slow-move key; shooting and bombing are the player script's job.

| Member | Description |
| --- | --- |
| `static Player Create()`, `static Player? Current` | |
| `static KeyState GetKeyState(VirtualKey key)` | `Free`, `Push`, `Pull`, `Hold`. Works outside a stage too (packages use it) |
| `double Life`, `Spell`, `Power` (get/set) | Lives, bomb stock, power |
| `PlayerState State` | `Normal`, `Hit` (deathbomb window), `Down`, `End` (no lives left) |
| `void AddIntersectionCircle(float offsetX, float offsetY, float hitRadius, float grazeRadius)` | Hit circle plus graze ring |
| `void SetInvincibilityFrame(int frames)`, `int InvincibilityFrame` | |
| `void EndSpell()` | The bomb is over; the next may start |

`VirtualKey`: `Left`, `Right`, `Up`, `Down`, `Ok`, `Cancel`, `Shot`, `Bomb`, `SlowMove`, `User1`, `User2`, `Pause`.

## Enemies

`Enemy : StgObject`. An enemy has no behaviour of its own: move it, shoot with it and delete it from your script. Boss steps get
their bosses from the scene; use `Enemy.Create()` for ordinary enemies.

| Member | Description |
| --- | --- |
| `static Enemy Create(bool isBoss = false)` | |
| `double Life` (get/set), `AddLife(delta)`, `LifeDelta` | `LifeDelta` is how much life changed last frame (negative = damage) |
| `SetIntersectionCircleToShot(x, y, radius)` | Where player shots hurt it, absolute stage coordinates, **this frame only** |
| `SetIntersectionCircleToPlayer(x, y, radius)` | What hurts the player on contact, **this frame only** |
| `AddIntersectionCircle(offsetX, offsetY, radius)` | A permanent circle relative to the enemy, tracked as it moves |
| `SetDamageRate(shot, spell)` | Multipliers for damage from shots and bombs |
| `SetAutoDelete(bool)` | Delete it when it leaves the screen |

## Movement (`StgObject`)

`Shot`, `Enemy`, `Item`, `Player` and `SpellArea` share these.

| Member | Description |
| --- | --- |
| `float X`, `float Y` (get/set) | Position |
| `double Speed` (get/set) | Pixels per frame |
| `double DirectionAngle` (get/set) | Degrees, 0 = right, clockwise |
| `void MoveTo(double x, double y, int frames, LerpType lerp = Linear)` | Move to a point over some frames, replacing the current movement. `LerpType`: `Linear`, `Smooth`, `Smoother`, `Accelerate`, `Decelerate`, `CubicIn`, `CubicOut`, `SineIn`, `SineOut` |
| `void AddPattern(int frame, double speed, double angle)` | After `frame` frames, restart movement with this speed and angle (acceleration and angular velocity reset) |
| `void AddPattern(int frame, double speed = NoChange, double angle = NoChange, double acceleration = NoChange, double maxSpeed = NoChange, double angularVelocity = NoChange, double angularAcceleration = NoChange, double angularMax = NoChange, int shotDataId = NoChange, StgObject? relativeTo = null)` | After `frame` frames change whichever values you name; the rest keep going. `relativeTo` makes the angle relative to another object (e.g. the player) |
| `bool IsDeleted`, `void Delete()` | |
| `void SetTexture(string)`, `SetSourceRect(RectF)`, `SetDestRect(RectF)`, `SetDestCenter()` | Appearance of the object (the player and bosses use these) |

`StgObject.NoChange` is the "leave this value alone" marker.

## Shots

`Shot : StgObject`. Shots move, collide, draw and delete themselves once created. The `Create*` methods return `null` when the
shot cap (10000) is reached or no stage is running, so check before using the result.

| Member | Description |
| --- | --- |
| `static bool LoadEnemyShotData(string path)`, `LoadPlayerShotData(string path)` | Load a shot sheet (the `#ShotData` format). The default enemy sheet is loaded by the stage framework, so `DS.*` ids work |
| `static Shot? CreateA1(float x, float y, float speed, float angle, int graphic, int delay, ShotOwner owner = Enemy)` | A shot with speed and angle |
| `static Shot? CreateA2(x, y, speed, angle, accel, maxSpeed, graphic, delay, owner = Enemy)` | Plus acceleration capped at `maxSpeed` |
| `static Shot? CreateA2(x, y, speed, angle, accel, maxSpeed, angularVelocity, graphic, delay, owner = Enemy)` | Plus angular velocity (degrees per frame) |
| `static Shot? CreateB1(x, y, speedX, speedY, graphic, delay, owner = Enemy)` | Velocity as (x, y) |
| `static Shot? CreateLooseLaser(x, y, speed, angle, length, width, graphic, delay, owner = Enemy)` | Loose laser |
| `static Shot? CreateStraightLaser(x, y, angle, length, width, deleteFrame, graphic, delay, owner = Enemy)` | Straight laser; `deleteFrame` 0 = never |
| `static Shot? CreateCurveLaser(x, y, speed, angle, length, width, graphic, delay, owner = Enemy)` | Curve laser |
| `static Shot? CreatePlayerShot(float x, float y, double speed, double angle, double damage, double penetration, int graphic)` | A player shot; `penetration` is how many hits it survives |
| `static int Count` | Live shots of both owners |
| `static void DeleteInCircle(ShotDeleteType type, ShotDeleteEffect effect, ShotOwner owner, float cx, float cy, float? radius = null)` | Bullet cancel. No radius = the whole playfield |

`delay` is the number of frames the shot spends as a spawn marker before it becomes dangerous. `ShotOwner`: `Player`, `Enemy`,
`Both` (only for `DeleteInCircle`). `ShotDeleteType`: `All`, `ShotOnly` (keeps lasers), `Child`. `ShotDeleteEffect`: `Immediate`,
`Fade`, `ConvertToItem`.

`DS` holds the 250 default shot graphics (`DS.BALL_S_RED`, `DS.RICE_S_BLUE`, ...), the names of the old `DS_*` constants without
the prefix.

## Pattern shots

`PatternShot` fires configurable patterns (the old `ObjPatternShot`): configure once, `Fire()` as often as you like, `Delete()`
when done. All angles are degrees.

| Member | Description |
| --- | --- |
| `static PatternShot? Create(ShotOwner owner = Enemy)`, `Clone()` | `Clone` copies the settings and transforms |
| `StgObject? Parent` (set) | The base point follows this object |
| `PatternType Pattern` (set) | `Fan`, `FanAimed`, `Ring`, `RingAimed`, `Arrow`, `ArrowAimed`, `Polygon`, `PolygonAimed`, `Ellipse`, `EllipseAimed`, `ScatterAngle`, `ScatterSpeed`, `Scatter`, `Line`, `LineAimed`, `Rose`, `RoseAimed` |
| `PatternShotKind Kind` (set) | `Shot`, `LooseLaser`, `StraightLaser`, `CurveLaser` |
| `int Graphic`, `int Delay`, `BlendMode InitialBlend` (set) | |
| `SetShotCount(int way, int stack)` | Shots per row and number of rows |
| `SetSpeed(double baseSpeed, double argument)`, `SetAngle(double baseAngle, double argument)` | Base value and the pattern's argument (spread / spacing) |
| `SetBasePoint(x, y)`, `SetBasePointOffset(x, y)`, `SetBasePointOffsetCircle(angle, radius)` | Where the pattern is fired from. `PatternShot.BasePointReset` (the default) means "the parent's position" |
| `float ShootRadius` (set) | Shots start this far out along their direction |
| `SetLaserParameter(int width, int length)` | For lasers |
| `AddTransform(TransformType type, params double[] parameters)`, `SetTransform(int slot, TransformType type, params double[] parameters)` | Changes a fired shot goes through |
| `Shot[] Fire()` | Fires the pattern and returns the shots it made |
| `bool IsDeleted`, `Delete()` | |

`TransformType` and its parameters: `Wait(frames)`, `AddSpeedAngle(frames, delay, acceleration, angularVelocity)`,
`AngularMove(frames, angularVelocity, speed...)`, `NDecelChange(frames, ...)`, `GraphicChange(graphic)`,
`BlendChange(blendMode)`, `ToSpeedAngle(frames, speed, angle)`, `AddPatternA1`, `AddPatternA2`, `AddPatternB1`, `AddPatternB2`,
`AddPatternC1`, `AddPatternC2`. The samples `managed/Scripts/Samples/SampleB.cs` (B01-B04) use most of them.

## Items

`Item : StgObject`.

| Member | Description |
| --- | --- |
| `static bool LoadItemData(string path)` | Load a custom item sheet (only needed for `CreateCustomA1`) |
| `static Item? CreateA1(ItemType type, float x, float y, long score)` | A built-in item |
| `static Item? CreateCustomA1(int imageId, float x, float y, long score)` | An item with a graphic from your sheet |
| `static Item? CreateScore(long score, float x, float y)` | A floating score popup (not collectable, vanishes after 30 frames) |

`ItemType`: `OneUp`, `OneUpSmall`, `Spell`, `SpellSmall`, `Power`, `PowerSmall`, `Point`, `PointSmall`, `ScoreText`, `Bonus`, `User`.

## Bomb areas

`SpellArea : StgObject` is the damage area of a bomb. It is invisible: draw the bomb's looks with ordinary objects.

| Member | Description |
| --- | --- |
| `static SpellArea? Create()` | |
| `double Damage` | Damage per frame to enemies inside |
| `bool EraseShot` | Erase enemy shots inside (default true) |
| `SetCircle(x, y, radius)` | The area, in stage coordinates, **this frame only** - set it every frame |

## Events

See [Concepts: events](concepts.md#events) for when each fires. `StageEventHandler` (the base of `DanmakufuScript`,
`BossStep` and `PlayerScript`) has these virtual methods, all empty by default: `OnShotDeleted`, `OnPlayerShotDeleted`,
`OnGraze`, `OnPlayerHit`, `OnPlayerShootdown`, `OnPlayerRebirth`, `OnPlayerSpell`, `OnItemGet`, `OnItemCollect`,
`OnItemCancel`.

## Render objects

All derive from `DanmakufuObject`. Create them with `new` (no separate "register" step).

### `DanmakufuObject` (common to all)

| Member | Description |
| --- | --- |
| `Vector3 Position` | `System.Numerics.Vector3`; assign the whole value |
| `Vector3 Angle`, `float AngleX`, `AngleY`, `AngleZ` | Rotation in degrees |
| `Vector3 Scale` | Default (1, 1, 1) |
| `Rgb Color` | `new Rgb(r, g, b)`, default white |
| `int Alpha` | 0-255, default 255 |
| `BlendMode BlendMode` | `None`, `Alpha` (default), `AddRgb`, `AddArgb`, `Multiply`, `Subtract`, `Shadow`, `InvDestRgb`, `AlphaInv` |
| `RenderLayer Layer`, `int SubLayer` | Where it is drawn: [layers and sub-layers](concepts.md#layers-and-sub-layers) |
| `bool Visible` | |
| `bool ZWrite`, `bool ZTest`, `CullMode CullingMode` | 3D depth and culling (`None`, `Clockwise`, `CounterClockwise`) |
| `DanmakufuObject? RelativeObject` | Compose this object's transform under another's every frame (null detaches) |
| `void SetTexture(string path)` | A file path, or a render target name. No effect on `Mesh` and `Text` |
| `void SetShader(string path)`, `ResetShader()` | A custom GLSL program (not the old HLSL) |
| `void Delete()` | |

### Sprites and primitives

| Type | Specific members |
| --- | --- |
| `Sprite2D` | `RectF SourceRect`, `RectF DestRect`, `SetDestCenter()` (centres the destination on the object, sized like the source) |
| `Sprite3D` | The same, plus `bool Billboard` and `SetSourceDestRect(RectF)` |
| `SpriteList2D` | `SourceRect`, `DestRect`, `SetDestCenter()`, `AddVertex()` (bakes the current Position/AngleZ/Scale as the next quad), `ClearVertexCount()`, `CloseVertex()` |
| `Primitive2D`, `Primitive3D` | `PrimitiveType PrimitiveType` (`LineList`, `LineStrip`, `TriangleList`, `TriangleStrip`), `int VertexCount`, `SetVertexPosition(i, x, y, z)`, `SetVertexUV(i, u, v)` (0-1), `SetVertexUVT(i, u, v)` (pixels of the texture), `SetVertexColor(i, r, g, b)`, `SetVertexAlpha(i, a)` |
| `ParticleList2D`, `ParticleList3D` | `SourceRect`, `DestRect`, `ClearInstance()`, `AddInstance(Rgba color, Vector4 posExtra, Vector4 scaleExtra, Vector4 angleExtra)` (the W component is a free per-instance value for custom shaders) |
| `Mesh` | `bool Load(string path)` (glTF, fbx, obj ... through Assimp; not `.mqo`). The model brings its own textures |
| `Trajectory3D` | `float AlphaVariation` (0 uniform, 1 tail fades out), `int ComplementCount` (smoothing points), `SetInitialLine(Vector3, Vector3)` |

`RectF(x, y, width, height)` is the rectangle type; `RectF.FromLTRB(l, t, r, b)` builds one from the old form. `Rgb(r, g, b)`
and `Rgba(r, g, b, a)` are byte colours.

### `Text`

A laid-out, cached text object. `Content` is the string.

| Group | Members |
| --- | --- |
| Text | `string Content`, `int TotalWidth`, `int TotalHeight` (measured after layout) |
| Font | `FontSize` (20), `FontBold`, `FontItalic`, `FontUnderline`, `FontColorTop`, `FontColorBottom` (`Rgb`) |
| Border | `FontBorderType` (`None`, `Full`, `Shadow`), `FontBorderWidth`, `FontBorderColor` |
| Layout | `MaxWidth`, `MaxHeight`, `LinePitch`, `SidePitch`, `FixedWidth`, `HorizontalAlignment` (`Left`, `Right`, `Center`), `VerticalAlignment` (`Top`, `Bottom`, `Center`) |
| Other | `VertexColor` (`Rgba`), `PermitCamera`, `SyntacticAnalysis` (the `[r]`, `[font ..]`, `[ruby ..]` markup) |

## Camera, fog and render-to-texture

`Camera` (static) is the 3D camera that world-layer 3D objects are seen through. It orbits `Focus` at `Radius`:
`Vector3 Focus`, `float Radius`, `float ElevationAngle`, `float AzimuthAngle` (degrees), and `Set(focus, radius, elevation,
azimuth)`. The stage puts it back to the defaults when it ends.

`Fog.Set(float start, float end, byte r, byte g, byte b)` fades 3D objects to a colour between two distances;
`Fog.Disable()`.

`RenderTexture` (static) draws parts of the scene into named textures and hides sub-layers. Targets are textures the size of
the render area; the three reserved ones are free to use. Requests are carried out at the end of the frame, in order, before
the layers are drawn.

| Member | Description |
| --- | --- |
| `string Reserved(int index)` | Name of reserved target 0-2; pass to `SetTexture` like a file path |
| `Render(string target, RenderLayer layer, int subMin, int subMax, bool clear = true)` | Draws a range of sub-layers into a target, hidden ones included |
| `RenderObject(string target, DanmakufuObject obj, bool clear = false)` | Draws one object into a target, in screen coordinates, even if hidden |
| `SetSubLayersVisible(RenderLayer layer, int subMin, int subMax, bool visible)` | Hides or shows sub-layers on screen (they can still be drawn into textures) |
| `ClearHiddenSubLayers()` | Everything visible again |

`managed/Scripts/Samples/SampleE.cs` (a motion blur and a distortion) shows the whole pattern.

## Sound

`Sound.PlayBgm`, `PlaySe` and `Stop` play files fire-and-forget; `Sound.Create` gives you an object to control.

| Member | Description |
| --- | --- |
| `static bool PlayBgm(string path, float loopStart = 0, float loopEnd = 0)` | Plays in the BGM division, looping between the two times in seconds (0 = end of file) |
| `static bool PlaySe(string path)` | Plays once in the SE division |
| `static void Stop(string path, int fadeMs = 0)`, `StopAll(int fadeMs = 0)` | |
| `static bool Preload(string path)`, `Unload(string path)` | Load ahead of time / release |
| `static float GetDivisionVolume(SoundDivision)`, `SetDivisionVolume(SoundDivision, float)` | Master volume per division (`Bgm`, `Se`, `Voice`) |
| `static Sound? Create(string path, SoundDivision division = Se)` | A controllable sound; null if the file is missing |
| `Play()`, `Pause()`, `Stop(int fadeMs = 0)`, `Dispose()` | `Dispose` releases it |
| `bool IsPlaying`, `IsPaused`, `bool Loop`, `float Volume`, `Pan` (-1 to 1), `Pitch` (1 = normal), `SoundDivision Division` | |
| `SetLoopTime(start, end)`, `SetLoopSamples(start, end)`, `Seek(seconds)`, `SeekSamples(samples)`, `Fade(ratePerSecond)` | |
| `PositionSeconds`, `PositionSamples`, `LengthSeconds`, `LengthSamples`, `Format`, `Channels`, `SampleRate`, `BytesPerSample` | |

Volumes are ratios (1 = full), not percentages.

## `CommonData`

Static. Values are numbers (any numeric type, stored as `double`), `bool`, `string` or `object[]` of those; anything else throws.
The area defaults to `"default"`.

| Member | Description |
| --- | --- |
| `Set(string key, object value, string area = "default")` | |
| `T Get<T>(string key, T fallback, string area = "default")` | The fallback if missing or of another type; a number converts to `int`, `float`, `long` |
| `bool Contains(key, area)`, `bool Remove(key, area)`, `ContainsArea(area)` | |
| `Keys(area)`, `AreaNames` | |
| `ClearArea(area)`, `ClearAll()` | |
| `Save(string path, string area)`, `bool Load(string path, string area)` | The file format is the engine's own |

## Replays and packages

The keys of every stage are recorded into a `StageReplay` when you pass one to `StartStage` (see
[Concepts](concepts.md#replays-and-determinism)).

| Type | Members |
| --- | --- |
| `StageReplay` | `Seed`, `Keys`, `Score`, `Frames`, `IsRecorded` |
| `ReplayFile` | `UserName`, `PlayerName`, `Comment`, `Date`, `TotalScore`, `Stages` (a list of `StageReplay`), `Index`, `Path`, `Save(path)`, `static ReplayFile? Load(path)` |
| `ReplayStore(string name)` | Replay slots 1-99 under `replay/`: `PathOf(index)`, `Load(index)`, `LoadAll()`, `Save(file, index)` |
| `ReplayScenes.Select(store, background, result)`, `ReplayScenes.Save(store, background, file)` | The replay-select and replay-save screens, as routines to `yield return` |

`TextMenu(string[] labels, float x, float y, float pitch = 32)` (with `Update()` returning the picked index or -1, and
`Delete()`) and `DirectionPad` (`Update()` returning `(X, Y)` with hold-repeat) are the pieces the bundled package's menus
are made of; `TextMenu.MakeText(content, x, y, size)` makes a styled `Text`. `managed/Scripts/ExRumia/ExRumiaPackage.cs` is a
complete package.

## Helpers and constants

| Name | What |
| --- | --- |
| `DS.*` | 250 default shot graphics |
| `DefaultEffects.ExplosionA(x, y, dAlpha, dScale)` | A growing, fading flash; run it with `AddTask` |
| `IceMountainBackground.Run()` | The default IceMountain background as a task (the framework starts it for scripts that ask for it) |
| `Deg` | Degree versions of `Sin`, `Cos`, `Tan`, `Asin`, `Acos`, `Atan2` |
| `Rgb`, `Rgba`, `RectF` | Value types for colours and rectangles |
| `ScriptCatalog` | What the select screen uses to read `[Script]` metadata from a DLL (you will not call it) |
