# Getting started

## What you need

- The engine: a build of this repository (`bin_th_dnh/`, see the [README](../../README.md#building)) or a game folder made
  from one. It contains `th_dnh_ph3sx` and `Danmakufu.Host.dll`.
- The .NET 10 SDK, to build your script. (Running the engine needs only the .NET 10 runtime, or none if the folder has a
  bundled runtime - see the README.)
- Optionally the template below. It is only a convenience; a script project is an ordinary class library.

## Create a script project

Install the template once, then create a project:

```
dotnet new install managed/Templates/danmakufu-script
dotnet new danmakufu-script -n MyAttack --kind single --engine <path to the engine folder>
cd MyAttack
dotnet build
```

| Option | Values | Meaning |
| --- | --- | --- |
| `-n` | a name | Project, namespace and the folder under `script/` the DLL is built into |
| `--kind` | `single` (default), `stage` | A boss attack (`BossStep`) or a stage timeline (`DanmakufuScript`) |
| `--engine` | a folder (default `../bin_th_dnh`) | Where `th_dnh_ph3sx` and `Danmakufu.Host.dll` are |

The generated project has one source file and a `.csproj`. The `.csproj` does two things worth knowing about:

- It references `<engine>/Danmakufu.Host.dll` with `<Private>false</Private>`: the engine already has that DLL loaded and
  every script has to share that copy, so it must not be copied next to yours. `Danmakufu.Host.xml` beside it gives your
  editor the documentation.
- It writes the build output to `<engine>/script/<name>/`, which is where the script-select screen looks. Override the engine
  folder at build time with `dotnet build -p:EngineDir=<path>`.

Without the template, create a `net10.0` class library, reference `Danmakufu.Host.dll` the same way and build it into a
folder under `<engine>/script/`.

## Run it

Start the engine and choose a script category from the title menu (all scripts, Single, Plural, Stage, Package, directories
or Player). The list shows each script's title (`[Script(Title = ...)]`). Picking a script and choosing Play goes on to
the player-select screen for a Single, Plural or Stage script; picking a Package script starts it directly, because a
package brings its own title screen and chooses its own player. Scripts of type `Player` appear on the player-select screen.

The engine finds scripts by reading the DLLs under `script/` (subfolders included). It reads the `[Script]` attributes from
the file's metadata and does not run anything to do so, which is why every attribute argument has to be a constant.

Put the assets your script loads (images, sounds, models) in the same folder as the DLL and load them with
`ScriptDirectory + "name.png"`. See [Concepts: paths](concepts.md#paths-and-assets).

## Edit, build, see

Script DLLs are loaded from a copy of their bytes, so you can rebuild while a stage is running:

- About a second after the DLL stops changing, the running stage restarts on the new build. The player DLL is watched too.
- **F5** (or **Backspace**) restarts the stage by hand. **R** goes back to the select screen.
- If the old build is still alive ten seconds after it ended - something holds a reference to one of its types, such as a
  static field, a thread or an event handler - the log says so.

A reload is a restart, not a patch of the running script: the stage begins again from frame 0 with the new code.

## Debugging aids

| What | How |
| --- | --- |
| Output | `Console.Error.WriteLine(...)` and `Console.WriteLine(...)` go to the console the engine was started from. The engine logs script load failures and task exceptions there too. |
| Hands-off testing | Set `DNH_INVINCIBLE=1` before starting the engine and the default player is never hit. |
| Short boss fights | Set `DNH_BOSS_LIFE=0.02` and every boss gets 2 % of the life it asks for. |
| Exceptions | A task that throws is logged with its stack trace and ends; the other tasks go on. An exception in `Initialize` stops the script from starting. An event handler that throws is logged and the stage goes on. |

## Handing a script to someone else

Give them the folder from `script/` (DLL, `.pdb` if you like, assets). The engine and `Danmakufu.Host.dll` have no stable
version number yet: a script built against one build of the engine is only known to work with that build, so rebuild when the
engine changes.
