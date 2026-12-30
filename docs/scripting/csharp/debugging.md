---
id: DOC-035
title: "Debug a C# script"
type: how-to
track: none
audience: gameplay-programmer
build_scope: tooling
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [project-setup.md]
related: [../guides/script-errors.md]
---

<!-- page: DOC-035 -->
# Debug a C# script

> **Tooling only.** Nothing on this page is part of a shipped game: the debugger, the `.pdb` files and the editor settings stay on your machine.

**Goal:** stop at a breakpoint in your script while the engine runs it.

**You need** a script project that builds ([Project setup](project-setup.md)) and an engine built with the C# backend.

> **Use the Debug build, and keep the `.pdb` beside the DLL.** `dotnet build` does both unless you ask for something else. The engine loads the `.pdb`
> together with the DLL. Without it there are no breakpoints and no line numbers in error messages.

<!-- TODO(visual): screenshot of a breakpoint hit in a script (VS Code, with the variables pane open). -->

## VS Code

You need the C# Dev Kit or the C# extension. The project template brings the tasks and the launch configuration.

1. Open the project's folder.
2. Run the task **run engine** (**Terminal > Run Task**). It builds the project and starts the engine on `bin/Debug`.
3. In **Run and Debug**, start **Attach to engine**.
4. Set a breakpoint in your script and play it.

`Ctrl+Shift+B` builds without starting anything. If the stage is running, it restarts with the new code, and the debugger stays attached.

A project without the template's `.vscode` folder needs this configuration in `.vscode/launch.json`:

```json
{
  "version": "0.2.0",
  "configurations": [
    {
      "name": "Attach to engine",
      "type": "coreclr",
      "request": "attach",
      "processName": "th_dnh_ph3sx.exe"
    }
  ]
}
```

On Linux and macOS the process has no `.exe`: write `"processName": "th_dnh_ph3sx"`.

## Rider

1. Open the project's `.slnx` file.
2. Run the launch profile **Danmakufu engine**. It does what `dotnet run` does.
3. Choose **Run > Attach to Process** and pick `th_dnh_ph3sx.exe`. If Rider offers a choice of debuggers, take the .NET (CoreCLR) one.
4. Set a breakpoint and play the script.

## Command line

`dotnet run` builds and starts the engine. The .NET diagnostic tools attach to it as to any .NET process:

```powershell
dotnet-trace ps
```

```powershell
dotnet-dump collect --process-id 1234
```

Use the process number that the first command printed. `dotnet-trace` and `dotnet-dump` are separate tools, installed with
`dotnet tool install --global`.

To follow a script without a debugger, write to the log with `Console.WriteLine`. It goes to the console window, never onto the game screen.

## When breakpoints do not bind

Check these in order:

1. **Is the engine running your build?** The engine lists the folder it was given. A copy that you deployed earlier under `script/` is another script.
2. **Is the `.pdb` beside the DLL?** Look in `bin/Debug`. If you copied only the DLL somewhere, copy the `.pdb` as well.
3. **Is it a Debug build?** In a Release build, code moves and lines disappear.
4. **Did the debugger attach to .NET?** Attaching a native debugger works too, but it cannot see script code. Choose CoreCLR.
5. **Has the script been loaded yet?** The engine loads a script when it is played, not when it is listed. A breakpoint stays hollow until then.

If the editor underlines `Yield` while `dotnet build` succeeds, the editor is too old for C# 15 unions. Update it.

> **Assumption.** The template's settings are checked to generate and build. The attach steps depend on the editor's version and were not run on every
> editor.

See also [Find out why a script fails](../guides/script-errors.md).
