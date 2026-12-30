---
id: DOC-029
title: "The bullet program language"
type: reference
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/frame-lifecycle.md]
related: [../bullet-programs.md, ../concepts/bullet-control.md]
---

<!-- page: DOC-029 -->
# The bullet program language

The language of `.bullet` files. How to load a program and fire bullets with it is in [Give bullets a program](../bullet-programs.md); when to use one is
in [Three ways to control bullets](../concepts/bullet-control.md).

```text
 fired            delay over         every frame                 out of the area
   |  spawn delay     |  spawn()        |  update()                 |  leave()
   v  (does not move) v  update()       v  graze() when grazed      v
 [ delay ] ------> [ AGE 0 ] ------> [ AGE 1, 2, 3 ... ] ------> [ deleted ]
                                        |                           ^
                                        +---- DELETE = true --------+
```

> **What is guaranteed.** Programs use 32-bit floats with fixed rounding and the engine's own maths, so a program gives **the same bits on every
> machine**. **A program cannot fail at run time**: every mistake is found when it is compiled. A replay keeps a hash of each program a stage ran and
> **refuses to play if a program changed since** ([Determinism](../concepts/determinism.md)).

## Program structure

A program starts with its kind, `bullet_type motion;` for bullets (or `bullet_type laser;`, see [Lasers](#laser-values)). Then come
declarations in any order, then hooks and helper functions.

```glsl
bullet_type motion;

program split = "split.bullet";              // a child program, by path
const int ARMS = 5;                          // a constant
uniform float turn_at = 60.0;                // a batch uniform with a default
uniform float spin : group;                  // a group uniform, 0 until set
uniform style child_style = "RICE_S_BLUE";   // a style, by name
state vec2 home;                             // per-bullet memory

float wobble(float t) { return sin(t * 6.0) * 2.0; }   // a helper

void spawn()  { home = POSITION; }
void update() { ANGLE += wobble(float(AGE)) + spin; }
void graze()  { COLOR = vec3(1.0, 0.5, 0.5); }
void leave()  { DELETE = true; }
```

| declaration | form | set by | lasts |
| --- | --- | --- | --- |
| constant | `const T name = expr;` | the program; `expr` must be constant | the program |
| batch uniform | `uniform T name [= default];` | the script when it fires, or the parent's `emit` | the fire |
| group uniform | `uniform T name : group [= default];` | the script, any frame, through the group | the group |
| state | `state T name;` | the program | the bullet; starts at zero |
| child program | `program name = "path.bullet";` | - | the program |
| helper | `T name(T a, ...) { ... }` | - | - |

- Uniform types: `float`, `int`, `bool`, `vec2`, `vec3`, `style`. State types: `float`, `int`, `bool`, `vec2`, `vec3`.
- A uniform with no default starts at zero; a `style` uniform at the style the bullet was fired with.
- A style is named by a string: the `DS` names (`"BALL_S_RED"`) and names added with `DefineStyle`.
- A `program` path is relative to the file that names it, then to the game folder. A program may emit itself, directly or through
  others.
- `emit_limit N;` (1 to 256, at most once) raises how many bullets one bullet may emit in a frame above 32 ([Emitting](#emitting)).

| hook | runs |
| --- | --- |
| `void spawn()` | once, on the first active frame, before `update()` |
| `void update()` | every active frame |
| `void graze()` | on a frame the player grazes the bullet |
| `void leave()` | on the frame the bullet leaves the delete area; it is deleted after the hook unless the hook sets `DELETE = false` |

Every hook is optional, and every hook may emit. A program with no hooks moves the bullet by its starting motion.

Helpers take their arguments by value and may return a value or `void`. They may read everything a hook reads and write state and
the bullet's values. They are inlined, so recursion is an error, and `at`, `every`, `after` and `between` are allowed only in hooks.

### When the hooks run

Every frame of a stage runs these steps, in this order:

1. **Scripts**: your tasks run; `Fire`, `TakeControl` and changes to shots happen here.
2. **Programs**: for each program, `spawn()` for its bullets on their first active frame, then `update()` for each of its live bullets.
3. **Movement**: each bullet moves by its `SPEED`, `ANGLE`, `ACCEL`, `TURN` and `MAX_SPEED`, or by its `VELOCITY`.
4. **Collision and graze**: `graze()` runs for each bullet the player grazed, `leave()` for each bullet that left the delete area.
5. **New bullets**: what programs emitted in steps 2 and 4 becomes live, in a fixed order. Their `spawn()` runs next frame.
6. **Drawing**.

| A bullet's life | frames | what runs |
| --- | --- | --- |
| spawn delay | its style's delay, 0 or more | nothing: it neither moves nor hits |
| first active frame | `AGE == 0` | `spawn()`, then `update()` |
| active | `AGE >= 1` | `update()`; `graze()` and `leave()` when those happen |
| deleted | from the frame `DELETE` is set | nothing; the delete effect plays |

`AGE` counts active frames only, so `at(60)` means 60 frames after the bullet started moving, whatever its delay.

Programs are deterministic: they use 32-bit floats with fixed rounding and the engine's own maths functions, so a program gives the
same bits on every machine, and replays hold. Randomness comes from the bullet's `SEED` ([Random numbers](#random-numbers)). A replay
records a hash of each program a stage ran, and refuses to play if a program changed since ([Determinism and
replays](../concepts/determinism.md)). A program file is compiled once, the first time it is loaded: loading the same path
again gives the same program, even if the file has changed since.

## Types and values

| type | holds | zero |
| --- | --- | --- |
| `float` | a 32-bit float | `0.0` |
| `int` | a 32-bit integer; overflow wraps | `0` |
| `bool` | `true` or `false` | `false` |
| `vec2` | two floats, `.x .y` | `vec2(0.0)` |
| `vec3` | three floats, `.x .y .z` or `.r .g .b` | `vec3(0.0)` |
| `style` | a bullet graphic; in uniforms, constants and `emit` only | the fired style |
| `program` | a program; in `program` declarations and `emit` only | - |

| quantity | unit |
| --- | --- |
| position | pixels in the playfield, origin top left, y down |
| angle | **degrees**, 0 = right, clockwise; every trigonometric function takes and returns degrees |
| speed, acceleration | pixels a frame, pixels a frame per frame |
| turn | degrees a frame |
| time | frames |
| colour, alpha | 0.0 to 1.0; the colour multiplies the style's |

- An `int` becomes a `float` wherever a float is expected, so `SPEED = 2;` works. No other conversion happens by itself.
- Conversions: `float(i)`, `int(f)` (towards zero; NaN and out of range give 0), `bool(x)` (non-zero is true), `vec2(f)`,
  `vec2(x, y)`, `vec3(f)`, `vec3(x, y, z)`, `vec3(v2, z)`.
- Swizzles read and write: `v.yx`, `c.rg`, `POSITION.x`; a write may not repeat a component.
- Division by zero gives an infinity or NaN, never an error; integer division or remainder by zero gives 0. A bullet whose position or
  velocity is not finite after it moves is deleted without an effect.

## Expressions, statements and maths

Operators are C's, from the highest: calls and `.`; prefix `-` and `!`; `* / %` (`%` on ints only: `mod()` for floats); `+ -`;
`< > <= >=`; `== !=`; `&&`; `||`; `? :`. Vector operators work per component, and a scalar combines with each component.
Assignment (`= += -= *= /=`) and `++` / `--` are statements, not expressions.

| statement | form | rules |
| --- | --- | --- |
| local variable | `T name = expr;` or `T name;` | an uninitialised local is zero |
| assignment | `x = e;`, `x += e;` ... | a local, a state, or a writable bullet value |
| condition | `if (c) { ... } else if (c) { ... } else { ... }` | braces required |
| loop | `for (int i = a; i < b; i++) { ... }` | constant bounds and step, at most 64 turns; `i` is read-only in the body |
| `break;`, `continue;` | | inside `for` only |
| `return;`, `return e;` | | ends the hook or helper |

There is no `while`: every hook finishes in a number of steps known when it is compiled.

| timeline block | runs its body when | the same as |
| --- | --- | --- |
| `at(n) { ... }` | `AGE == n` | `if (AGE == n)` |
| `every(n) { ... }` | frames 0, n, 2n ... | `if (AGE % n == 0)` |
| `every(n, start) { ... }` | frames start, start + n ... | `if (AGE >= start && (AGE - start) % n == 0)` |
| `after(n) { ... }` | every frame from `AGE == n` on | `if (AGE >= n)` |
| `between(a, b) { ... }` | `a <= AGE < b` | `if (AGE >= a && AGE < b)` |

Their counts are made of constants and uniforms only. An `every` count of 0 or less is an error when it is a constant, and makes the
block never run when it comes from a uniform.

All bullets of a program run each instruction together, so an `if` whose condition differs between bullets costs both sides. Keep
rare, heavy branches short.

### Maths

`genF` is `float`, `vec2` or `vec3`, per component.

| function | gives |
| --- | --- |
| `abs`, `sign`, `floor`, `ceil`, `round` (half away from zero), `fract` | genF |
| `min(a, b)`, `max(a, b)`, `clamp(x, lo, hi)` | genF or int |
| `mix(a, b, t)`, `step(edge, x)`, `smoothstep(e0, e1, x)` | genF |
| `mod(x, y)` | genF, with the sign of `y` |
| `sqrt`, `pow(x, y)`, `exp`, `log` | float |
| `sin(deg)`, `cos(deg)`, `tan(deg)` | float |
| `asin(x)`, `acos(x)`, `atan(x)`, `atan2(y, x)` | degrees |
| `length(v)`, `distance(a, b)`, `dot(a, b)`, `normalize(v)` | float or vector |
| `dir(deg)` | `vec2(cos(deg), sin(deg))` |
| `angle_of(v)` | the heading of `v`, in degrees |
| `angle_to(from, to)` | the heading from one point to another |
| `angle_diff(a, b)` | `b - a`, wrapped to (-180, 180] |
| `rotate(v, deg)` | `v` turned by `deg` |
| `approach(x, target, step)` | `x` moved towards `target` by at most `step` |

## Random numbers

A random number is a hash of the bullet's `SEED` and a key, nothing else: the same call gives the same number every frame unless its
key changes, and a replay gives the same numbers.

| function | gives |
| --- | --- |
| `rand(int key)` | a float in [0, 1) |
| `rand_range(float lo, float hi, int key)` | a float in [lo, hi) |
| `rand_int(int lo, int hi, int key)` | an int in [lo, hi] |
| `rand_sign(int key)` | -1.0 or 1.0 |

Use a different key for each value (`rand(0)` for the speed, `rand(1)` for the angle), and put `AGE` in the key for a new value each
frame: `rand(AGE)`.

## The bullet's values

The bullet's own values are upper-case names. A hook sees them as they were when it started, plus its own writes.

Read only:

| name | type | value |
| --- | --- | --- |
| `AGE` | int | active frames so far; 0 on the first |
| `INDEX`, `COUNT` | int | the bullet's place in its fire, from 0, and how many bullets that fire made |
| `SEED` | int | the bullet's random seed |
| `FRAME` | int | the stage's frame counter |
| `ORIGIN` | vec2 | where it was fired |
| `STYLE` | style | its current style |
| `PLAYER_POSITION`, `PLAYER_ALIVE` | vec2, bool | the player; `PLAYER_ALIVE` is false while it is down or coming back |
| `HAS_ENEMY`, `NEAREST_ENEMY` | bool, vec2 | whether an enemy that can be hit is on the stage, and the nearest one (ties go to the older enemy; the bullet's own position if there is none) |
| `HAS_BOSS`, `BOSS_POSITION` | bool, vec2 | the boss of the boss scene, while it is alive (`PLAYER_POSITION` if there is none) |
| `PLAYFIELD` | vec2 | the playfield's size in pixels |
| `PI`, `TAU` | float | 3.14159..., 6.28318... |

The player, enemy and boss values are taken once, before the programs run, so every bullet sees the same ones.

Read and write:

| name | type | what it is | a write counts for |
| --- | --- | --- | --- |
| `POSITION` | vec2 | where the bullet is, before this frame's movement | this frame's movement starts from it |
| `SPEED`, `ANGLE` | float | pixels a frame, along a heading in degrees | this frame's movement |
| `ACCEL`, `MAX_SPEED` | float | added to `SPEED` each frame, up to `MAX_SPEED` (down to it when `ACCEL` is negative) | this frame's movement |
| `TURN` | float | degrees added to `ANGLE` each frame | this frame's movement |
| `VELOCITY` | vec2 | pixels a frame, as x and y | this frame's movement |
| `COLOR`, `ALPHA` | vec3, float | the tint over the style's colour, and the opacity | this frame's drawing |
| `SCALE` | float | the size of the picture and the hit area | this frame's collision |
| `SPIN` | float | how fast the picture turns, degrees a frame (the hit area does not) | this frame's drawing |
| `GRAZEABLE`, `COLLIDES` | bool | whether the player can graze it, whether it can hit | this frame's collision |
| `DELETE` | bool | true deletes the bullet, with its delete effect | the end of this frame |

A bullet moves one of two ways, and the last kind of write picks which:

- **By speed and angle** (the default): each frame `SPEED += ACCEL`, held at `MAX_SPEED`, then `ANGLE += TURN`, then the bullet moves
  `SPEED` pixels along `ANGLE`, as `Motion.Accel` does.
- **By velocity**: a write to `VELOCITY` switches to it; the bullet then moves by `VELOCITY` each frame, and `ACCEL` and `TURN` do
  nothing. A write to `SPEED` or `ANGLE` switches back.

Both are always readable: `SPEED` and `ANGLE` of a bullet moving by velocity are the length and heading of its `VELOCITY`.

A written `POSITION` is still moved by that frame's movement. To put a bullet exactly somewhere, write `POSITION` and set `SPEED` to 0
in the same hook: an orbit is `POSITION = ORIGIN + dir(phase) * radius;` with the speed at 0.

`set_style(style s)` changes the bullet's picture, hit area and blend from its next drawing on, without a new spawn delay and
without resetting `AGE`.

## Laser values

`bullet_type laser;` programs drive straight and loose lasers (not curvy ones). Everything above applies, with these values added:

| name | type | what it is |
| --- | --- | --- |
| `POSITION` | vec2 | the laser's base (straight) or head (loose) |
| `ANGLE`, `TURN` | float | its heading and turn a frame |
| `LENGTH` | float | its length in pixels |
| `WIDTH` | float | its drawn width in pixels; the hit area keeps its share of it |
| `GROW` | float | pixels added to `LENGTH` each frame (straight lasers) |
| `WARNING` | bool | straight lasers: true while it is the thin warning line that does not hit |

- Make the laser as usual (`Shot.CreateStraightLaser`, `Shot.CreateLooseLaser`) and hand it to the program with `Drive`.
  `Drive` also puts a motion program on a bullet that exists. A laser program on a bullet, a motion program on a laser, or any program
  on a curvy laser is refused.
- An `emit` of a laser program makes a laser: straight when emitted at speed 0, loose when emitted moving. It starts with `LENGTH` and
  `WIDTH` 0, which its `spawn()` sets.
- A straight laser's warning line is its delay, and its program runs during it. Writing `WARNING = true` holds the line until a hook
  writes false, which ends it at once.
- `SPEED`, `ACCEL`, `MAX_SPEED` and `VELOCITY` move a loose laser, which grows at its speed: `GROW` and `WARNING` do nothing on it. A
  straight laser moves only by `POSITION` writes.

## Emitting

```glsl
emit(style s, vec2 position, program p, float speed, float angle);
emit(style s, vec2 position, program p, float speed, float angle, u0, u1, u2, u3);
emit_shape(style s, vec2 position, program p, float speed, float angle, int n, float arc);
```

- `p` is a `program` declaration, `self` for this program, or `none` for a bullet that just flies straight.
- `u0` ... `u3` set the child's batch uniforms in the order they are declared; the rest keep their defaults.
- `emit_shape` fires `n` bullets over `arc` degrees centred on `angle` (360 makes a ring with no bullet doubled). They are one fire:
  `INDEX` and `COUNT` count within it. A single `emit` is a fire of one.
- A child is in its parent's group, and its `SEED` comes from its parent's, so children replay exactly.
- What a bullet emits becomes live at the end of the frame and runs its first hook next frame; a parent never sees its children.

One bullet may emit at most 32 bullets a frame (an `emit_shape` counts `n`), or up to 256 with `emit_limit N;`. The rest of its emits
that frame are dropped, as are emits once the stage's bullet cap is full. This holds back a mistake (a 64-bullet ring in `every(1)`)
before it fills the stage. Dropped emits are counted (`DroppedEmits`) and never change which other bullets spawned.

A program that only emits is an emitter of its own: give its bullet an invisible style, `COLLIDES = false` and `GRAZEABLE = false`.

## Limits

Every mistake that can be seen in the text is a compile error, reported all at once as `path:line:column: message`, and a program
that does not compile never runs: a syntax error, mismatched types (`vec2 + vec3`, `%` on floats), an unknown or misspelt name, a
write to something read-only, a `for` without constant bounds, recursion, a timeline block in a helper, an unknown style name or a
child program that does not compile. At run time a program cannot fail; it can only give odd numbers.

| limit | value |
| --- | --- |
| instructions in a hook, after inlining helpers and unrolling loops | 2048 |
| registers in a hook | 64 |
| `state` per program | 16 floats (a `vec2` takes 2, a `vec3` 3) |
| uniforms per program | 16 floats, and 8 styles |
| `program` declarations per program | 8 |
| programs loaded at once | 256 |
| turns of a `for` | 64 |

## Grammar

`{ x }` is zero or more, `[ x ]` optional; operator precedence is in [Expressions, statements and maths](#expressions-statements-and-maths).

```text
program      = "bullet_type" ( "motion" | "laser" ) ";" { toplevel } ;
toplevel     = constDecl | uniformDecl | stateDecl | programDecl | emitLimitDecl | function ;

constDecl    = "const" type IDENT "=" expr ";" ;
uniformDecl  = "uniform" uniformType IDENT [ ":" "group" ] [ "=" expr ] ";" ;
stateDecl    = "state" valueType IDENT ";" ;
programDecl  = "program" IDENT "=" STRING ";" ;
emitLimitDecl = "emit_limit" expr ";" ;          (* a constant, 1 to 256, once *)
function     = ( valueType | "void" ) IDENT "(" [ param { "," param } ] ")" block ;
param        = valueType IDENT ;

valueType    = "float" | "int" | "bool" | "vec2" | "vec3" ;
uniformType  = valueType | "style" ;
type         = uniformType ;

block        = "{" { statement } "}" ;
statement    = localDecl | assignment | step | ifStmt | forStmt | timeline
             | "break" ";" | "continue" ";" | "return" [ expr ] ";" | call ";" | block ;
localDecl    = valueType IDENT [ "=" expr ] ";" ;
assignment   = lvalue ( "=" | "+=" | "-=" | "*=" | "/=" ) expr ";" ;
step         = lvalue ( "++" | "--" ) ";" ;
lvalue       = IDENT [ "." SWIZZLE ] ;
ifStmt       = "if" "(" expr ")" block [ "else" ( ifStmt | block ) ] ;
forStmt      = "for" "(" "int" IDENT "=" expr ";" IDENT ( "<" | "<=" | ">" | ">=" ) expr ";"
               IDENT ( "++" | "--" | "+=" expr | "-=" expr ) ")" block ;
timeline     = ( "at" | "every" | "after" ) "(" expr [ "," expr ] ")" block
             | "between" "(" expr "," expr ")" block ;

expr         = ternary ;
ternary      = orExpr [ "?" expr ":" expr ] ;
orExpr       = andExpr { "||" andExpr } ;
andExpr      = eqExpr { "&&" eqExpr } ;
eqExpr       = relExpr { ( "==" | "!=" ) relExpr } ;
relExpr      = addExpr { ( "<" | ">" | "<=" | ">=" ) addExpr } ;
addExpr      = mulExpr { ( "+" | "-" ) mulExpr } ;
mulExpr      = unary { ( "*" | "/" | "%" ) unary } ;
unary        = ( "-" | "!" ) unary | postfix ;
postfix      = primary { "." SWIZZLE } ;
primary      = NUMBER | "true" | "false" | STRING | "self" | "none"
             | call | IDENT | "(" expr ")" ;
call         = ( IDENT | valueType ) "(" [ expr { "," expr } ] ")" ;

SWIZZLE      = 1 to 3 letters, all from "xyz" or all from "rgb" ;
```

- Comments are `//` to the end of the line and `/* ... */`. Names are `[A-Za-z_][A-Za-z0-9_]*`, case-sensitive; a leading `__` is
  reserved. Numbers are decimal or `0x` hex integers, and floats with a `.` or an exponent (an `f` suffix is allowed).
- A `STRING` (`"..."`, with `\"` and `\\` as its only escapes) is allowed only where a style or a program is: a uniform or constant
  default, a `program` declaration, or an argument of `emit`, `emit_shape` or `set_style`.
- Reserved for later, and an error if used: `while`, `do`, `switch`, `case`, `struct`, `in`, `out`, `inout`, `discard`, `vec4`, `mat2`,
  `mat3`, `mat4`.
