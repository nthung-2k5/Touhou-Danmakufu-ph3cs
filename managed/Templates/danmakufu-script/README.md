# MyScript

A C# script for the ph3cs engine. It builds into the engine folder given to `dotnet new --engine` (`EngineDir` in `MyScript.csproj`; override:
`dotnet build -p:EngineDir=...`). The engine must have
been built with `-DDNH_ENABLE_DOTNET=ON`, so that `managed/Danmakufu.Host.dll` exists there.

```
dotnet build          # writes MyScript.dll + MyScript.pdb to <engine>/script/MyScript/
```

Start the engine, open the script select screen: **MyScript** is listed. Edit, `dotnet build` again while its stage runs, and the stage
restarts with the new code (or press F5 / Backspace in the stage). The DLL is loaded from memory, so the build never hits a locked file.

## Editors

The reference to `Danmakufu.Host.dll` comes with its XML documentation (`managed/Danmakufu.Host.xml`): both editors show it as tooltips
and in completion. Unions such as `Yield` are a C# 15 feature, so use an editor version that supports it (recent C# Dev Kit / Rider);
an older one may underline `Yield` although the build is fine.

### Visual Studio Code

Open this folder (the C# Dev Kit finds `MyScript.slnx`). With the C# Dev Kit (or the C# extension):

- `Ctrl+Shift+B` builds (task **build**).
- Task **run engine** builds and starts the engine.
- To debug: start the engine, then run the launch configuration **Attach to engine**. Breakpoints in your script bind because the
  `.pdb` is loaded along with the DLL. Use the Debug build (the default).

### JetBrains Rider

Open `MyScript.csproj`. The launch profile **Danmakufu engine** (`Properties/launchSettings.json`) starts the engine: choose it in the
run configurations and **Run**. To debug, **Run | Attach to Process...** and pick `th_dnh_ph3sx.exe` (select the .NET Core / CoreCLR
debugger when asked); breakpoints in your script bind through the `.pdb`.

### Command line

`dotnet build` is all it takes; start `th_dnh_ph3sx` from the engine folder.

## What is where

| File | What |
| --- | --- |
| `Single.cs` / `Plural.cs` / `Stage.cs` / `Package.cs` / `Player.cs` | the script (only the kind you asked for exists) |
| `MyScript.csproj` | references the engine's `Danmakufu.Host.dll` and builds into its `script/` folder |
| `MyScript.slnx` | a solution with the project, for editors that want one (Rider, C# Dev Kit); `dotnet build` works on it or on the project |
| `assets/` | your pictures, sounds and data: the build copies them next to the DLL in `script/MyScript/`, without the `assets/` part; load them with `ScriptDirectory + "x.png"` (see `assets/README.md`) |
| `.editorconfig` | style; a forgotten case in a `switch` over a union is an error |
| `.vscode/`, `Properties/launchSettings.json` | VS Code and Rider settings |

Tasks are iterator methods returning `IEnumerable<Yield>`: `yield return Wait.Frame;`, `Wait.Frames(60)`, `Wait.Until(() => ...)`,
or another routine. See the engine's `docs/scripting/dotnet.md`.
