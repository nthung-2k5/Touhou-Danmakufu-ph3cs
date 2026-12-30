---
id: DOC-049
title: "Show and animate sprites"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/coordinates.md, ../reference/drawn-objects.md]
related: [../reference/anim-files.md, draw-layers.md]
---

<!-- page: DOC-049 -->
# Show and animate sprites

**Goal:** put a picture on the screen, use a sheet of pictures, and animate your characters.

**You need** the [coordinates](../concepts/coordinates.md) and the list of [what each object has](../reference/drawn-objects.md).

## Show a picture

```csharp
var logo = new Sprite2D { DrawLayer = "effects", Position = new(192, 120) };
logo.SetTexture(ScriptDirectory + "logo.png");
```

```lua
local logo = Objects.Sprite2D.new{ drawLayer = "effects", position = Types.vec2(192, 120) }
logo:setTexture(script.directory() .. "logo.png")
```

The picture's top left corner is at the position. To centre it, see [below](#centre-and-scale-it).

- **Say which layer it belongs to.** Without a name it is drawn with the bullets. See [Put things on the right layer](draw-layers.md).
- **Delete it when you are done:** `logo.Delete()` / `logo:delete()`. A sprite whose variable you lose stays on the screen until the stage ends.
- A big picture makes the game stutter when it is loaded in the middle of play. [Load it before](preload-files.md).

If nothing is seen: is the path right (the log says so if not), is another layer over it, is it `Visible`, and is its alpha above 0?

## Show part of a sheet

Two rectangles decide what is drawn. The **source** is the part of the texture, in its pixels. The **destination** is where that part goes, counted from the
sprite's position.

```text
 texture 256 x 128                     on the screen
 +--------+--------+-------            DestRect (-32, -32, 64, 64)
 |        |########|                       +---------+
 |        |########|                       |#########|
 |        |########|          ----->       |####+####|   + = Position
 +--------+--------+-------                |#########|
 |        |        |                       +---------+
 SourceRect (64, 0, 64, 64)            centred: the position is in the middle
```

```csharp
sprite.SourceRect = new RectF(64, 0, 64, 64);          // left, top, width, height
sprite.DestRect = new RectF(-32, -32, 64, 64);
sprite.SourceRect = RectF.FromLTRB(64, 0, 128, 64);    // the same source, as left, top, right, bottom
```

```lua
sprite.sourceRect = Types.rect(64, 0, 64, 64)          -- left, top, width, height
sprite.destRect = Types.rect(-32, -32, 64, 64)
sprite.sourceRect = Types.rectFromLTRB(64, 0, 128, 64) -- the same source, as left, top, right, bottom
```

Unset, the source is the whole texture, and the destination is as large as the source, to the right and down from the position.

## Centre and scale it

After the texture and the source are set, one call centres the sprite:

```csharp
sprite.SetDestCenter();
sprite.Scale = new(2, 2);
sprite.AngleZ = 45;
```

```lua
sprite:setDestCenter()
sprite.scale = Types.vec2(2, 2)
sprite.angleZ = 45
```

A sprite turns and grows around its position. So centre it first, or it swings around its corner. A negative scale mirrors the picture. For smooth
changes, use a [tween](move-and-tween.md#fade-scale-and-turn).

## Animate an enemy or the player

1. Write an [animation file](../reference/anim-files.md) beside the picture. It holds the frames, the clips, and the rules that pick a clip.
2. Attach it. It brings its texture.
3. From then on only set values that the rules ask for.

```text
# boss.anim
texture boss.png
frame stand   0 0 64 64
frame left    64 0 128 64
frame right   128 0 192 64
frame cast1   0 64 64 128
frame cast2   64 64 128 128
clip  cast    cast1 cast2 rate 6
when casting -> cast
when vx > 0  -> right
when vx < 0  -> left
when speed == 0 -> stand
```

```csharp
Boss.Animate(ScriptDirectory + "boss.anim");
Boss.Anim.Set("casting", true);
yield return Wait.Frames(60);
Boss.Anim.Set("casting", false);
```

```lua
boss:animate(script.directory() .. "boss.anim")
boss.anim.casting = true
task.wait(60)
boss.anim.casting = false
```

The boss leans left and right by itself, because `vx` comes from its movement.

> **Only enemies and the player can take an animation file.** A sprite you make yourself cannot. For that one, change the source rectangle in a task:

```csharp
private IEnumerable<Yield> Flicker(Sprite2D flame)
{
    for (int i = 0; ; i = (i + 1) % 4)
    {
        flame.SourceRect = new RectF(i * 32, 0, 32, 32);
        yield return Wait.Frames(6);
    }
}
```

```lua
local function flicker(flame)
  local i = 0
  while true do
    flame.sourceRect = Types.rect(i * 32, 0, 32, 32)
    i = (i + 1) % 4
    task.wait(6)
  end
end
```

Start it as a task of the sprite, so that it ends with it: `AddTask(Flicker(flame), owner: flame);` / `flame:spawn(flicker, flame)`.

## Draw many copies

Hundreds of sprites cost a call each for every change. If they share a picture, draw them as one object.

**A particle list** draws the same picture many times. Add every copy again each frame, because the list forgets them after drawing:

```csharp
var snow = new ParticleList2D
{
    DrawLayer = "effects",
    SourceRect = new RectF(0, 0, 16, 16),
    DestRect = new RectF(-8, -8, 16, 16),       // set both rectangles, or nothing is seen
};
snow.SetTexture(ScriptDirectory + "snow.png");
for (int frame = 0; ; frame++)
{
    for (int i = 0; i < 200; i++)
        snow.AddInstance(Rgba.White, new(i * 37 % 384, (frame + i * 53) % 448, 0, 0), new(1, 1, 1, 0), new(0, 0, 0, 0));
    yield return Wait.Frame;
}
```

```lua
local snow = Objects.ParticleList2D.new{
  drawLayer = "effects",
  sourceRect = Types.rect(0, 0, 16, 16),
  destRect = Types.rect(-8, -8, 16, 16),        -- set both rectangles, or nothing is seen
}
snow:setTexture(script.directory() .. "snow.png")
local frame = 0
while true do
  for i = 1, 200 do
    snow:addInstance(Types.vec3(i * 37 % 384, (frame + i * 53) % 448, 0))
  end
  frame += 1
  yield()
end
```

**A sprite list** can show another part of the texture for each copy. Set the list up like a sprite, call `AddVertex()` / `addVertex()`, change it, and so
on. The copies stay until you clear them:

```csharp
var digits = new SpriteList2D { DrawLayer = "hud", AutoClearVertices = false };
digits.SetTexture(ScriptDirectory + "digits.png");
string score = "12345";
for (int i = 0; i < score.Length; i++)
{
    digits.SourceRect = new RectF((score[i] - '0') * 16, 0, 16, 24);
    digits.DestRect = new RectF(0, 0, 16, 24);
    digits.Position = new(20 + i * 16, 10);
    digits.AddVertex();
}
```

```lua
local digits = Objects.SpriteList2D.new{ drawLayer = "hud" }
digits:setTexture(script.directory() .. "digits.png")
local score = "12345"
for i = 1, #score do
  local digit = tonumber(string.sub(score, i, i)) or 0
  digits.sourceRect = Types.rect(digit * 16, 0, 16, 24)
  digits.destRect = Types.rect(0, 0, 16, 24)
  digits.position = Types.vec2(20 + i * 16, 10)
  digits:addVertex()
end
```

Call `ClearVertexCount()` / `clearVertexCount()` before you fill it again.

For anything that moves like a bullet, use bullets: they are faster than both ([Bullet programs](../bullet-programs.md)).
