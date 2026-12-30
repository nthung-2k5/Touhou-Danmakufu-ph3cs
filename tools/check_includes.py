#!/usr/bin/env python3
"""Checks that the engine's folders (src/Engine/) include each other in one direction only.

FORBIDDEN names, for a folder, the folders none of its files may include. A new include that breaks a rule is a sign that the code
belongs elsewhere, or that the lower folder should be given a function to call instead (see Stage/StageWorld.hpp). The files at the
engine's root (Engine.hpp, AssetRegistry.hpp, MainWindow.hpp) are open to every folder.

Run with no arguments; prints every offending include and exits with 1 if there is one. CTest runs it as `include_directions`.
"""
import re
import sys
from pathlib import Path

ENGINE = Path(__file__).resolve().parent.parent / "src" / "Engine"

SCRIPTED = {"Objects", "Stage", "Scripting", "Scene"}
EVERY = {folder.name for folder in ENGINE.iterdir() if folder.is_dir()}

FORBIDDEN = {
    "Utility": EVERY - {"Utility"},
    "Geometry": EVERY - {"Geometry"},
    "Assets": SCRIPTED | {"Graphics", "Audio", "Text"},
    "Graphics": SCRIPTED,
    "Audio": SCRIPTED,
    "Text": SCRIPTED,
    "Objects": SCRIPTED - {"Objects"},
    "Stage": {"Scripting", "Scene", "DebugUi"},
}


def main() -> int:
    missing = FORBIDDEN.keys() - EVERY
    if missing:
        print(f"check_includes.py has rules for folders that do not exist: {', '.join(sorted(missing))}")
        return 1
    bad = 0
    for folder, forbidden in sorted(FORBIDDEN.items()):
        for file in sorted((ENGINE / folder).rglob("*")):
            if file.suffix not in (".hpp", ".cpp"):
                continue
            for number, line in enumerate(file.read_text(encoding="utf-8").splitlines(), 1):
                included = re.match(r'\s*#\s*include\s*"([^"/]+)/', line)
                if included and included[1] in forbidden:
                    print(f"{file.relative_to(ENGINE.parent.parent).as_posix()}:{number}: {folder} may not include {included[1]}: {line.strip()}")
                    bad += 1
    if bad:
        print(f"{bad} includes go the wrong way (the rules are in tools/check_includes.py)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
