# Luau API reference

<!-- Written by tools/gen_bindings.py from the typed stubs in game/types/std - do not edit by hand; edit the stubs. -->

The standard library, `require("@std/<module>")`, as the editor sees it: a page per module. The engine's own globals (`task`, `script`,
`fs`, `io`, `yield`, ...) need no `require`: they are in [Luau globals](globals.md).

| Module | What it is |
| --- | --- |
| [actions](actions.md) | Input actions: what the player does (shot, bomb, focus, move), by name instead of by key. |
| [assetload](assetload.md) | A file being loaded in the background: what Texture.loadAsync, Sound.preloadAsync and Objects.Mesh.preloadAsync return. |
| [bossscene](bossscene.md) | ObjEnemyBossScene and the boss steps it plays. |
| [bulletspec](bulletspec.md) | (internal) Turns a bullet description into the flat array the engine reads. |
| [camera](camera.md) | The 3D camera that 3D objects of the world layer are seen through: it orbits a focus point at a radius. |
| [class](class.md) | Classes with properties, for the standard library and for scripts that want the same style. |
| [collider](collider.md) | Hit shapes to attach to an enemy or the player (enemy:collider{...}, player:collider{...}). |
| [color](color.md) | Colours as the old language handled them: packed ARGB integers (0xAARRGGBB), and conversions between RGB, HSV and the packed form. |
| [commondata](commondata.md) | Common data: named values that outlive a script and are seen by every script of the run - a package hands the difficulty and the score to its stages, a stage tells the next one what the player did (the old SetCommonData / GetAreaCommonData family). |
| [deg](deg.md) | The old script language works in degrees; these mirror its sin/cos/tan/atan2 so ported scripts keep their maths. |
| [ds](ds.md) | The default shot graphics of script/default_system/Default_ShotData.toml: the DS_* constants of Default_ShotConst.txt without the prefix (DS.BALL_S_RED). |
| [ease](ease.md) | Easing curves: functions of a fraction t (0 at the start, 1 at the end) that bend it, so that a change speeds up, slows down, overshoots or bounces. |
| [effects](effects.md) | The effects stage scripts commonly use (a port of script/default_system/Default_Effect.txt). |
| [enemy](enemy.md) | An enemy, created and driven by the stage. |
| [enums](enums.md) | The numbers the engine's interface uses, by name. |
| [events](events.md) | The stage's events as signals (@std/signal): connect to them, or wait for them with Flow.await, from any script, the player or a boss step (the old language's @Event). |
| [flow](flow.md) | Waiting for things, inside a task: a number of frames, another task, a signal, a condition, or the first or all of several. |
| [framework_state](framework_state.md) | What the stage framework keeps for the length of a stage: how often the player was shot down or bombed (the boss scene's capture rules), and the running player script. |
| [geometry](geometry.md) | Do two shapes overlap? The tests of the old language's IsIntersected_&lt;shape>_&lt;shape> functions, with the same arguments in the same order: a point is x, y; a circle x, y, radius; an ellipse x, y, radiusX, radiusY; a line x1, y1, x2, y2, width (a width of 1 or less is a plain segment); a regular polygon x, y, radius, sides, angle (degrees: where the first corner is); a polygon is a list of corners, each {x, y} or {x = x, y = y}. |
| [hud](hud.md) | The heads-up display of a package: one HUD that stays on screen while the package swaps stages. |
| [icemountain](icemountain.md) | The default ice-mountain background of the stage framework. |
| [input](input.md) | The keyboard, the mouse and the virtual keys behind them (GetKeyState, GetMouseX ..., AddVirtualKey, SetSkipModeKey). |
| [item](item.md) | Items: what the player picks up - power, points, extra lives, bombs, and items of a script's own. |
| [layers](layers.md) | Named draw layers: where an object is drawn, by name. |
| [material](material.md) | Materials (Godot's ShaderMaterial): a shader with values of its own. |
| [mathx](mathx.md) | The maths of the old script language that Luau's own math library does not have: angle helpers, distances, rotations, easing and interpolation, a few special functions and a random generator that replays do not depend on. |
| [matrix](matrix.md) | 4x4 matrices as the old language had them (Direct3D's): a list of 16 numbers, row by row, used with row vectors (v * M), so the translation is in the last row. |
| [motion](motion.md) | How a bullet moves, as a value: built once, fired as often as you like (Shot.fire, obj:emit). |
| [objects](objects.md) | Render objects: what a script draws with (the old ObjSprite2D, ObjPrim2D/3D, ObjMesh ...). |
| [path](path.md) | Paths as strings: joining, taking apart, tidying, and finding what is in a folder (GetFileDirectory, GetFileName, GetFileNameWithoutExtension, GetFileExtension, GetFilePathList, GetDirectoryList, IsFileExists, IsDirectoryExists ...). |
| [patternshot](patternshot.md) | A pattern shot generator (the old ObjPatternShot): configure the pattern once, then fire it as often as you like. |
| [pause](pause.md) | The engine's pause screen: the stage area dims and a menu offers to carry on, stop the stage, or start again. |
| [player](player.md) | The stage's one player object, created and driven by the stage: it moves with the arrow keys and slow-move key by itself. |
| [playerparts](playerparts.md) | The parts a player script is configured from, instead of hand-written state machines: the burst shot controller and the movement speeds; bombs are scenes (@std/scene). |
| [program](program.md) | Bullet programs: small programs in their own language that run natively on every bullet they drive. |
| [rect](rect.md) | Rectangles {x, y, width, height} (Types.rect), as the C# RectF has them: ways to make one, its edges, and moving, growing and testing it. |
| [rendertexture](rendertexture.md) | Render-to-texture (the old RenderToTextureA1/B1) and hiding draw layers on screen (SetInvalidRenderPriorityA1). |
| [replayfiles](replayfiles.md) | Replays as objects: what one stage recorded (a stage replay), and a saved or to-be-saved replay of a whole run (a replay file: who played, when, and the stages). |
| [replayscenes](replayscenes.md) | The replay screens: picking a saved replay to watch and saving the run that just ended (choosing a slot, then entering a name). |
| [rng](rng.md) | Random numbers inside a bullet description: each bullet draws its own from the stage's random generator when it is fired. |
| [scene](scene.md) | Scenes: the parts a game is made of (a title screen, a stage, a boss fight), each a function run on tasks of its own, that ends with a result. |
| [script](script.md) | Running scripts from scripts. |
| [shader](shader.md) | Shader programs of a script's own (the old ObjShader_*). |
| [shape](shape.md) | Where the bullets of one fire go: their count and angles (added to the motion's angle), how far from the fire point they start, and `stack` copies of each, each `stackSpeed` faster. |
| [shot](shot.md) | A single bullet, laser or player shot, created and driven by the stage. |
| [signal](signal.md) | Something that happens, that code can react to or wait for (Flow.await(signal) returns the values of its next fire). |
| [sound](sound.md) | Fire-and-forget music and sound effects, and sound objects (the old ObjSound_*) that a script can steer. |
| [spellarea](spellarea.md) | A player bomb's damage area (the old ObjSpell): invisible; hurts the enemies it overlaps and, unless told otherwise, erases the enemy shots there. |
| [stage](stage.md) | Stage-wide queries: the playfield rectangle, the score counters and the replay-safe random generator. |
| [stages](stages.md) | Starting stages from a package script: a package is not a stage itself, it plays stages when it needs them, with the default player and HUD around the stage script. |
| [stgobject](stgobject.md) | Base of everything created inside the stage (shots, enemies, items, the player): a handle into the stage's own object space plus the movement every such object shares - the old ObjMove_* functions. |
| [stgsprite](stgsprite.md) | A stage object drawn as a sprite of its own picture: an enemy or the player (shots and items take theirs from a shot or item sheet). |
| [style](style.md) | How a bullet looks: a graphic of the loaded shot sheet (a DS id) and the frames of its spawn effect. |
| [system](system.md) | The machine the game runs on: the window and the picture, how fast the game is going, and the clock. |
| [textmenu](textmenu.md) | The menus of the engine's own screens: a vertical text menu, and the arrow keys as a cursor. |
| [texture](texture.md) | Textures kept ready: loading a picture before the first sprite that shows it, so that sprite does not stall the frame. |
| [transition](transition.md) | Scene transitions: the picture on screen when the transition is started is kept and drawn over whatever comes next, fading away. |
| [tween](tween.md) | Tweens: a value changes from where it is to a target over a number of frames, along an easing curve (@std/ease). |
| [types](types.md) | Plain value helpers: rectangles, colours and 3D vectors are tables with named fields. |
