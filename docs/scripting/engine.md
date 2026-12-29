# The engine, for both languages

What a script sees of the engine is the same in C# and in Luau: the playfield, the draw layers, the sprite animation files, the
hit areas, the stage events, the replays and the game folder. This page describes them once; where the two languages spell a name
differently, both are given (C# first). The languages themselves are in [Scripting in C#](csharp/getting-started.md) and
[Scripting in Luau](luau/guide.md).

## The playfield and coordinates

The stage frame (`Stage.Frame` / `Stage.frame()`, 384 x 448 pixels by default; `Stage.FrameWidth`, `FrameHeight` /
`Stage.frameWidth()`, `frameHeight()`) has its origin at its top left, with y running down. Angles are **degrees**, 0 pointing
right and increasing clockwise (toward positive y). The engine's API takes degrees everywhere; the languages' own maths does not
(`Math.Sin` and `math.sin` take radians), so use `MathDeg` (C#) or `@std/deg` (Luau) for the old `sin`, `cos` and `atan2`.

Objects in the frame (shots, enemies, the player, items, and render objects on a frame layer) are in frame pixels. The layers of
the `Background` and `Screen` spaces (below) are in screen pixels, 640 x 480 by default; the mouse is in screen pixels too.

## Draw layers

Objects are drawn on **named draw layers**, not by numbers: `new Sprite2D { DrawLayer = "effects" }` /
`Objects.Sprite2D.new { drawLayer = "effects" }`. Each name says which space it is in (`LayerSpace` / a string), whether the 2D
camera moves it, and where it sits among the other names of its space. The spaces are drawn in this order:

- `Background` (`background` in Luau), behind the stage frame, in screen pixels: `backdrop`, `panel`, `panel.text`;
- `Frame` (`frame`), the stage frame, in its own pixels: `background` .. `background.top` (the stage background), `player` and
  `magiccircle`, `enemies` and `items`, `bullets`, `effects`, `effects.top` (all moved by the 2D camera), then `hud`, `hud.top`,
  which stay put;
- `Screen` (`screen`), over everything, in screen pixels: `overlay`, `menu`, `menu.highlight`, `transition`.

Objects on the same name are drawn in the order they were made, unless a script [moves them](#order-within-a-layer); a new object is
drawn with the bullets until it gets a name.

A game adds its own names next to these:

| | C# (`Layers`) | Luau (`@std/layers`) |
| --- | --- | --- |
| a name above another | `Layers.Define("bomb", above: "bullets")` | `Layers.define("bomb", { above = "bullets" })` |
| one the 2D camera leaves alone | `Layers.Define("cutin", below: "hud", camera: false)` | `Layers.define("cutin", { below = "hud", camera = false })` |
| its space and camera flag | `Layers.Describe(name)` | `Layers.describe(name)` |
| the order of two names | `Layers.IsBelow(a, b)` | `Layers.isBelow(a, b)` |

A new name goes right next to the one given: of two put above `bullets`, the later is the lower. There is no limit to run into: a game can
define hundreds, all next to the same name if it likes.

Defining a name again the same way does nothing, so every script that uses a name may define it; another way is an error. A name
cannot be moved or removed while scripts run. The names scripts defined go when the last running script ends, so a restarted or
reloaded stage defines them afresh.

The functions that work on several layers at once take a **range**:

| Range | C# (`LayerRange`) | Luau |
| --- | --- | --- |
| one name | `"bullets"` (a string converts) | `"bullets"` |
| from a name to the top of its space | `LayerRange.Between("player", null)` | `{ from = "player" }` |
| from one name to another | `LayerRange.Between("background", "background.top")` | `{ from = "background", to = "background.top" }` |
| a whole space | `LayerRange.All(LayerSpace.Frame)` | `{ space = "frame" }` |

They are `RenderTexture.Render(target, range)`, `RenderTexture.SetVisible(range, false)` and `RenderTexture.ShowAll()` (Luau:
`render`, `setVisible`, `showAll`). `Stage.SetShotDrawLayers(shots, items)` / `Stage.setShotDrawLayers` moves the shots and items
made from then on to other frame names.

### Order within a layer

| | C# | Luau |
| --- | --- | --- |
| a number, higher in front (0 at first) | `sprite.DrawOrder = 5` | `sprite.drawOrder = 5` |
| in front of everything on its layer | `sprite.BringToFront()` | `sprite:bringToFront()` |
| behind everything on its layer | `sprite.SendToBack()` | `sprite:sendToBack()` |
| just in front of another object | `label.BringInFrontOf(panel)` | `label:bringInFrontOf(panel)` |
| just behind another object | `shadow.SendBehind(panel)` | `shadow:sendBehind(panel)` |

Objects with the same number are drawn in the order they were made. The four calls are done once: an object does not follow the one it
was put next to, and what is made later is in front of both. `BringToFront` and `SendToBack` take the highest or lowest number on the
layer; the other two join the target's layer and its number. No other object's number changes.

This is for the objects a script makes to draw with (sprites, text, meshes ...). Bullets, items, enemies and the player are drawn by
the engine, just in front of the 0s of their layer: a sprite on `bullets` covers the bullets with a number above 0, not with
`BringToFront()` among 0s. To put things between them, use a layer. The order decides only what covers what: objects are updated in
the order they were made, so a replay does not change. 3D objects that test and write depth still hide each other by distance.

## What each kind of object has

Every object a script draws with has the position, angles, scale, colour, alpha, blend mode, layer, order, visibility, shader and
deletion members. The rest is only on the kinds that use it, the same in both languages:

| | which objects | C# | Luau |
| --- | --- | --- | --- |
| a 2D position and scale | the ones drawn flat: `Sprite2D`, `SpriteList2D`, `Primitive2D`, `Text`, `ParticleList2D` | `IObject2D`: `Position`, `Scale` as `Vector2` | `position`, `scale` as `Types.vec2(x, y)` |
| a 3D position and scale | the ones in the 3D scene: `Sprite3D`, `Primitive3D`, `Mesh`, `Trajectory3D`, `ParticleList3D` | `IObject3D`: `Position`, `Scale` as `Vector3` | `position`, `scale` as `Types.vec3(x, y, z)` |
| a texture and its filter | all but `Text` and `Mesh` (a mesh takes its textures from its model file) | `TexturedObject`: `SetTexture`, `SetTextureFilter` | `setTexture`, `setTextureFilter`, `filterMin` ... |
| the rectangles of quads | `Sprite2D`, `Sprite3D`, `SpriteList2D`, `ParticleList2D`, `ParticleList3D` | `QuadObject`: `SourceRect`, `DestRect`, `SetDestCenter`, `SetSourceDestRect` | `sourceRect`, `destRect`, `setDestCenter`, `setSourceDestRect` |
| depth | the ones drawn in 3D: `Sprite3D`, `Primitive3D`, `ParticleList3D`, `Trajectory3D`, `Mesh` | `ZWrite`, `ZTest`, `CullingMode` | `zWrite`, `zTest`, `cullingMode` |

A source rectangle keeps its fractions, in both languages: a background scrolled by moving it half a pixel a frame moves smoothly
instead of a pixel every other frame. With the default linear filter, an edge that falls between two texture pixels shows a blend of
both, so a frame of a sprite sheet with fractional edges can show a faint line of its neighbour; keep sheet frames on whole pixels.

2D objects are drawn flat, without depth, so they have none of the three, and their position and scale have no z: the engine
draws them at z 0 with a z scale of 1 (a Luau table with a `z` still works; the `z` is left out). The one thing a z scale changed
before is a tilted `Primitive2D` (`AngleX`/`AngleY`) whose vertices have a z of their own: scale those z values instead. Of the stage's objects, enemies and the player are drawn from a
picture of their own: they have `SetTexture`, `SetSourceRect`, `SetDestRect`, `SetDestCenter` and the animations below
(`StgSpriteObject` / `@std/stgsprite`); shots and items take theirs from their sheet.

## Primitive vertices

A `Primitive2D` or `Primitive3D` is a shape of vertices the script places itself (up to 65536). Set `VertexCount` / `vertexCount` first;
new vertices are at 0, 0, 0, white and opaque. Then there are three ways at them:

- **one vertex whole**: `prim[i]`, its position, texture coordinates and colour together;
- **one part of every vertex as an array**: `Positions`, `Uvs`, `Colors` (and `Normals` on a `Primitive3D`), each as long as the vertex
  count, read and written one element at a time or many in **one engine call** (`Set`, `CopyTo`, `Fill`): the fast way to change a
  whole shape every frame;
- the old per-vertex calls, `SetVertexPosition(i, x, y, z)` and the others, which are still there.

The arrays are views of the engine's vertices, not copies: what is written is drawn on the next frame. Texture coordinates are 0..1
fractions of the texture (`SetVertexUVT` takes pixels). The **index list** (`Indices` / `indices`) is the order the vertices are drawn
in. Unset, they are drawn as they are numbered; set, one vertex can be shared, so a square is 4 vertices and 6 indices instead of 6
vertices. An index that is not a vertex is an error, and making the vertex count smaller than a list needs drops the list.

```csharp
var quad = new Primitive2D { VertexCount = 4 };            // corners: top-left, top-right, bottom-left, bottom-right
quad.Positions.Set([new(0, 0, 0), new(64, 0, 0), new(0, 64, 0), new(64, 64, 0)]);
quad.Uvs.Set([new(0, 0), new(1, 0), new(0, 1), new(1, 1)]);
quad.Colors.Fill(Rgba.White);
quad.Indices.Set([0, 1, 2, 2, 1, 3]);                      // two triangles sharing an edge
quad[3] = quad[3] with { Color = new Rgba(255, 0, 0, 128) };
```

```lua
local quad = Objects.Primitive2D.new { vertexCount = 4 }
quad.positions:set({ Types.vec3(0, 0), Types.vec3(64, 0), Types.vec3(0, 64), Types.vec3(64, 64) })
quad.uvs:set({ Types.uv(0, 0), Types.uv(1, 0), Types.uv(0, 1), Types.uv(1, 1) })
quad.colors:fill(Types.rgba(255))
quad.indices:set({ 1, 2, 3, 3, 2, 4 })
quad[4] = { color = Types.rgba(255, 0, 0, 128) }           -- sets only the parts given
```

The two languages count differently, each as its own lists do: **C# from 0, Luau from 1**, vertex numbers in an index list included
(`quad.positions[1]` is C#'s `quad.Positions[0]`). Luau's old `setVertexPosition(index, ...)` and `getVertex(index)` keep counting from 0,
as they always have. In C# a vertex is a `PrimitiveVertex` (change one part with `with`, as above: `quad[3].Color = ...` cannot compile,
because `quad[3]` is a copy); in Luau a table `{position, uv, color}`. Reading past the last vertex is an error in both, where the old
calls ignore it.

## Sprite animations

A sprite's poses are an asset: a text file of frames, clips and rules. Attach one to an enemy or the player (it also sets the
texture); from then on the script only sets values, and the stage shows the right frame by itself. Sprites a script makes
(`Sprite2D`) cannot take one: the stage only animates its own objects.

| | C# | Luau |
| --- | --- | --- |
| attach | `Boss.Animate(ScriptDirectory + "ExRumia.anim")` | `boss:animate(script.directory() .. "ExRumia.anim")` |
| set a value | `Boss.Anim.Set("concentrate", true)`, `Boss.Anim["phase"] = 2` | `boss.anim.concentrate = true`, `boss.anim.phase = 2` |
| which clip shows | `Boss.Anim.IsPlaying("left")` | `boss.anim:isPlaying("left")` |
| stop, leaving the frame as it is | `Boss.StopAnimating()` | `boss:stopAnimating()` |

The file is the same for both languages:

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
  malformed file is refused with its line number (logged), and the call that attaches it returns false.

## Hit areas

Collision shapes are circles, lasers (flat-ended lines), rectangles and capsules. A **rectangle** is given by its centre, width,
height, the angle its width runs along (0 by default) and a corner radius that rounds the corners within that size. A **capsule** is
everything within a radius of a segment. `--show-hitboxes` (or `Stage.setHitboxDisplay(true)` in Luau) draws them all.

| Whose | Circle | Rectangle and capsule | How long they last |
| --- | --- | --- | --- |
| Shot | `SetHitCircle`, `AddHitCircle` / `setHitCircle`, `addHitCircle` | `SetHitRect`, `AddHitRect`, `SetHitCapsule`, `AddHitCapsule` (Luau: the same in camelCase) | until changed |
| Enemy, attached | `enemy.Collider(...)` with `Collider.Circle` / `enemy:collider{...}` with `Collider.circle` | `Collider.Rect`, `Collider.Capsule` / `Collider.rect`, `Collider.capsule` | as long as the enemy |
| Player | `Player.Collider(Collider.Circle(1), graze: 20)` / `player:collider{ hitbox = Collider.circle(1), graze = 20 }` | | as long as the player |
| Bomb (`SpellArea`) | `SetCircle` / `setCircle` | `SetRect`, `SetCapsule` / `setRect`, `setCapsule` | one frame |

- An enemy's shapes are **attached** once and say what each one meets: `hurtbox` the player's shots and bombs, `body` the player,
  `both` either. Each is a shape or a list; offsets are from the enemy. Attaching replaces every shape attached before, so there is
  nothing to register again every frame:
  `Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24))` /
  `boss:collider{ hurtbox = Collider.circle(32), body = Collider.circle(24) }`.
- Enemy shapes move with the enemy but do not turn; attach them again to change or turn one. There are no per-frame shapes.
- A script's own hit areas on a shot are offsets **in stage coordinates** and do not turn with the shot. `Set...` replaces every
  one the script gave before and `Add...` adds one; either way the graphic's own hit areas are no longer used. On a laser they
  replace its line (straight) or its path (loose and curved), and the offsets are from the laser's position: its base for a
  straight laser, its head for a loose or curved one. Each area that touches is a hit of its own.
- A rectangle without a width or a height, or a capsule without a radius, hits nothing.
- Shapes are tested once a frame, so something that moves farther than the two shapes' size in a frame can pass through.

### In a shot sheet

(The rest of the format is in [Shot and item sheets](#shot-and-item-sheets).) Beside `collision = (radius)` or `collision = (radius, x, y)`, a `ShotData` block can have any number of:

```
collision_capsule = (radius, x1, y1, x2, y2)
collision_rect    = (width, height)
collision_rect    = (width, height, x, y, angle, cornerRadius)   // angle and cornerRadius may be left out
```

These **turn with the graphic**. Their coordinates are those of `collision`, as in ph3: from the graphic's centre as it is drawn
in the sheet, **x to its right and y toward its top** (so a blade pointing up reaches toward positive y), and angles (in
degrees) turn from right toward the top. A block that gives any hit area gets no default circle.

## Shot and item sheets

A shot sheet names the graphics of a texture by id, as ph3's do: `Shot.LoadEnemyShotData` / `LoadPlayerShotData` in C#,
`Shot.loadEnemyShotData` / `loadPlayerShotData` in Luau, then a bullet's graphic is one of those ids (the `DS` ids, for the
default sheet). An item sheet does the same for items (`Item.LoadItemData` / `Item.loadData`). The format is ph3's, so a ph3 sheet
loads as it is.

The picture's path is relative to the sheet's folder when it starts with `./` or `../` (ph3 sheets could not start with `../`), and
to the game folder otherwise.

```
#UserShotData

shot_image = "./shots.png"      // the texture, "./" being the sheet's folder; required
delay_id = 1                    // the spawn effect's graphic, for every ShotData below that names none
delay_color = (255, 128, 128)   // its colour

ShotData {
    id = 1
    rect = (0, 0, 16, 16)       // left, top, right, bottom in the texture
    render = ADD
    collision = (3)
}
ShotData {
    id = 2
    AnimationData {             // instead of rect: the frames, in a loop
        animation_data = (4, 16, 0, 32, 16)   // frames shown, then left, top, right, bottom
        animation_data = (4, 32, 0, 48, 16)
    }
    angular_velocity = rand(-3, 3)   // spins, degrees a frame (a fixed number, or rand(min, max) per bullet)
}
```

In a `ShotData` block:

| key | what it is |
| --- | --- |
| `id` | the graphic's id; a block without one is skipped |
| `rect = (left, top, right, bottom)` | its picture in the texture |
| `AnimationData { animation_data = (frames, left, top, right, bottom) ... }` | instead of `rect`: pictures shown in turn, each for that many frames, looping |
| `render` | its blend: `ALPHA` (the default), `ADD` or `ADD_RGB`, `ADD_ARGB`, `MULTIPLY`, `SUBTRACT`, `SHADOW`, `ALPHA_INV` |
| `alpha` | its opacity, 0-255 (255 by default) |
| `delay_id`, `delay_color = (r, g, b)`, `delay_render` | the graphic, colour and blend of its spawn effect (`delay_render` takes the `render` names) |
| `angular_velocity` | how fast the picture spins, in degrees a frame: a number, or `rand(min, max)` for each bullet |
| `fixed_angle` | `true`: the picture keeps its angle instead of facing the way the bullet goes |
| `collision = (radius)` or `(radius, x, y)` | a hit circle; any number of them. With no hit area at all a bullet gets a circle of a third of its picture's smaller side, less 3 |
| `collision_capsule`, `collision_rect` | the engine's other hit shapes ([In a shot sheet](#in-a-shot-sheet)) |
| `name` | a word or a string the engine itself skips: a C# script gets a constant of that name holding the id ([Shot and item sheets](csharp/build-checks.md#shot-and-item-sheets)) |

An item sheet starts with `#UserItemData`, names its texture with `item_image`, and has `ItemData` blocks with `id`, `rect`,
`AnimationData`, `render`, `alpha` and `name` as above, and `out = (left, top, right, bottom)`: the picture shown at the top edge while the
item is above the playfield. An item's type (power, point ...) is not in the sheet: it is what the script made it as.

A sheet that fails to load is logged with the line it stopped at, and the call returns false.

## Stage events

What happens on the stage (the old `@Event`) arrives as **signals**: `Events` in C#, `@std/events` in Luau. Any script, the player
or a boss step connects to the ones it cares about, and a task can wait for the next one.

| C# (`Events.`) | Luau (`Events.`) | Value (C#) / arguments (Luau) | Old event | When |
| --- | --- | --- | --- | --- |
| `ShotDeleted` | `shotDeleted` | `(Shot, Effect, ShotDataId, X, Y)` / `(effect, shotDataId, x, y)` | `EV_DELETE_SHOT_IMMEDIATE`, `_FADE`, `_TO_ITEM` | an enemy shot is removed by the game (not by your own delete); a laser reports several, one for each item spot along it |
| `PlayerShotDeleted` | `playerShotDeleted` | `(Shot, ShotDataId, Hit, X, Y)` / `(shot, shotDataId, hitObject, x, y)` | `EV_DELETE_SHOT_PLAYER` | a shot of the player ends; the hit is the enemy or enemy shot it hit, or null / nil |
| `Graze` | `graze` | `(Shot, X, Y)` / `(shot, x, y)` | `EV_GRAZE` | the player grazes a shot (once per shot) |
| `PlayerHit` | `playerHit` | `StgObject?` / `(hitObject)` | `EV_HIT` | the player is hit and the deathbomb window opens; the value is the shot or enemy that did it, or null / nil if unknown |
| `PlayerShootdown` | `playerShootdown` | none | `EV_PLAYER_SHOOTDOWN` | the window ran out and a life is lost |
| `PlayerRebirth` | `playerRebirth` | none | `EV_PLAYER_REBIRTH` | the player is back in play |
| `PlayerSpell` | `playerSpell` | none | `EV_PLAYER_SPELL` | the player bombs |
| `ItemGet` | `itemGet` | `(Item, Type, X, Y)` / `(item, type, x, y)` | `EV_GET_ITEM` | the player touches an item |
| `ItemCollect` | `itemCollect` | `(Item, Type, CollectType, Parameter)` / the same in camelCase | `EV_COLLECT_ITEM` | an item starts flying to the player |
| `ItemCancel` | `itemCancel` | `(Item, Type, CancelType)` / the same in camelCase | `EV_CANCEL_ITEM` | an item is cancelled |
| `PauseEnter`, `PauseLeave` | (none in Luau) | none | `EV_PAUSE_ENTER`, `EV_PAUSE_LEAVE` | the pause menu comes up, and the player carries on (see [Pausing](csharp/the-stage.md#pausing)) |

- Deleting an object yourself raises no event.
- The engine queues these as things happen, and they are fired at the start of the next frame, before any script task runs. A task
  started by a listener runs at once, up to its first wait, as one any script code starts. So **an object an event names may already
  be deleted**: a shot that hit the player usually is. Check `IsDeleted` / `isDeleted` before relying on one.
- The objects are ordinary `Shot`, `Enemy` and `Item` objects in both languages, and compare equal (`==`) to your own of the same
  object. In Luau each is a new table, so as a table key use `shot.handle`.
- Several events of a kind can come in one frame, and waiting for a signal again and again gives only the first of them. A loop that must
  see them all reads a **stream**: `using var grazes = Events.Graze.Stream();` and `await grazes` (or `yield return
  grazes.Next(result)`) in C#, `local grazes = Events.graze:stream()` and `Flow.await(grazes)` in Luau.
- Every connection is dropped when a stage starts, so connect in `Initialize` / `initialize` (a player, in `Create` / `create()`).
- A listener that throws (errors) is logged, and the others still run.
- The boss events (`EV_START_BOSS_SPELL`, `EV_TIMEOUT`, `EV_GAIN_SPELL`, `EV_END_BOSS_STEP`, the `EV_REQUEST_*` answers) belong to
  a boss step, not to the stage: see [What happens in a boss fight](csharp/the-stage.md#what-happens-in-a-boss-fight) for C# and
  [Scenes](luau/guide.md#scenes) for Luau.
- Signals of your own replace `NotifyEvent` and `EV_USER`: `new Signal<T>()` in C#, `Signal.new()` from `@std/signal` in Luau.

## Fonts and text rendering

Text is rendered through a shared **dynamic glyph atlas** (`GlyphAtlas`, 1024×1024 RGBA8 pages with 1 px padding) and batched into `QuadBatch2D` draw calls (typically one draw call per `Text` object, rather than one texture and draw call per glyph):

- **Monochrome masks + GPU vertex colors**: The atlas caches white+alpha fill and outline masks; top/bottom gradients, border colors, and drop shadows (`TextBorderType.Shadow`) are applied per vertex so changing colors does not duplicate atlas entries. (A text with a border that is faded or not alpha-blended is the exception: each glyph is combined with its border in its colors, so the border does not show through.) `fixedWidth` / `FixedWidth` overrides horizontal glyph advance when `> 0`.
- **Immutable font pool**: Open `SDL::Font` instances are keyed by `(source, size, style, outline)` so SDL_ttf's internal glyph cache is never flushed by mutating a shared handle.
- **Bundled / archived custom fonts**: Load `.ttf`, `.otf`, or `.ttc` files (including from archives) via `Text.LoadFont(path, alias)` (C#) or `Objects.Text.loadFont(path, alias)` (Luau). Loaded fonts are kept in memory, work at any size, and are registered under their sanitized path, all OpenType family names inside the file (every font of a `.ttc`), and the optional `alias`. The regular, bold and italic files of one family add up, so bold text uses the real bold file; giving an alias to a font of another family replaces it. They are forgotten when another game starts.
- **OS fonts, real styles, and fallback**: `FontFamily` / `fontFamily` checks loaded custom fonts first, then OS-installed fonts (preferring real Bold/Italic font files over synthetic styles when installed). Non-default fonts automatically attach the engine's default font as a fallback (`TTF_AddFallbackFont`) so missing CJK/symbol glyphs render instead of tofu.

## Package and stage lifecycle, resource scopes, and transitions

Every script-created render object and sound (sound players, `PlayBgm` / `PlaySe`) belongs to a **`ResourceScope`** (`Package`, `Stage` or `Hud`), tracked automatically by the engine (`ScriptWorld::activeScope()`):

- Objects and sound players created while a **package** script ticks belong to `ResourceScope::Package`.
- Objects and sound players created while a **stage** (`LuauStage` / `StageRun`) initializes or ticks belong to `ResourceScope::Stage`.
- What a package's own HUD makes ([C#](csharp/scripts-and-tasks.md#one-hud-for-every-stage), [Luau](luau/guide.md#one-hud-for-every-stage)) belongs to `ResourceScope::Hud`. It outlasts stages like the package's, and the engine shows, hides and clears it as one.
- When a stage ends and resets (`Stg_ResetStage` / `ScriptWorld::resetStage()`), **only `Stage`-scoped objects, `Stage`-scoped sounds, Frame-space (`RenderLayer::World`) visibility/camera/fog, and the `Background`/`Screen` layers the stage itself hid or showed are reset**. Package UI (such as a `REPLAY` badge or menus), package-owned BGM, and the package's own `Background`/`Screen` layer visibility survive across stages. Only a full `ScriptWorld::reset()` (leaving the package/scene) clears everything.

### Zero-black-frame stage transitions

`FrameRenderer` owns a **freeze-until-ready transition overlay** above all three render layers, independent of `ScriptWorld` objects so stage teardowns cannot delete it:

| | C# | Luau |
| --- | --- | --- |
| Freeze the last rendered frame fullscreen | `Transition.Hold()` | `Transition.hold()` |
| Freeze only the playfield, and leave what is around it live | `Transition.Hold(TransitionArea.Frame)` | `Transition.hold("frame")` |
| Fade the held frame out over `N` frames | `Transition.Release(fadeFrames)` | `Transition.release(fadeFrames)` |
| Cancel any held/fading overlay immediately | `Transition.Clear()` | `Transition.clear()` |
| Atomic stage transition | `StartStage(stage, replay, holdWhenOver: true, transitionFade: 16)` | `Stages.start(path, { replay = r, holdWhenOver = true, transition = { fade = 16 } })` |

When a package starts the next stage with `holdWhenOver` + `transition`/`transitionFade`:

1. The previous stage stays frozen on screen when it ends (`holdWhenOver = true`), so `mLastFrame` is always the stage's real final frame.
2. Starting the next stage calls `Transition.Hold()` **before** closing the previous stage, locking that frame at full opacity across teardown and loading. It covers the whole screen, or only the playfield while the package's own HUD is on screen (`transitionArea` / `transition.area` choose).
3. The engine tears down only `ResourceScope::Stage`, initializes the new stage, and ticks it twice (letting framework setup tasks create the HUD, background, and initial stage objects) before calling `Transition.Release(fadeFrames)` to fade smoothly into the live stage with **zero black frames**.

### Loading a stage's files behind the transition

The held picture is released after the new stage's second tick, whether or not its files are loaded. If a stage needs heavy files, load them in the **package, before the stage starts**, with the picture already held:

```lua
local Flow = require("@std/flow")
local Sound = require("@std/sound")
local Stages = require("@std/stages")
local Texture = require("@std/texture")
local Transition = require("@std/transition")

local here = script.directory()
Transition.hold()                               -- the last frame stays on screen from here on
Flow.all(
  Texture.loadAsync(here .. "stage2/boss.png"),
  Sound.preloadAsync(here .. "stage2/theme.ogg")
)
local run = Stages.start("script/mypackage/Stage2.lua", { holdWhenOver = true, transition = { fade = 16 } })
```

```csharp
// in an async DanmakuTask of the package
Transition.Hold();                              // the last frame stays on screen from here on
await AssetLoad.All(
    Texture.PreloadAsync(ScriptDirectory + "stage2/boss.png"),
    Sound.PreloadAsync(ScriptDirectory + "stage2/theme.ogg"));
StageRun run = StartStage(new Stage2(), holdWhenOver: true, transitionFade: 16);
```

Starting the stage keeps the picture that is already held and fades it out once the stage has something to show. A file that could not be loaded counts as done, so the wait always ends. The loaded files stay in memory when stages end; let go of them with `Texture.unload` / `Sound.unload` (`Texture.Unload` / `Sound.Unload`) when no later stage needs them.

**Don't wait for a load inside the stage.** Its frames go on behind the picture, where the player can already move and be hit, and a load takes a different number of frames each time, so a replay of the stage can drift from its recorded keys. In the package no frame of the stage has passed yet, so its replay is not affected.

## Determinism and replays

A replay stores the seed and the keys pressed, nothing else, so a stage must play out the same every time it is given the same keys:

- Draw random numbers from the stage's seeded generator: `Stage.Rand` / `Stage.RandInt` (C#; `Rng.Range` and `Rng.Angle` in a
  bullet description), `Stage.rand` / `Stage.randInt` (Luau, where `math.random` is removed). `System.Random` in C# is not part of a
  replay.
- Don't read the clock, the keyboard, the mouse or any other outside state to decide what happens in a stage: `Input`'s raw keys
  and mouse, and everything in `GameSystem` / `@std/system`, are **not part of a replay**. Input actions (`Actions`) are, since they
  are the recorded keys. A virtual key of your own is recorded once it is added with `Input.AddReplayTarget` / `Input.addReplayTarget`.
- Where a port of float code must round like it, round to float: C# has `float`, Luau numbers are doubles and have `math.fround(x)`.
- Nothing during the pause menu may change the game: a replay never pauses.

While a replay plays back, a Luau script's own file writes are refused (reads still work).

A replay also notes, per stage, each bullet program its bullets ran (the file and a hash of its compiled code). If a program file
changed since, the replay would drift, so it is refused: the stage does not start, and the reason (program and stage) is logged and
shown. `ReplayStore.CheckPrograms` (C#) or `file:checkPrograms()` (Luau) asks first, for a replay menu to refuse at load.
`--replay-ignore-program-hash` plays such a replay anyway, with a warning that it may drift. Inline programs (`BulletProgram.Source`
/ `Program.source`) can only be checked as bullets are bound to them: a changed one is a warning, not a refusal.

The regression tests play a committed replay of the ExRumia stage in both languages and compare the trace with a golden report:
see [Replays and the regression test](csharp/hosting.md#replays-and-the-regression-test).

## The game folder (`th_dnh.def`)

The folder that holds `th_dnh_ph3sx.exe` is the game folder: `script/` holds the scripts (each in a folder of its own), `script/stdlib`
the Luau library, `data/` the common data files (a folder for each game) and `replay/` the replays. The script-select screen is for trying scripts out:
it leaves out scripts marked hidden and folders with nothing to show. A finished game skips it: put a `th_dnh.def` next to the
executable that names the package script to run.

```toml
[package]
scriptPath = "script/MyGame/MyGame.dll"   # relative to the executable; a package script: a C# .dll or a Luau file with --@kind package

[window]
title = "My Game"
scaling = "bilinear"

[input]
mouseControl = "off"

[scripting]
fileAccess = "sandbox"
```

Every key is optional. The file is TOML; a value that is out of range is clamped, and an unknown name for a choice is logged and the
default used.

| key | default | what it does |
| --- | --- | --- |
| `package.scriptPath` | none | the package script to start, relative to the executable: a C# `.dll` or a Luau file with `--@kind package` |
| `package.typeName` | the first script class | for a C# DLL that holds more than one script: the full name (`Namespace.Class`) of the one to start |
| `package.archives` | none | the `.dat` archives to load, as a list of paths relative to the executable: `["game.dat"]` ([Archives](#archives)) |
| `window.title` | the engine's | the title bar's text (Luau scripts read it back with `System.configWindowTitle`) |
| `window.width`, `window.height` | 640, 480 | the size of the picture the game draws, 150-3840 by 150-2160; the stage frame is laid out inside it |
| `window.sizeList` | the size x1, x1.25, x1.5, x2 | the window sizes the configuration tool offers, as strings: `["640x480", "1280x960"]` |
| `window.scaling` | `"bilinear"` | how the picture is scaled to the window: `nearest`, `bilinear`, `bicubic`, `integer`, `sharp-bilinear`, `lanczos`, `pixel-art` |
| `window.fps` | 60 | updates a second (at least 1) |
| `window.skipRate` | 20 | how many times faster the game runs while the fast-forward key is held, 1-50 |
| `window.showFps` | true | the frame-rate counter in the corner |
| `window.unfocusedProcessing` | false | keep running while another window has the focus (scripts can change it later) |
| `input.mouseControl` | `"off"` | the mouse steers the player in a stage: `off`, `on` or `auto-slow`; the player's own choice in the configuration tool wins |
| `scripting.fileAccess` | `"sandbox"` | what Luau scripts may do on disk: `sandbox`, `game` or `full` ([Files](luau/guide.md#files)) |
| `scripting.memoryLimitMB` | 512 | everything Luau scripts allocate, in MB; 0 is no limit ([Limits](luau/guide.md#limits)) |
| `scripting.instructionBudget` | 20000000 | function calls and loop turns a Luau task may make in one frame before it is stopped; 0 is no limit ([Limits](luau/guide.md#limits)) |

With a `package.scriptPath` the executor starts that package at once, has no title menu and no script-select screen, and ends when the
package script closes. A C# package has to be deployed into the game folder first (`dotnet build -t:DanmakufuDeploy`, see
[Getting started with C#](csharp/getting-started.md#run-build-deploy)).

The `[scripting]` keys `fileAccess`, `memoryLimitMB` and `instructionBudget` are for Luau scripts, which run in a sandbox
([Files](luau/guide.md#files), [Limits](luau/guide.md#limits)). A C# script is ordinary .NET code: it reads and writes files with
`System.IO` like any program, and is not limited.

### Archives

A game's pictures, sounds, fonts, models, shaders, shot sheets, animations and bullet programs can be packed into `.dat` archives with
`FileArchiver`, which is next to the engine. Name the archives in `th_dnh.def`, and scripts load the files by the same paths as before:

```toml
[package]
archives = ["game.dat", "patch.dat"]
```

- **Paths** in an archive start from the folder the archive is in. For an archive next to the executable, open the game folder itself in
  `FileArchiver` and tick the files to pack, so that they keep paths such as `script/MyGame/img/boss.png`.
- **Scripts stay loose files**: C# `.dll` files, Luau files (and the modules they `require`) and `th_dnh.def` are not read from archives.
  Neither are files a script reads itself, with Luau's `fs` and `io` or .NET's `System.IO`.
- **Which file wins**: a loose file over a packed one, and an archive later in the list over an earlier one. So a fixed file can be shipped
  beside the archive or in a second archive.
- **File names** can be in any language, loose or packed, whatever the language of the system (on Windows, from Windows 10 version 1903 on).
- An archive that is missing or damaged is logged, and the game starts without its files.
- The archives are encrypted, but the key is part of the engine: packing keeps players from opening the files by accident, not on purpose.

Neither the engine nor its libraries have a stable version number yet: a script is only known to work with the build it was written
against. C# scripts are checked against the version of the scripting API they were built with ([API versions](csharp/getting-started.md#api-versions)).

## Command line

`th_dnh_ph3sx` with no arguments opens the title menu, or starts the package of `th_dnh.def`. These flags are for development and
testing:

| flag | what it does |
| --- | --- |
| `--script-dir <folder>` | lists the scripts of a folder outside `script/` as if they were in it; any number of times. `dotnet run` passes it ([Getting started with C#](csharp/getting-started.md#run-build-deploy)) |
| `--show-hitboxes` | draws every hit area over every stage (what `Stage.setHitboxDisplay(true)` does for one) |
| `--replay-ignore-program-hash` | plays a replay even when a bullet program it ran has changed since, with a warning ([Determinism and replays](#determinism-and-replays)) |
| `--collision-stats <out.json>` | writes timings and counts of the collision checks, averaged over the stage after its first 60 frames, when the stage ends (`tools/collision_bench.ps1` uses it) |

### Replay tests

`--replay-test` plays the first stage of a replay as fast as the machine allows (the keys held are ignored), writes a report, and exits
when the stage ends.
The regression tests in `tests/replays` run this way.

```
th_dnh_ph3sx --replay-test tests/replays/exrumia_synthetic.rpy --script script/ExRumia/ExRumia.dll --report out.json
```

| flag | what it does |
| --- | --- |
| `--replay-test <file.rpy>` | the replay to play |
| `--script <file>` | the stage script, relative to the executable; required |
| `--type <class>` | for a C# DLL: the full name of the script class (`Namespace.Class`); the first script class if left out or empty |
| `--player <file>`, `--player-type <class>` | the player script, if not the one the stage picks; `--player-type` is its class, for a C# DLL |
| `--report <out.json>` | where the report goes; `replay-report.json` in the working folder by default |
| `--max-frames <n>` | stops after `n` frames; 0 (the default) plays until the stage ends |
| `--invincible` | keeps the player invincible, so a stage plays on past where the replay was hit (scripts see the player as invincible too) |

The report gives the result (how the stage ended), the frames played, the final score and graze, the most shots alive at once, a hash
of the whole run, and every 60 frames a sample of the counters and the player's position with a hash of the stage up to then. Two
runs of the same replay give identical reports, so a changed report means the stage played differently.

## Script errors

An error in a script does not stop the game: the task it was raised in ends (or a listener's call is abandoned), and the other tasks
go on.

- **In the engine log**: every error, with the full stack trace (C#) or traceback (Luau) the first time. A C# error that keeps coming
  is then noted at 10, 100, 1000 ... times. The log is the console window, and also `th_dnh_ph3sx.log` beside the executable when
  *Save LogWindow logs to file* is on in the configuration tool. What a script prints (`Console.WriteLine` / `Console.Error.WriteLine`
  in C#, `print` / `warn` in Luau) goes to the log too, not onto the screen.
- **On screen**, for C# scripts and for bullet programs: a panel at the top shows what was running, the exception, and the file and line
  of your code (for C# the line needs the `.pdb` beside the DLL, which a normal build puts there). The same error again counts up
  (`x120`) instead of adding lines. The panel keeps the newest three, goes away 15 seconds after an error was last seen, and stays up if
  the stage ends or the script never started (a C# script that fails to load, or that was built against an API the engine does not
  have, is reported there).
