---
id: DOC-071
title: "Run and update the tests"
type: how-to
track: none
audience: engine-contributor
build_scope: developer
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [../concepts/determinism.md]
---

<!-- page: DOC-071 -->
# Run and update the tests

> **Developer scope.** Tests are for people who work on the engine. Nothing of them is in a shipped game.

**Goal:** run the tests, add one, and handle a replay test that reports a change.

**You need** a build that works ([Building](https://github.com/nthung-2k5/Touhou-Danmakufu-ph3cs#building)). Replace `mingw-debug` below with your preset.

| Tests | Need |
| --- | --- |
| native unit tests, `interop_bindings`, `luau_types` | nothing more; CI runs these |
| replay and stage tests (CTest label `gpu`) | a window with OpenGL 4.6, and the `game-assets/` folder |
| managed tests | the .NET 11 SDK |

## Run the tests CI runs

```powershell
cmake --build --preset mingw-debug
```

```powershell
ctest --preset mingw-debug
```

To run only a few unit tests, start the test program with a filter:

```powershell
build/mingw-debug/tests/DnhTests.exe -tc="path:*"
```

## Run the tests that need a window

```powershell
ctest --test-dir build/mingw-debug -L gpu --output-on-failure
```

One of them by name: `-R replay_regression`. A window opens and the stage runs as fast as it can.

> **CI does not run the `gpu` tests**, because its machines have no OpenGL. Run them yourself before you push a change to gameplay, drawing or the script libraries.

> **Without `game-assets/` these tests skip themselves.** CTest then says *Skipped*, not *Failed*. Check for that before you believe a green result.

| Test | What it checks |
| --- | --- |
| `replay_regression`, `replay_spell` | the ExRumia stage plays a recorded replay to exactly the known report; the second with a player who cannot be hit, up to the first spell card |
| `replay_regression_dotnet`, `replay_spell_dotnet` | the same with the C# scripts; only in a build with .NET |
| `collision_shapes`, `collision_hits`, `fire_check`, `program_check`, `..._check` | small stages that check one part each |
| `sample_smoke` | every sample runs for a while without a script error |

## Run the .NET tests

```powershell
dotnet test extras/dotnet/tests/Danmakufu.Host.Tests
```

```powershell
dotnet test extras/dotnet/tests/Danmakufu.Analyzers.Tests
```

The first covers tasks, scripts, replays and common data, and fails if the C# reference pages are out of date. The second compiles small scripts to check the
[build checks](../csharp/build-checks.md).

## Add a native test

For code that needs no window: the libraries under `src/`, and the pure parts of the engine.

1. Add a `TEST_CASE` to the file in `tests/native/` that fits. The library is [doctest](https://github.com/doctest/doctest).

    ```cpp
    TEST_CASE("path: file name is the part after the last separator") {
      CHECK(Path::fileName("a/b/c.txt") == "c.txt");
    }
    ```

2. For a new file, add it to the list of `DnhTests` in `tests/CMakeLists.txt`.
3. Build and run.

Start the name with the part it tests, so that a filter finds it.

## Add a stage check

For behaviour that shows only in a running stage. The check is a small Luau stage that tests itself.

1. Write `tests/stages/scene/MyCheck.lua`. It prints a line for each check, then a summary, and closes:

    ```text
    --@kind stage
    --@title My check

    local passed, failed = 0, 0
    local function check(name, got, want)
      if got == want then passed += 1 else failed += 1 end
      print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
    end

    return {
      mainLoop = function()
        check("two and two", 2 + 2, 4)
        print(string.format("SHAPES %d passed, %d failed", passed, failed))
        script.close()
      end,
    }
    ```

2. Register it in `tests/CMakeLists.txt`, beside the others:

    ```cmake
    dnh_add_stage_test(my_check FOLDER scene STAGE MyCheck.lua FRAMES 300)
    ```

3. Configure again, build, and run it with `ctest --test-dir build/mingw-debug -R my_check --output-on-failure`.

- **The summary line must read `SHAPES <n> passed, 0 failed`.** The test looks for these words.
- `FRAMES` only stops a stage that hangs. Close the stage as soon as it is done.
- The files beside the script are copied along: `.lua`, `.txt`, `.png`, `.bullet`, `.wav`, `.obj`, `.mtl`, `.glb`.
- A script error fails the test, even if all checks passed.

## Read a changed replay report

A failed replay test says *The replay no longer plays back as it did* and names two files: the expected report, and that of this run.

1. Compare the two. Each has a sample every 60 frames, with score, graze, shots and the player's place. **The first sample that differs tells you when** the stages
   went apart: within the 60 frames before it.
2. Ask whether you meant to change gameplay.
    - **No:** you have found a bug. Things that should not matter do: the order of objects, a random number drawn once more, a float computed in another way.
    - **Yes:** copy the new report over the expected one, and say in the commit why it changed.
3. If the build has .NET, run the C# test as well. **Both languages must give the same report.** They share the expected file.

Only the hash differs, but no number in the samples? Then a frame between two samples differs, or a part of a pixel. Look at the first sample whose `hash` changed.

What a stage may do and still play back: [Determinism and replays](../concepts/determinism.md). The fields: [Replay test
report](file-formats.md#replay-test-report).
