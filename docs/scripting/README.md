# Scripting documentation

Scripts for this engine are written in C#, compiled to a DLL and loaded by the engine at run time. The documentation is split
by what you are trying to do:

| Page | Read it when |
| --- | --- |
| [Getting started](getting-started.md) | you want a script running: project template, build, run, hot reload, debugging aids |
| [Concepts](concepts.md) | you want to understand how a script runs: kinds of script, the frame loop, tasks, coordinates, drawing order, objects, events, replays |
| [API reference](api-reference.md) | you know what you want to do and need the class or method for it |
| [Porting from Danmakufu (.dnh)](porting-from-dnh.md) | you have a script in the old language and want to bring it over |

The API reference lists what is there. The same text is also in `Danmakufu.Host.xml`, which sits beside `Danmakufu.Host.dll`
and shows up as tooltips in your editor.

## A script in thirty seconds

```csharp
using Danmakufu.Host;

namespace MyScript;

[Script(ScriptType.Single, Title = "Ring", Text = "A ring of shots every 40 frames")]
public sealed class Ring : BossStep
{
    public override double Life => 300;

    public override void Initialize() => Boss.MoveTo(Stage.FrameWidth / 2, 90, 60);

    public override IEnumerable<object?> MainLoop()
    {
        yield return Frames(60);

        while (Boss.Life > 0)
        {
            for (int i = 0; i < 12; i++)
                Shot.CreateA1(Boss.X, Boss.Y, 2.5f, i * 30, DS.BALL_M_RED, 15);

            for (int frame = 0; frame < 40 && Boss.Life > 0; frame++)
            {
                Boss.SetIntersectionCircleToShot(Boss.X, Boss.Y, 32);
                Boss.SetIntersectionCircleToPlayer(Boss.X, Boss.Y, 24);
                yield return null;
            }
        }

        Boss.Delete();
        CloseScript();
    }
}
```

## Where things are

- `managed/Danmakufu.Host/` is the API you compile against (`Danmakufu.Host.dll`).
- `managed/Scripts/` holds working scripts to read: `Samples` (the ph3sx sample scripts A01-A03, B01-B04, E01-E02),
  `ExRumia` (a normal attack, a spell card, a plural script, a stage and a package with title, replay and end screens) and
  `DefaultPlayer` (a complete player script).
- `managed/Templates/danmakufu-script` is the `dotnet new` template.

## What is and is not there

The engine runs the stage (shots, enemies, items, player, collision, replays), draws render objects (sprites, primitives,
particle lists, meshes, text), plays sound and keeps shared data. The old script language, its built-in functions and its
`#include` files are gone. The API covers what the bundled sample scripts, the ExRumia package and the default player need,
which is most of what everyday scripts use but not the whole old function list. The
[porting guide](porting-from-dnh.md) has the full coverage table and says what to do about each gap.
