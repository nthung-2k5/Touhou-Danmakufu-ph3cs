# @std/bullets/program

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/bullets/program")`

Bullet programs: small programs in their own language that run natively on every bullet they drive. Load one, then fire bullets
with it (Shot.fire's program, uniforms and group).

```lua
local Wave = Program.load("program/wave.bullet")
Shot.fire(x, y, { style = DS.RICE_S_BLUE, shape = Shape.ring{ n = 24 }, program = Wave, uniforms = { amplitude = 40 } })
```

Errors: load and source raise an error if the program does not compile (the message holds the errors); fire and drive do for a
uniform the program does not have.

## Functions

- `Program.load(path: string): Program` - A program file, loaded once; loading it again gives the same program. Errors (with the compile errors in the log) if it does not compile.
- `Program.source(text: string): Program` - A program from its text.
- `Program.isProgram(value: any): boolean` - Whether `value` is a program (made by load or source).
- `Program.motionPreset(): Program` - The built-in program the Motion presets compile to (every bullet fired without a program runs it): no hooks, and the motion's :after changes are kept.
- `Program.defineStyle(name: string, style: Style.Style | number)` - A style name programs may use (the DS names are defined already).
- `Program.bulletCount(): number` - How many programmed bullets are alive.
- `Program.droppedEmits(): number` - How many emits the emit limit or the shot cap dropped this stage.
- `Program.group(): Group` - A new group for this stage.

## Type `DriveOptions`

| field | type | |
| --- | --- | --- |
| `uniforms` | `{ [string]: number \| boolean \| Style.Style \| { number } }?` | The program's batch uniforms by name, as for Shot.fire |
| `group` | `Group?` | The group whose group uniforms steer it |

## Type `Program`

| field | type | |
| --- | --- | --- |
| `id` | `number` |  |
| `name` | `string` |  |
| `drive` | `(self: Program, shot: { handle: number }, options: DriveOptions?) -> ()` | Drives a shot that already exists with this program from now on: a laser program a straight or loose laser (Shot.createStraightLaser / Shot.createLooseLaser), a motion program any other shot but a curvy laser. The program starts over on it (AGE 0, spawn() next frame). Errors if the program cannot drive that shot. |

## Type `Group`

| field | type | |
| --- | --- | --- |
| `id` | `number` |  |
| `set` | `(self: Group, name: string, value: number \| boolean \| Style.Style \| { number }) -> ()` | Sets a group uniform (by name) of every program its bullets run, from their next hook on. |
| `get` | `(self: Group, name: string) -> (number \| { number })?` | The value last set: a number, or a table of 2 or 3 numbers; nil if never set. |
| `count` | `(self: Group) -> number` | How many of its bullets are alive. |
| `deleteBullets` | `(self: Group, immediate: boolean?) -> number` | Deletes its bullets (with the delete effect unless `immediate`); returns how many. |
