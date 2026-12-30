---
id: DOC-043
title: "Set hit areas"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/coordinates.md]
related: [../reference/shot-item-sheets.md, players.md]
---

<!-- page: DOC-043 -->
# Set hit areas

**Goal:** decide where a boss can be hurt, where the player is hit, and where shots and bombs hurt.

**You need** the [playfield and its angles](../concepts/coordinates.md).

```text
  Circle            Rectangle with corner radius      Capsule                     Laser line

    .--.             .------------------.              .--------------.           +----------------+
   ( +  )           (         +          )            ( x1,y1 -- x2,y2 )     base |                | far end
    '--'             '------------------'              '--------------'           +----------------+
  radius             width runs along the angle        radius around a line       flat ends, the hit width
```

## Attach shapes to an enemy

An enemy has no hit areas until you attach them. Attach them **once**; they follow the enemy. Say whom each one meets:

| | Meets |
| --- | --- |
| `hurtbox` | the player's shots and bombs: where the enemy can be hurt |
| `body` | the player: where touching the enemy hurts |
| `both` | either |

```text
        .----------.
      .'            '.       hurtbox, radius 32: shots hit here
     /    .-----.     \
    |    ( body  )     |     body, radius 24: touching this hurts the player
     \    '-----'     /
      '.            .'
        '----------'
```

C#:

```csharp
Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24));

// two wings and a middle: attach the first, then add more
enemy.Collider(both: Collider.Circle(16));
enemy.AddCollider(HitRoute.Hurtbox, Collider.Capsule(-60, 0, 60, 0, radius: 10));
```

Luau (a list attaches several):

```lua
boss:collider{ hurtbox = Collider.circle(32), body = Collider.circle(24) }

-- two wings and a middle
enemy:collider{ both = Collider.circle(16), hurtbox = { Collider.capsule(-60, 0, 60, 0, 10) } }
```

- **Attaching replaces every shape that was there.** To make a boss untouchable for a moment, attach nothing: `Boss.Collider();` / `boss:collider{}`.
- **Enemy shapes do not turn with the enemy.** For a rectangle that turns, attach it again with a new angle.
- Offsets and lengths are in pixels from the enemy's position.

## Give the player a hitbox and graze area

The player's hitbox has to be a circle. The graze area is a ring around it, given as the distance beyond the hitbox:

```csharp
player.Collider(Collider.Circle(1), graze: 20);
```

```lua
player:collider{ hitbox = Collider.circle(1), graze = 20 }
```

Do this in the player script's `Create` / `create` ([Write a player character](players.md)).

## Replace a shot's hit area

A shot gets its hit area from its graphic, in the [shot sheet](../reference/shot-item-sheets.md#collision-keys). Change it there if every shot of that
graphic should have it: areas in a sheet turn with the picture.

For one shot, give it an area of its own:

```csharp
shot.SetHitRect(40, 6);                   // replaces the graphic's areas
shot.AddHitCircle(8, 0, -20);             // and one more, 20 pixels above
```

```lua
shot:setHitRect(40, 6)                    -- replaces the graphic's areas
shot:addHitCircle(8, 0, -20)              -- and one more, 20 pixels above
```

- `Set...` replaces every area a script gave before. `Add...` adds one. Either way the graphic's own areas are no longer used.
- **These areas do not turn with the shot.** Offsets are in stage directions.
- Each area that touches is a hit of its own: a player shot with two areas can hit twice.
- To switch a shot's hits off, set `CollisionEnabled` / `intersectionEnable` to false.
- On a laser they replace its line or path. See [Change a laser's hit area](lasers.md#change-a-lasers-hit-area).

## Make a bomb area

A `SpellArea` hurts enemies and erases enemy shots. It is invisible; draw the bomb's looks yourself.

**Its shape lasts one frame**, so set it again every frame:

```csharp
if (SpellArea.Create() is { } blast)
{
    blast.Damage = 8;                                       // for each frame an enemy is inside
    for (int i = 0; i < 60; i++)
    {
        blast.SetCircle(player.X, player.Y, i * 4);         // playfield coordinates
        yield return Wait.Frame;
    }
    blast.Delete();
}
```

```lua
local SpellArea = require("@std/game/spellarea")
local blast = SpellArea.create()
if blast then
  blast.damage = 8                                          -- for each frame an enemy is inside
  for i = 0, 59 do
    blast:setCircle(player.x, player.y, i * 4)              -- playfield coordinates
    yield()
  end
  blast:delete()
end
```

- `SetRect` and `SetCapsule` make the other shapes.
- `EraseShot = false` / `eraseShot = false` lets enemy shots through.
- An enemy takes the damage times its spell rate: `Boss.SetDamageRate(shot: 1, spell: 0.2)` / `boss:setDamageRate(1, 0.2)`. The rates are factors, 1 for
  full damage.

## Show every hit area

Start the engine with `--show-hitboxes`, or turn the display on while the stage runs:

```powershell
.\th_dnh_ph3cs.exe --show-hitboxes
```

```lua
Stage.setHitboxDisplay(true)
```

C# has no call for it; use the flag.

**If a fast shot passes through something:** shapes are tested once a frame. A shot that flies farther in a frame than both shapes are wide can jump over
one. Use a capsule along its path, or make it slower.

**If a rectangle or capsule never hits:** a rectangle without a width or height, and a capsule without a radius, hit nothing.
