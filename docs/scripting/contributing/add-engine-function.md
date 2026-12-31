---
id: DOC-081
title: "Add an engine function for scripts"
type: how-to
track: none
audience: engine-contributor
build_scope: developer
version: "main (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [architecture.md]
related: [change-csharp-api.md, write-docs.md]
---

<!-- page: DOC-081 -->
# Add an engine function for scripts

> **Developer scope.** This changes the engine and both script libraries.

**Goal:** something the engine can do becomes available in C# and in Luau.

**You need** a build that works ([Building](https://github.com/nthung-2k5/Touhou-Danmakufu-ph3cs#building)), with `DNH_ENABLE_DOTNET=ON` for the C# side.

```text
                                        +-->  luau/LuauBindings.g.cpp       the table `native`
 interop/*.hpp  -- gen_bindings.py --+  +-->  dotnet/DotNetBindings.g.cpp   the addresses for .NET
 (you write this)                    |  +-->  Host/Native.g.cs              the C# methods
                                     +->+-->  data/game/types/native.d.luau      types for the editor
```

The example is a real one: whether a bomb leaves a shot alone.

## Declare it in an interop header

1. Choose the header in `src/danmakufu/interop/`: each holds one subject (`ShotInterop.hpp`, `ObjectInterop.hpp`,
   `GraphicsInterop.hpp`, `AudioInterop.hpp`, ...). Declare the function, with its comment *before* it:

    ```cpp
    // ObjShot_SetSpellResist: a bomb does not clear the shot.
    DNH_INTEROP_API void Stg_Shot_SetSpellResist(int32_t handle, int32_t enable);
    ```

    A header that only the C# host needs, such as `StageRunInterop.hpp`, is listed in `MANAGED_ONLY` in `tools/gen_bindings.py`: its functions stay out of `native`.

2. Define it in the `.cpp` beside it. Look the object up, and do nothing if it is gone:

    ```cpp
    void Stg_Shot_SetSpellResist(const int32_t handle, const int32_t enable) {
      if (ShotObject *shot = getStgShot(handle)) shot->SetSpellResist(enable != 0);
    }
    ```

> **Only these types can be used:** `int32_t`, `uint32_t`, `int64_t`, `float`, `double`, `const char *` for text, `void` as a result, and pointers to `int32_t`,
> `uint32_t`, `int64_t`, `uint8_t`, `float`, `double` or `danmakufu::stage::Event`. The generator stops at anything else. A yes or no is an `int32_t`.

- Every parameter needs a name.
- Text is UTF-8. Text that you return must stay valid after the call.
- A handle may belong to an object that was deleted long ago. Never trust it.
- A function that changes the stage must give the same result in a replay. Random numbers come from the stage's generator.

## Generate the bindings

```powershell
python -I tools/gen_bindings.py
```

> **Never edit a generated file by hand** (`*.g.cpp`, `*.g.cs`, `native.d.luau`, and the pages in `luau/api`). The next run writes over it, and the test
> `interop_bindings` fails until then. Commit them together with your change.

## Wrap it in C#

Scripts do not see `Native`. Add a member to the class it belongs to in `extras/dotnet/src/Danmakufu.Host/`, with a comment:

```text
/// <summary>ObjShot_SetSpellResist: a bomb does not clear this shot.</summary>
public bool SpellResist
{
    get => Stg_Shot_IsSpellResist(Handle) != 0;
    set => Stg_Shot_SetSpellResist(Handle, value ? 1 : 0);
}
```

If it replaces a function of the original, name that in the comment. People look for it. What else belongs to a change of the API: [Change the C# scripting
API](change-csharp-api.md).

## Wrap it in Luau and its stub

1. Add it to the module in `data/game/script/stdlib/`:

    ```text
    property(Shot, "spellResist",
      function(self) return native.Stg_Shot_IsSpellResist(self.handle) ~= 0 end,
      function(self, value) native.Stg_Shot_SetSpellResist(self.handle, value and 1 or 0) end)
    ```

2. Add it to the stub in `data/game/types/std/`, with a comment of three dashes:

    ```text
    --- A bomb or a spell does not clear this shot.
    spellResist: boolean,
    ```

3. Run `gen_bindings.py` again. It reads the stub and writes the reference page.

The stub is what the editor shows. A member that is only in the library works, but looks like a mistake to whoever uses it. Pointers for results become extra return values
in Luau: a function with `double *out` gives them after its own result. Look at the generated type in `data/game/types/native.d.luau`.

## Document and test both

1. Regenerate the C# reference: `dotnet run --project extras/dotnet/src/Danmakufu.ApiReference`.
2. If the function replaces an old one, add it to [Old functions and their replacements](../reference/dnh-functions.md).
3. Add it to a [guide](write-docs.md) if it lets people do something new.
4. Write a [stage check](tests.md#add-a-stage-check) if it does something you can see only in a stage.
5. Run the tests:

    ```powershell
    ctest --preset mingw-debug
    ```

    ```powershell
    dotnet test extras/dotnet/tests/Danmakufu.Host.Tests
    ```

    ```powershell
    ctest --test-dir build/mingw-debug -L gpu --output-on-failure
    ```

If you add it in one language only, say so in the comment and in the reference. Otherwise somebody will look for it in vain in the other.
