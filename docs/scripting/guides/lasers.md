---
id: DOC-038
title: "Fire lasers"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [fire-bullets.md]
related: [fire-bullets.md, hit-areas.md]
---

<!-- page: DOC-038 -->
# Fire lasers

**Goal:** fire the three kinds of laser, and change where they hurt.

**You need** to know how to [fire bullets](fire-bullets.md). Lasers are not fired with `Shot.Fire`: each kind has a call of its own. They are shots all the
same and count toward the cap of 10000. At the cap these calls return null / nil, so check for it.

```text
  Straight laser               Loose laser                    Curved laser

  base o====================   base o . . . =====> head       node 0 (C#) / 1 (Luau): head
       |<----- length ---->|               |length|                   o--o--o
  fixed line; a thin warning   leaves the base and flies on               \
  line during the delay                                                    o--o--o  tail
                                                              one node for each frame it moved
```

## Straight laser with a warning line

A straight laser stays where it is. During its delay it is a thin line that does not hurt; then it widens.

1. Create it with a delay long enough to be seen.
2. Give it a delete frame, or delete it yourself. With 0 it stays until something deletes it.

C#:

```csharp
// from the boss straight down: 500 long, 24 wide, warning for 60 frames, gone after 180
Shot? beam = Shot.CreateStraightLaser(Boss.X, Boss.Y, 90, length: 500, width: 24, deleteFrame: 180, DS.BEAM_RED, delay: 60);
```

Luau (`x, y, angle, length, width, deleteFrame, graphic, delay`):

```lua
-- from the boss straight down: 500 long, 24 wide, warning for 60 frames, gone after 180
local beam = Shot.createStraightLaser(boss.x, boss.y, 90, 500, 24, 180, DS.BEAM_RED, 60)
```

To turn it, set its angle every frame. `ConfigureLaser` takes the length, both widths and the angle together:

```csharp
for (int i = 0; i < 120 && laser is { IsDeleted: false }; i++)
{
    laser.ConfigureLaser(500, 24, 12, 90 + i * 0.5);   // drawn 24 wide, hurts 12 wide
    yield return Wait.Frame;
}
```

```lua
for i = 0, 119 do
  if laser.isDeleted then break end
  laser:configureLaser(500, 24, 12, 90 + i * 0.5)   -- drawn 24 wide, hurts 12 wide
  yield()
end
```

- To keep it a thin line until you say so, set `LaserExpand` / `laserExpand` to false, and to true when it should fire.
- `SetLaserSource(false)` / `setLaserSource(false)` hides the round bullet at its base. `SetLaserEnd(true)` / `setLaserEnd(true)` adds one at the far end.

## Loose laser

A loose laser grows out of a point, then flies on as a bar.

```csharp
Shot? bar = Shot.CreateLooseLaser(Boss.X, Boss.Y, speed: 4, angleDegrees: 90, length: 80, width: 12, DS.BEAM_BLUE, delay: 10);
```

```lua
-- x, y, speed, angle, length, width, graphic, delay
local bar = Shot.createLooseLaser(192, 60, 4, 90, 80, 12, DS.BEAM_BLUE, 10)
```

It moves like a bullet: you can give it a motion with `Move` / `move`.

## Curved laser

A curved laser is the trail of a moving head. Make it, then steer the head. The body follows the path the head took.

```csharp
Shot? snake = Shot.CreateCurveLaser(Boss.X, Boss.Y, speed: 3, angleDegrees: 90, length: 60, width: 16, DS.BEAM_GREEN, delay: 10);
snake?.Move(Motion.Accel(speed: 3, angle: 90, spin: 2).After(45, Motion.Change(spin: -2)));   // an S
```

```lua
-- x, y, speed, angle, length, width, graphic, delay
local snake = Shot.createCurveLaser(192, 60, 3, 90, 60, 16, DS.BEAM_GREEN, 10)
if snake then
  snake:move(Motion.accel{ speed = 3, angle = 90, spin = 2 }:after(45, Motion.change{ spin = -2 }))   -- an S
end
```

**The length of a curved laser is a number of nodes**, one for each frame, not pixels. At speed 3, 60 nodes are about 180 pixels.

For rings of lasers, use a [pattern shot](pattern-shots.md#fire-lasers-from-a-pattern). For hundreds of steered ones, use a
[bullet program](../bullet-programs.md) with `bullet_type laser;`.

## Change a laser's hit area

- **Make it narrower or wider:** the hit width of `ConfigureLaser`, as above.
- **Replace it:** the calls for a shot's [own hit area](hit-areas.md#replace-a-shots-hit-area) work on lasers too. They replace the line or the path. Offsets
  count from the base of a straight laser, and from the head of the other two.

```csharp
laser.SetHitCircle(8, 0, 0);   // only the base (straight) or the head (loose, curved) hurts
```

```lua
laser:setHitCircle(8)   -- only the base (straight) or the head (loose, curved) hurts
```

> **A laser that is deleted reports several `ShotDeleted` events**, one for each spot along it where an item may appear. Do not count lasers by counting
> these events. `SetItemDistance(d)` / `laser.itemDistance = d` sets how far apart the spots are.

## Steer curve laser nodes

You can read and move every node. In C# they count **from 0** at the head, in Luau **from 1**.

> **A node number holds only for the frame you read it in.** The laser gains a node at the head every frame, so everything moves up by one. Read the nodes
> again each frame.

This makes a laser swell and thin out along its body:

```csharp
while (!laser.IsDeleted)
{
    for (int i = 0; i < laser.NodeCount; i++)
        laser.SetNodeWidthScale(i, 1 + 0.5f * MathDeg.Sin(laser.ExistFrame * 6 + i * 20));
    yield return Wait.Frame;
}
```

```lua
while not laser.isDeleted do
  for i = 1, laser:nodeCount() do
    laser:setNodeWidthScale(i, 1 + 0.5 * Deg.sin(laser.existFrame * 6 + i * 20))
  end
  yield()
end
```

This turns every fifth node into a bullet and deletes the laser:

```csharp
LaserNode[] nodes = laser.Nodes();
for (int i = 0; i < nodes.Length; i += 5)
    Shot.FireOne(nodes[i].X, nodes[i].Y, DS.BALL_S_RED, Motion.Linear(2, nodes[i].Angle + 90));
laser.Delete();
```

```lua
for i, node in ipairs(laser:nodes()) do
  if i % 5 == 1 then
    Shot.fireOne(node.x, node.y, { style = DS.BALL_S_RED, motion = Motion.linear{ speed = 2, angle = node.angle + 90 } })
  end
end
laser:delete()
```

The node calls cost one engine call each. Moving every node of many lasers every frame is work for a program.
