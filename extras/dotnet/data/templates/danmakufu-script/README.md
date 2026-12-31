# MyScript

A C# script for the ph3cs engine, built with the `Danmakufu.Sdk` project SDK (see `MyScript.csproj`).

```
dotnet build                          # writes MyScript.dll + MyScript.pdb (and your assets) to bin/Debug/
dotnet run                            # builds, then starts the engine on MyScript.dll
dotnet build -t:DanmakufuDeploy       # copies the script into <engine>/script/MyScript/
```

**Building needs no engine.** The project compiles against the `Danmakufu.Host` package, the scripting API; nothing of it is copied
next to your DLL, because the engine runs every script against its own copy. The engine refuses a script built against a newer API
than it has, with a message that says so.

**Running needs one.** `dotnet run`, and `DanmakufuDeploy`, look for it in this order:

1. `DanmakufuEngineDir` in `MyScript.csproj` (`dotnet new ... --engine` wrote it there), or `-p:DanmakufuEngineDir=...`;
2. the `DANMAKUFU_ENGINE` environment variable (the engine's folder);
3. the engine you started last: an engine that runs C# scripts records where it is each time it starts.

Without any, the build warns (`DMK0001`), and `dotnet run` stops with an error saying what to set.

`dotnet run` runs a package at once. For any other script it opens the engine's script list on `bin/Debug/`; with one script there, its
**Play** menu is already open. When the package ends, or you press R, you are in that list too. Your scripts are listed everywhere else
as well (a player appears in the player select of every C# stage).

Edit, `dotnet build` again while its stage runs, and the stage restarts with the new code (or press F5 / Backspace in the stage). The DLL
is loaded from memory, so the build never hits a locked file.

**Where the packages come from.** A project made with `--engine` has a `nuget.config` that adds the engine's `packages/` folder (its
build puts `Danmakufu.Sdk` and `Danmakufu.Host` there). Without one, add that folder as a package source yourself: they are not on
nuget.org yet ("The local package source" in the engine's docs/scripting/csharp/getting-started.md).

## Editors

`Danmakufu.Host` comes with its XML documentation: both editors show it as tooltips and in completion. Unions such as `Yield` are a C# 15
feature, so use an editor version that supports it (recent C# Dev Kit / Rider); an older one may underline `Yield` although the build
is fine.

### Visual Studio Code

Open this folder (the C# Dev Kit finds `MyScript.slnx`). With the C# Dev Kit (or the C# extension):

- `Ctrl+Shift+B` builds (task **build**).
- Task **run engine** runs `dotnet run`: it builds and starts the engine.
- To debug: start the engine, then run the launch configuration **Attach to engine**. Breakpoints in your script bind because the
  `.pdb` is loaded along with the DLL. Use the Debug build (the default).

### JetBrains Rider

Open `MyScript.csproj`. The launch profile **Danmakufu engine** (`Properties/launchSettings.json`) runs the project, which starts the
engine as `dotnet run` does. To debug, **Run | Attach to Process...** and pick `th_dnh_ph3cs.exe` (select the .NET Core / CoreCLR
debugger when asked); breakpoints in your script bind through the `.pdb`.

## What is where

| File | What |
| --- | --- |
| `Single.cs` / `Plural.cs` / `Stage.cs` / `Package.cs` / `Player.cs` | the script (only the kind you asked for exists) |
| `MyScript.csproj` | the project: `Danmakufu.Sdk`, and where the engine is (`DanmakufuEngineDir`) |
| `nuget.config` | only with `--engine`: the engine's `packages/` folder as a package source |
| `MyScript.slnx` | a solution with the project, for editors that want one (Rider, C# Dev Kit); `dotnet build` works on it or on the project |
| `assets/` | your pictures, sounds and data: the build copies them next to the DLL, without the `assets/` part; load them with `ScriptDirectory + "x.png"` (see `assets/README.md`) |
| `.editorconfig` | style; a forgotten case in a `switch` over a union is an error |
| `.vscode/`, `Properties/launchSettings.json` | VS Code and Rider settings |

Tasks are iterator methods returning `IEnumerable<Yield>`: `yield return Wait.Frame;`, `Wait.Frames(60)`, `Wait.Until(() => ...)`,
or another routine. See the engine's `docs/scripting/csharp/` (start with `getting-started.md`), and
`docs/scripting/csharp/api/README.md` for every type and member.
