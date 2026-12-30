---
id: DOC-051
title: "Draw text and use your own fonts"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/coordinates.md]
related: [../contributing/rendering.md]
---

<!-- page: DOC-051 -->
# Draw text and use your own fonts

**Goal:** show text in a font of your own, with a border, and build a small menu.

**You need** the [coordinates](../concepts/coordinates.md).

<!-- TODO(visual): screenshot of one line in four looks: plain, a full border with a gradient, a shadow, and a font of its own. -->

## Show text

```csharp
var label = new Text { Content = "Stage 1", DrawLayer = "hud", Position = new(120, 200), FontSize = 32 };
label.Content = "Stage 2";          // change it at any time
```

```lua
local label = Objects.Text.new{ content = "Stage 1", drawLayer = "hud", position = Types.vec2(120, 200), fontSize = 32 }
label.content = "Stage 2"           -- change it at any time
```

The position is the top left corner. To centre a line, give it a width and an alignment, and place that box:

```csharp
label.MaxWidth = 384;
label.HorizontalAlignment = TextAlignment.Center;
label.Position = new(0, 200);
```

```lua
label.maxWidth = 384
label.horizontalAlignment = Enums.TextAlignment.Center
label.position = Types.vec2(0, 200)
```

- `\n` starts a new line. A line longer than `MaxWidth` is wrapped.
- For counters whose digits should not jump, set `FixedWidth` / `fixedWidth` to a number of pixels for each letter.
- Text can hold markup of the original engine. For a text a user typed, turn it off: `SyntacticAnalysis = false` / `syntacticAnalysis = false`.

## Load a font file

Ship the font with your game and give it a short name, once:

```csharp
if (!Text.LoadFont(ScriptDirectory + "MyFont.ttf", alias: "ui")) Console.Error.WriteLine("MyFont.ttf is missing");
var label = new Text { Content = "Spell Card", FontFamily = "ui", FontSize = 24 };
```

```lua
if not Objects.Text.loadFont(script.directory() .. "MyFont.ttf", "ui") then warn("MyFont.ttf is missing") end
local label = Objects.Text.new{ content = "Spell Card", fontFamily = "ui", fontSize = 24 }
```

- `.ttf`, `.otf` and `.ttc` work, from an [archive](../shipping/archives.md) too, and at any size.
- **To use a real bold face, load the bold file as well**, with the same name. Then `FontBold = true` uses it.
- **Loaded fonts are forgotten when another game starts**, not when a stage ends. Load them where your game or package starts.
- Check that the font's licence lets you ship it.

## Use an installed font with a fallback

> **A font that is not found leaves the old one in place.** There is no error. Use the call that tells you.

```csharp
foreach (string family in new[] { "Yu Mincho", "MS Mincho", "Noto Serif CJK JP" })
    if (label.TrySetFontFamily(family)) break;
```

```lua
for _, family in { "Yu Mincho", "MS Mincho", "Noto Serif CJK JP" } do
  if label:trySetFontFamily(family) then break end
end
```

Installed fonts differ from computer to computer. For a look you can count on, ship the file. Letters your font does not have, such as Japanese in a Latin
font, are drawn in the engine's default font.

## Add borders and gradients

**A border needs both a type and a width.** One alone shows nothing:

```csharp
label.FontColorTop = new Rgb(255, 255, 255);
label.FontColorBottom = new Rgb(255, 160, 160);        // a gradient from top to bottom of each letter
label.FontBorderType = TextBorderType.Full;            // or Shadow
label.FontBorderWidth = 2;
label.FontBorderColor = new Rgb(128, 32, 32);
```

```lua
label.fontColorTop = Types.rgb(255, 255, 255)
label.fontColorBottom = Types.rgb(255, 160, 160)       -- a gradient from top to bottom of each letter
label.fontBorderType = Enums.TextBorderType.Full       -- or Shadow
label.fontBorderWidth = 2
label.fontBorderColor = Types.rgb(128, 32, 32)
```

Text can fade, turn and grow like a sprite: `Alpha`, `AngleZ`, `Scale`, and their [tweens](move-and-tween.md). It turns around its middle.

## Build a menu

The menu of the engine's own screens is ready to use. Update it once a frame until something is chosen:

```csharp
var menu = new TextMenu(["Start", "Replay", "Quit"], x: 260, y: 240);
int chosen;
while ((chosen = menu.Update()) < 0) yield return Wait.Frame;      // 0 is the first entry
menu.Delete();
```

```lua
local TextMenu = require("@std/ui/textmenu").TextMenu
local menu = TextMenu.new({ "Start", "Replay", "Quit" }, 260, 240)
local chosen: number?
repeat
  yield()
  chosen = menu:update()                                           -- 1 is the first entry
until chosen
menu:delete()
```

The arrow keys move the choice, and the OK key takes it. Its look is fixed. For your own, keep an index, change it with `DirectionPad`, and colour your
texts by it:

```csharp
string[] names = ["Easy", "Normal", "Hard"];
Text[] rows = [.. names.Select((name, i) => TextMenu.MakeText(name, 260, 200 + i * 40, 24))];
var pad = new DirectionPad();
int selected = 0;
yield return Wait.Frame;                                           // the key that opened the menu must not choose at once
while (!Actions.Ok.IsPressed)
{
    selected = Math.Clamp(selected + pad.Update().Y, 0, rows.Length - 1);
    for (int i = 0; i < rows.Length; i++) rows[i].Alpha = i == selected ? 255 : 96;
    yield return Wait.Frame;
}
foreach (Text row in rows) row.Delete();
```

```lua
local Actions = require("@std/engine/actions")
local Menu = require("@std/ui/textmenu")
local rows = {}
for i, name in { "Easy", "Normal", "Hard" } do rows[i] = Menu.TextMenu.makeText(name, 260, 160 + i * 40, 24) end
local pad = Menu.DirectionPad.new()
local selected = 1
yield()                                                            -- the key that opened the menu must not choose at once
while not Actions.pressed("ok") do
  local _, dy = pad:update()
  selected = math.clamp(selected + dy, 1, #rows)
  for i, row in rows do row.alpha = if i == selected then 255 else 96 end
  yield()
end
for _, row in rows do row:delete() end
```
