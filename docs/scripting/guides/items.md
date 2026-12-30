---
id: DOC-044
title: "Drop and collect items"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [events.md]
related: [../reference/shot-item-sheets.md, ../reference/stage-events.md]
---

<!-- page: DOC-044 -->
# Drop and collect items

**Goal:** drop items, pull them to the player, and give the player what they are worth.

**You need** to know how to [react to stage events](events.md).

```mermaid
stateDiagram-v2
  [*] --> Falling: dropped
  Falling --> Flying: collected (item line, item scope, a call)
  Flying --> Falling: cancelled
  Falling --> Taken: the player touches it
  Flying --> Taken: reaches the player
  Falling --> Gone: leaves the screen
  Taken --> [*]: ItemGet
  Gone --> [*]
```

## Drop a built-in item

```csharp
Item.CreateA1(ItemType.PowerSmall, enemy.X, enemy.Y, score: 10);
Item.CreateA1(ItemType.OneUp, enemy.X, enemy.Y, score: 0);
```

```lua
Item.create(Enums.ItemType.PowerSmall, enemy.x, enemy.y, 10)
Item.create(Enums.ItemType.OneUp, enemy.x, enemy.y, 0)
```

> **The engine only adds the score.** What else an item does is up to you: an extra life gives no life until a listener says so. See
> [React when an item is collected](#react-when-an-item-is-collected).

- At the cap of 10000 items, the call returns null / nil.
- For a number that floats up and fades, use `Item.CreateScore(1000, x, y)` / `Item.createScoreText(1000, x, y)`.
- A single item can be scaled, turned, coloured and given a shader like any other object. To change how every item of a kind looks and what it
  is worth, [write its block in a sheet of your own](../reference/shot-item-sheets.md#built-in-items).
- Shots cleared "into items" leave bonus items, which are worth score. See [Choose what cleared shots leave](#choose-what-cleared-shots-leave).

## Make a custom item

1. Load a sheet with the pictures, once: [Load an item sheet](#load-an-item-sheet).
2. Create the item with a picture number of that sheet:

```csharp
Item? leaf = Item.CreateCustomA1(1, enemy.X, enemy.Y, score: 500);
leaf?.SetScale(1.5f);
leaf?.SetAngleZ(15);

// first flies to a point, then falls
Item.CreateCustomA2(1, enemy.X, enemy.Y, destX: enemy.X + 40, destY: enemy.Y - 60, score: 500);
```

```lua
local leaf = Item.createUser(1, enemy.x, enemy.y, 500)
if leaf then leaf.hitRadius = 32 end      -- easier to pick up (16 by default)

-- first flies to a point, then falls
Item.createUser(1, enemy.x, enemy.y, 500, enemy.x + 40, enemy.y - 60)
```

An item is a stage object: it can also be moved with `Move` / `move`, own tasks, and be deleted.

## Choose what cleared shots leave

1. Describe the item in your sheet. `bonus_score` is its worth: here 500, and 2 more for each graze so far.

```text
ItemData {
    id = 5
    rect = (32, 0, 48, 16)
    start_move = TO_PLAYER        // flies to the player at once
    on_player_down = award        // not lost when the player is hit
    get_event = false             // no ItemGet: a bomb can leave thousands
    bonus_score = (500, 2)
}
```

2. Load the sheet and name the item, in `Initialize` / `initialize`:

```csharp
Item.LoadItemData(ScriptDirectory + "items.txt");
Stage.SetBonusItem(5);
```

```lua
Item.loadData(script.directory() .. "items.txt")
Stage.setBonusItem(5)
```

- It lasts until the stage ends. `Stage.SetBonusItem(ItemType.Bonus)` / `Stage.setBonusItem(Enums.ItemType.Bonus)` goes back to the engine's own.
- For no items at all, call `Stage.SetDefaultBonusItems(false)` / `Stage.setDefaultBonusItems(false)`.
- An id that no loaded sheet has is an error.

## Collect items automatically

An item can fly to the player for four reasons:

| Reason | How you use it |
| --- | --- |
| the player is high enough | `player.ItemCollectLine = 128;` / `player.itemCollectLine = 128`: items fly in while the player is at that height or above |
| the item is close | `player.SetItemPickupRadius(40);` / `player.itemScope = 40` (24 by default) |
| everything is collected | `Item.CollectAll();` / `Item.collectAll()` |
| everything in a circle is collected | `Item.CollectInCircle(x, y, 100);` / `Item.collectInCircle(x, y, 100)` |

To make every item fly to the player when a boss is down:

```csharp
yield return Boss.Defeated;
Item.CollectAll();
```

```lua
Flow.await(boss.defeated)
Item.collectAll()
```

- To exclude an item, say which reasons count for it: `item.SetAutoCollect(ItemAutoCollect.None)` / `item.autoCollect = Enums.ItemAutoCollect.None`. The
  player then has to touch it.
- `Item.CancelCollect()` / `Item.cancelCollect()` lets the flying items fall again.
- `item.Collect()` / `item:collect()` gives one item to the player where it is.

## React when an item is collected

Connect to `ItemGet`. It says which item and what type:

```csharp
Events.ItemGet.Connect(e =>
{
    if (Player.Current is not { } p) return;
    switch (e.Type)
    {
        case ItemType.OneUp: p.Life += 1; break;
        case ItemType.Spell: p.Spell += 1; break;
        case ItemType.PowerSmall: p.Power = Math.Min(p.Power + 0.05, 4); break;
        case ItemType.PointSmall: Stage.AddPoint(1); break;
        case ItemType.User when e.Item.ImageId == 1: Stage.AddScore(5000); break;   // a custom item, by its picture
    }
});
```

```lua
local Type = Enums.ItemType
Events.itemGet:connect(function(item, kind)
  local p = Player.current()
  if kind == Type.OneUp then p.life += 1
  elseif kind == Type.Spell then p.spell += 1
  elseif kind == Type.PowerSmall then p.power = math.min(p.power + 0.05, 4)
  elseif kind == Type.PointSmall then Stage.addPoint(1)
  elseif kind == Type.User and item.imageId == 1 then Stage.addScore(5000)   -- a custom item, by its picture
  end
end)
```

Connect in the player script if every stage should treat items the same way, or in the stage if only that stage does. If both do, the player gets it twice.

`ItemCollect` comes when an item starts to fly, `ItemCancel` when it stops flying. The engine's own bonus items raise no `ItemGet`; their
score is added all the same.

## Load an item sheet

The pictures of custom items come from an [item sheet](../reference/shot-item-sheets.md#itemdata-keys), a text file beside your script:

```text
#UserItemData
item_image = "./items.png"

ItemData {
    id = 1
    type = 1
    rect = (0, 0, 32, 32)
}
```

```csharp
if (!Item.LoadItemData(ScriptDirectory + "items.txt")) Console.Error.WriteLine("items.txt could not be read");
```

```lua
if not Item.loadData(script.directory() .. "items.txt") then warn("items.txt could not be read") end
```

Load it in `Initialize` / `initialize`, before the first item is made.
