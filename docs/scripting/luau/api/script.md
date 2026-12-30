# @std/engine/script

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/engine/script")`

Running scripts from scripts.

```lua
local child = Script.start {
  mainLoop = function()
    while true do yield() end
  end,
}
task.wait(600)
if not child:isClosed() then child:close() end
```

## Functions

- `Script.start(child: ScriptTable): ChildScript` - The old LoadScript + StartScript: runs `child` (a table like the one a script file returns: initialize and mainLoop) as a script of its own - its own tasks, its own folder - alongside the caller.

    ```lua
    local boss = Script.start(require("./boss"))
    while not boss:isClosed() do yield() end
    ```


## Type `ChildScript`

A script started with Script.start.

| field | type | |
| --- | --- | --- |
| `group` | `number` |  |
| `isClosed` | `(self: ChildScript) -> boolean` | True once the child has finished (or was closed). |
| `close` | `(self: ChildScript) -> ()` | Stops the child (the old CloseScript(id)). |

## Type `ScriptTable`

What a script file returns, or a class that has these.

| field | type | |
| --- | --- | --- |
| `initialize` | `((self: any) -> ())?` |  |
| `mainLoop` | `((self: any) -> ())?` |  |
| `[string]` | `any` |  |
