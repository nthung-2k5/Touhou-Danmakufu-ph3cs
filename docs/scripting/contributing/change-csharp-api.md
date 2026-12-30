---
id: DOC-082
title: "Change the C# scripting API"
type: how-to
track: none
audience: engine-contributor
build_scope: developer
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../csharp/hosting.md]
related: [../csharp/project-settings.md, write-docs.md]
---

<!-- page: DOC-082 -->
# Change the C# scripting API

> **Developer scope.** For changes to `Danmakufu.Host`, which every C# script is compiled against.

**Goal:** change the API so that old scripts either go on working or are refused with a clear message.

**You need** the .NET 11 SDK, and a build with `DNH_ENABLE_DOTNET=ON`.

## Find your way around extras/dotnet/

Open `extras/dotnet/Danmakufu.slnx`.

| Folder | What is there |
| --- | --- |
| `src/Danmakufu.Host` | the API, the task scheduler, the stage framework |
| `tests/Danmakufu.Host.Tests` | its tests |
| `src/Danmakufu.Sdk` | the project SDK that a script names |
| `src/Danmakufu.Analyzers`, `.CodeFixes`, `tests/Danmakufu.Analyzers.Tests` | the [build checks](../csharp/build-checks.md) and the `Assets` generator; they are shipped inside the `Danmakufu.Host` package |
| `src/Danmakufu.ApiReference` | writes the reference pages |
| `data/templates/danmakufu-script` | the `dotnet new` template |
| `examples` | HelloSprite, ExRumia, the default player |

The scripts in the repository refer to `Danmakufu.Host` as a project, with `<Private>false</Private>`, so that no copy lands beside them. Leave it so: [a second
copy](../csharp/hosting.md#one-load-context-per-script) breaks the script.

## Change the API and its comments

1. Make the change. Keep it alike in Luau, unless the language gives a reason not to.
2. Write or correct the comment. Scripters see it as a tooltip, and it becomes the reference.

> **A public member without a comment fails the build** (CS1591), and so does a `cref` that leads nowhere (CS1574).

What a comment says: what it does, units and ranges, what happens with a deleted object or a missing file, and the name of the old function if there is one. If something
must not be called from everywhere, say so in `<remarks>`.

If you add a case to a union such as `Yield`, the build fails at every `switch` that has to deal with it. That is intended.

## Raise the API version

The version is in `extras/dotnet/Danmakufu.Version.props`. It is the version of the API, not of the engine:

| Change | Raise | Then |
| --- | --- | --- |
| something new; old scripts still compile and run | the minor version | old scripts run; new ones are refused by older engines |
| something removed, renamed, or with another meaning | **the major version** | all older scripts are refused until they are built again |
| only code or comments inside | nothing | |

> **A break needs a new major version.** With the old number the engine would accept the script, which then fails in the middle of a stage with a missing method.

The change of the namespace on 2026-12-30 was an exception: it kept 1.0.0, because the engine was not stable yet. The script catalog recognises such a script instead.

1. Change `DanmakufuApiVersion`.
2. Change the same number in the template: `extras/dotnet/data/templates/danmakufu-script`, the `Sdk` attribute of its `.csproj`. A test compares the two.

Raise it even while you only try things out with packages. NuGet keeps each version it has seen. A project would go on building against the old API under the
same number.

## Regenerate the reference pages

```powershell
dotnet run --project extras/dotnet/src/Danmakufu.ApiReference
```

Commit the pages with the change. `Danmakufu.Host.Tests` fails if they are out of date.

## Test against a template project

The tests of the repository use the project, not the package. So also try it as a scripter would:

1. Run the tests:

    ```powershell
    dotnet test extras/dotnet/tests/Danmakufu.Host.Tests
    ```

    ```powershell
    dotnet test extras/dotnet/tests/Danmakufu.Analyzers.Tests
    ```

2. Make the packages, and install the template: [Add the package source](../csharp/project-setup.md#add-the-package-source) describes the commands.
3. Make a new project from the template, use what you changed, and start it with `dotnet run`.
4. Break compatibility on purpose once: start a script that was built with the old version. The engine must run it or refuse it as the table above says.
5. Run the C# replay tests: `ctest --test-dir build/mingw-debug -R dotnet`.
