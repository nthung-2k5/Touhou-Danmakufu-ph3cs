---
id: DOC-046
title: "Find out why a script fails"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/tasks-and-frames.md]
related: [../csharp/debugging.md, ../reference/configuration-tool.md, ../csharp/build-checks.md]
---

<!-- page: DOC-046 -->
# Find out why a script fails

**Goal:** find the line that went wrong, or the reason why a script does not even start.

**You need** a script that does not do what it should, and [the idea of tasks](../concepts/tasks-and-frames.md).

> **An error ends its task, not the game.** If an attack stops halfway and everything else goes on, look for an error first. An error in a listener ends
> that call only.

## Read the on-screen panel

For **C# scripts and bullet programs**, a panel headed `SCRIPT ERROR` appears at the top.

1. Read what was running, and the error under it.
2. Go to the file and line it names. For C# that needs the `.pdb` file beside the DLL; a normal build puts it there.
3. A number such as `(x120)` says how often the same error came.

The panel keeps the newest three errors. It goes away 15 seconds after the last one, but stays if the stage ended or never started.

**Errors in Luau scripts are not on the panel.** They are in the log only.

<!-- TODO(visual): screenshot of the error panel, with a C# exception and a repeat count. -->

## Find the full trace in the log

The log is the console window that opens with the engine.

- **Luau:** look for `Task threw:`. The file and line follow, with the calls that led there.
- **C#:** the first time, the whole stack trace is logged. An error that keeps coming is then only noted at the 10th, 100th and 1000th time, and so on, so scroll
  up to the first.
- What you print goes there too: `Console.WriteLine` in C#, `print` and `warn` in Luau.

A Luau task that is stopped for using too much time has an endless loop without a wait, or does too much in one frame. The limit is
[`scripting.instructionBudget`](../reference/th-dnh-def.md).

## Turn on the log file

1. Open the [configuration tool](../reference/configuration-tool.md) that comes with the engine.
2. Turn on *Save LogWindow logs to file*.
3. Start the engine again. The log is now also written to `th_dnh_ph3cs.log` beside the executable.

Send this file along when you ask someone for help. It can contain folder names of your computer.

## A script that is not listed

Go through these in order:

1. **Is it in the right folder?** The list shows what is under `script/`. A C# script has to be built, and its DLL has to be there.
2. **Does it have a title?** `--@title` in Luau, `Title` in C#. Without one it is not listed.
3. **Is it hidden?** Take out `--@hidden true` or `Hidden = true`.
4. **Are the `--@` lines right?** They have to be at the top of the file. An unknown or wrong value is named in the log
   ([Script files](../luau/script-files.md)).
5. **Is it a player?** Players are not in the script list but in the player list. A script that names its `players` offers only those.
6. **Is it C#, and this engine was built without .NET?** Then no C# script is listed at all.

## A script that is refused

The script is listed, but does not start. The reason is in the log, and for C# on the panel:

| What it says, or what you see | Reason | What to do |
| --- | --- | --- |
| `it was built for version ... of the scripting API` | the DLL and the engine do not fit | build it again with this engine's packages ([Build a C# project](../csharp/project-setup.md)) |
| a syntax error with a line number | the Luau file does not compile | correct that line |
| `module '...' not found` | `require` has no such file | check the name; `./` is the running script's folder ([Modules](../luau/modules.md)) |
| `requires itself (a cycle)` | two modules require each other | move what both need into a third |
| nothing, and the stage starts without the attack | `Initialize` / `initialize` failed | see its error in the log |

To stop a C# script at a line and look at its values, see [Debug a C# script](../csharp/debugging.md).
