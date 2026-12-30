#!/usr/bin/env python3
"""Checks the includes of the source tree (src/danmakufu/): that its folders include each other in one direction only, and that
each include is written as the file is called, capitals too (Windows opens "danmakufu/core/log.hpp", Linux does not).

FORBIDDEN names, for a folder, the folders none of its files may include. A new include that breaks a rule is a sign that the code
belongs elsewhere, or that the lower folder should be given a function to call instead (see stage/StageWorld.hpp). The files at the
root of the tree (Engine.hpp, AssetRegistry.hpp, MainWindow.hpp) are the engine's: open to its folders, but not to the libraries.

Run with no arguments; prints every offending include and exits with 1 if there is one. CTest runs it as `include_directions`.
"""
import re
import sys
from pathlib import Path

SOURCES = Path(__file__).resolve().parent.parent / "src"
TREE = SOURCES / "danmakufu"

# Libraries of their own, which the engine is built on (src/<library>.cmake). What is in input/ belongs to both.
LIBRARIES = {"core", "archive", "bullet", "configuration", "luau", "main", "script_core", "windowing"}
ROOT = "(root)"  # the files directly in src/danmakufu/

SCRIPTED = {"script", "stage", "interop", "scripting", "scene"}
FOLDERS = {folder.name for folder in TREE.iterdir() if folder.is_dir()}
ENGINE = FOLDERS - LIBRARIES - {"input"}

FORBIDDEN = {
    **{library: ENGINE | {ROOT} for library in LIBRARIES},
    "utility": ENGINE - {"utility"},
    "geometry": ENGINE - {"geometry"},
    "assets": SCRIPTED | {"graphics", "audio", "text"},
    "graphics": SCRIPTED,
    "audio": SCRIPTED,
    "text": SCRIPTED,
    "script": SCRIPTED - {"script"},
    "stage": {"interop", "scripting", "scene", "debug_ui"},
}
GENERATED = {"danmakufu/Version.hpp", "danmakufu/graphics/shaders/Builtin.hpp"}


def main() -> int:
    missing = FORBIDDEN.keys() - FOLDERS
    if missing:
        print(f"check_includes.py has rules for folders that do not exist: {', '.join(sorted(missing))}")
        return 1
    names = {file.relative_to(SOURCES).as_posix() for file in TREE.rglob("*")} | GENERATED
    bad = 0
    for file in sorted(TREE.rglob("*")):
        if file.suffix not in (".hpp", ".cpp"):
            continue
        parts = file.relative_to(TREE).parts
        folder = parts[0] if len(parts) > 1 else ROOT
        for number, line in enumerate(file.read_text(encoding="utf-8").splitlines(), 1):
            match = re.match(r'\s*#\s*include\s*"([^"]+)"', line)
            if not match:
                continue
            where, included = f"{file.relative_to(SOURCES.parent).as_posix()}:{number}", match[1].split("/")
            if match[1] not in names:
                print(f"{where}: there is no file src/{match[1]} (includes are written from src/, capitals count)")
                bad += 1
                continue
            target = included[1] if len(included) > 2 or match[1] in GENERATED else ROOT
            if target in FORBIDDEN.get(folder, ()):
                print(f"{where}: {folder} may not include {target}: {line.strip()}")
                bad += 1
    if bad:
        print(f"{bad} wrong includes (the rules are in tools/check_includes.py)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
