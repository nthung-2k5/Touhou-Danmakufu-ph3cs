---
id: DOC-079
title: "File formats the engine writes"
type: reference
track: none
audience: engine-contributor
build_scope: developer
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [architecture.md]
related: [../shipping/archives.md, ../concepts/determinism.md]
---

<!-- page: DOC-079 -->
# File formats the engine writes

> **Developer scope.** For work on the engine and for tools around it. A script never reads these files itself.

All numbers are little-endian. **A reader refuses a file with a version it does not know**, and says so; it never guesses. Give a changed format a new version
number.

Two ways to write a string or a list appear below:

- **LEB128 length:** the length in 7-bit groups, lowest first, with the top bit set on all but the last byte; then the bytes. (.NET's `BinaryWriter` writes strings
  in this way.)
- **`i32` or `u32` length:** four bytes, then the bytes.

## Archive (.dat)

Written by the File Archiver, read by the engine (`src/danmakufu/archive`).

```text
 offset  0        8     12      16            24        28        32                48                      72
         +--------+-----+-------+-------------+---------+---------+-----------------+-----------------------+-----------+-------------+
         | magic  | ver | count | table offset| enc size| raw size| salt            | table nonce           | files ... | file table  |
         +--------+-----+-------+-------------+---------+---------+-----------------+-----------------------+-----------+-------------+
           8        4     4       8             4         4         16                24
```

| Field | Type | Value |
| --- | --- | --- |
| magic | 8 bytes | `DNHA3` and three zeros |
| version | `u32` | `0x640006`; must match exactly |
| count | `u32` | number of files |
| table offset | `i64` | where the file table begins |
| enc size, raw size | `u32`, `u32` | the table's size as stored, and before compression |
| salt | 16 bytes | random, new for every archive |
| table nonce | 24 bytes | random |

The table is compressed, then encrypted. Unpacked, it holds for each file:

| Field | Type | |
| --- | --- | --- |
| record size | `u32` | of the fields below |
| path | string, LEB128 length | with `/`, from the folder that was packed |
| compression | `u8` | 0 none, 1 Zstandard |
| full size, stored size | `u32`, `u32` | the stored one includes 16 bytes for the check; 0 for an empty file |
| offset | `i64` | of its data |
| nonce | 24 bytes | random |

- **Compression:** Zstandard, level 15. Files below 256 bytes, `.png`, `.jpg`, `.jpeg`, `.ogg`, `.mp3`, `.mp4`, `.zip` and `.rar` files, and files that would not
  shrink are stored as they are.
- **Encryption:** libsodium's `crypto_aead_xchacha20poly1305_ietf`, which is XChaCha20 with a Poly1305 check at the end of the data. A file that was changed or
  damaged is refused.
- **Keys:** the archive's key comes from a password in the source and the salt, by Argon2id (`crypto_pwhash` with its smallest limits). The key of file *n* is
  derived from it with `crypto_kdf` (context `DNHADATA`).

The password is public, so this keeps honest people honest, and no more.

## Replay (.rpy)

`replay/<name>_replay01.rpy` to `..._replay99.rpy`. Read and written by `src/danmakufu/script_core/ReplayFile.cpp`. Strings have a LEB128 length.

| Part | Fields |
| --- | --- |
| head | `DNHR`, version `u8` (now 3; 1 and 2 are still read) |
| who and when | user name, player name, comment (strings); date `i64` in .NET ticks, local time; total score `i64` |
| stages | count `i32`, at most 256; for each: seed `u32`, score `i64`, frame count `i32` (at most 2^24), packed size `i32`, the keys; from version 2, the areas the stage saved |
| user data (from 2) | size `i32`, bytes |
| bullet programs (from 2, late) | for each stage: size `i32`, or -1 for none; a text with one `<hash> <path>` a line |
| start states (from 3) | for each stage: a bool, and if true score, graze and point `i64`, life, spell and power `f64`, deathbomb frames `i32`, then x and y, each a bool and if true an `f64`; then the areas it began with |

- **Keys:** a `u32` for each frame, two bits for each action, all packed with raw deflate.
- **Areas:** count `i32` (at most 256), then for each its name, size `i32` (at most 2^24) and bytes. The engine does not look inside.

A version 2 file written before bullet programs ends after the user data, and is read all the same.

## config.dat

The player's settings, from the configuration tool. A list of named values (`src/danmakufu/configuration`, `RecordBuffer`).

| Field | Type | |
| --- | --- | --- |
| magic | 8 bytes | `DNHCNFG` and a zero |
| version | `u32` | `0x640005`; any other is ignored, and the settings start from their defaults |
| count | LEB128 | number of entries |
| each entry | name, value | both with a LEB128 length; the value is the raw bytes of a number, a string, or another list |

Names: `screenMode`, `colorMode`, `scalingMode`, `fpsType`, `windowSizeIndex`, `useVSync`, `borderlessFullscreen`, `multiSamples`, `executableLaunchPath`,
`gamepadIndex`, `gamepadResponse`, `keyMap`, `showLogWindow`, `writeLogToFile`, `showCursor`, `mouseControl`. `keyMap` is a list with `count` and `data`; `data` holds
for each action its number, key, pad and button.

A name that is missing keeps its default. **So a new setting needs no new version**; a changed meaning does.

## Common data

`data/<game>/<area>.dat`. **C# and Luau have formats of their own, and neither reads the other's.** Both sort the keys, so that the same data gives the same bytes.

| | C# (`CommonData.cs`) | Luau (`commondata.lua`) |
| --- | --- | --- |
| magic | `DNHC` | `DNCD` |
| version | `i32`: 2; reads 1 too | `u32`: 1 |
| count | `i32` | `u32` |
| key | string, LEB128 length | `u32` length, bytes |
| value | a tag byte, then: 0 `f64`, 1 bool, 2 string, 3 list (`i32` count, then values), 4 `i64`, 5 `u64`, 6 .NET `decimal` | a tag byte, then: 0 `f64`, 1 bool (a byte), 2 string (`u32` length), 3 list (`u32` count, then values) |

A replay keeps areas as the same bytes.

## Replay test report

A JSON file that `--replay-test` writes (`src/danmakufu/script_core/StageTrace.cpp`). It is compared as text, so its exact layout matters.

| Field | |
| --- | --- |
| `result` | `Cleared`, `PlayerDown` or `BrokenOff` (stopped from outside, by `--max-frames` for example) |
| `frames`, `score`, `graze` | at the end |
| `peakShots` | the most shots at once |
| `traceHash` | the hash over all frames, 16 hexadecimal digits |
| `samples` | one for every 60 frames: `frame`, `score`, `graze`, `shots`, `life`, `px`, `py` and the `hash` so far |

`px` and `py` are the player's position times 16. The hash is FNV-1a (64 bits) over seven `i64` values for each frame: frame, score, graze, shots, `px`, `py`, and life
times 100. The rounding is half to even.
