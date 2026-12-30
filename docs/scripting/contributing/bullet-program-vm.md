---
id: DOC-078
title: "How bullet programs are compiled and run"
type: explanation
track: none
audience: engine-contributor
build_scope: developer
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [architecture.md, ../reference/bullet-program-language.md]
related: [../concepts/determinism.md, ../reference/bullet-program-language.md]
---

<!-- page: DOC-078 -->
# How bullet programs are compiled and run

> **Developer scope.** This explains `src/danmakufu/bullet` and `ProgramRunner` in `src/danmakufu/stage`. To write a program, see [Give bullets a program](../bullet-programs.md).

A script that moves 5000 bullets makes 5000 calls into the engine every frame. A bullet program turns this round: the engine runs the rule itself, over all bullets
that share it.

## A library with no engine dependency

The compiler and the interpreter are a library that uses nothing but the C++ standard library. It knows no shots and no stage. It is given columns of numbers and
gives back changed ones.

This is for testing, and for keeping it exact. Its unit tests need no window. And since nothing else is compiled with it, its compiler options can be strict without
slowing down the rest.

The engine's side, `ProgramRunner`, collects the values of the shots into columns, runs a hook, and writes back only what changed. A shot whose
program changes nothing moves exactly as it would without one.

## From source to instructions

```mermaid
graph LR
  S[".bullet text"] --> P["parse<br/>(syntax tree)"] --> C["check<br/>types, names, limits"] --> G["compile<br/>one code list per hook"] --> L["link<br/>child programs"] --> R["run<br/>256 bullets at a time"]
```

- **Parse** and **check** report all errors at once, each with line and column.
- **Compile** gives simple instructions: add register 3 and 4 into 5. Helper functions are copied in, loops are unrolled. A vector becomes a register for each
  component.

Without calls and loops at run time, the longest possible run of a hook is known when it is compiled. That is why the language has no `while` and no recursion, and why
a limit of 2048 instructions is enough to promise that no program can hang the game.

## Running over columns of bullets

The interpreter does not run the program bullet by bullet. It takes an instruction and does it for up to 256 bullets, then the next one. Choosing the instruction is
the slow part of an interpreter, and here it is paid once for 256 bullets. The inner loops are simple enough for the compiler to use vector instructions.

The price is paid by `if`. The bullets of a block may disagree, so both sides are run, and a *mask* says for which bullets the results count. A rare but heavy branch
costs all of them. For that reason the language reference advises keeping such branches short.

A translation into machine code would be faster still. It would be another code generator for each processor, and another chance for different results.

## Identical bits on every platform

A replay stores keys, not positions. If a bullet lands a millionth of a pixel elsewhere, sooner or later a graze comes out differently. So a program must
give the same bits everywhere:

- sine, power and the like are the library's own, since those of the C library differ between systems
- integers wrap, and converting a number that is too large gives 0; C++ leaves both open
- random numbers are a hash of the bullet's seed and a key, so they depend on no order

> **No fused multiply-add and no fast-math in this library.** Both let the compiler round differently, depending on the processor. `CMakeLists.txt` switches them off
> (`-ffp-contract=off -fno-fast-math`, `/fp:precise`). Do not raise its optimisation options without the tests on every platform.

## Linking child programs

A program can emit bullets with other programs, or with itself. Two may even name each other. So linking comes last: each file is compiled alone, gets a number, and
only then are the names of children replaced by numbers and their uniforms checked.

> **A number stays valid for ever.** If a file is forgotten and compiled anew, it gets a new number, and the old code stays. Bullets that are already flying go on with
> what they began with. At most 256 programs can be loaded in one run of the game.

Compiled programs are kept across stages, by path. For that reason a changed file is noticed only after a restart.

## Hashes in replays

A changed program would make a replay drift, and nobody would know why. So a recording lists the programs that ran, each with a hash of its *compiled code*. Before
playback they are compared, and the replay is refused if one has changed.

Since the code is hashed and not the text, a new comment or a renamed local variable does no harm. The names of uniforms do count. During development, `--replay-ignore-program-hash` turns the refusal into a
warning.

The rules for the whole stage: [Determinism and replays](../concepts/determinism.md). The language: [The bullet program
language](../reference/bullet-program-language.md).
