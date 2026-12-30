#!/usr/bin/env python3
"""Updates scripts written before 2026-12-30 to the names the scripting API has now. Nothing else about the API changed then.

  C#    the namespace Danmakufu.Host is Danmakufu (in .cs files)
  Luau  the library's modules are in groups: @std/shot is @std/bullets/shot (in .lua and .luau files)

usage:
  migrate_api.py <folder>            lists what would change
  migrate_api.py <folder> --write    changes the files (make a copy of the folder first)

bin/, obj/ and folders whose name starts with a dot are left alone. The types only the engine's own half uses stay in Danmakufu.Host:
lines that name one are listed at the end, for a look by hand.
"""

import argparse
import re
import sys
from pathlib import Path

GROUPS = {
    "core": "class color enums flow rect scene signal types",
    "game": "bossscene collider enemy events item player playerparts spellarea stage stages stgobject stgsprite",
    "bullets": "ds motion patternshot program shape shot style",
    "draw": "camera ease effects icemountain layers material objects rendertexture shader texture tween",
    "ui": "hud pause replayscenes textmenu transition",
    "engine": "actions assetload commondata input path replayfiles script sound system",
    "math": "deg geometry mathx matrix rng",
    "internal": "bulletspec endscene framework framework_state pausecontroller",
}
MODULES = {module: group for group, modules in GROUPS.items() for module in modules.split()}

# Public types that are still in Danmakufu.Host
HOST_TYPES = ("HostEntry", "ScriptLoadContext", "ScriptCatalog", "ScriptEntry")

# Not the assembly or package of the same name (a "Danmakufu.Host.dll", "Danmakufu.Host.csproj" or lone "Danmakufu.Host" in a string)
OLD_NAMESPACE = re.compile(r'\bDanmakufu\.Host\b(?!\.(?:dll|csproj|xml|pdb|targets|Tests)\b)(?!")')
OLD_HOST_TYPE = re.compile(r"\bDanmakufu\.Host(?=\.(?:" + "|".join(HOST_TYPES) + r")\b)")
OLD_MODULE = re.compile(r"@std/([a-z_]+)(?![a-z_/])")
KEPT = "Danmakufu\0Host"


def migrate_csharp(text: str) -> str:
    text = OLD_HOST_TYPE.sub(KEPT, text)
    return OLD_NAMESPACE.sub("Danmakufu", text).replace(KEPT, "Danmakufu.Host")


def migrate_luau(text: str) -> str:
    return OLD_MODULE.sub(lambda m: f"@std/{MODULES[m[1]]}/{m[1]}" if m[1] in MODULES else m[0], text)


def by_hand(text: str) -> list[int]:
    """The lines of a C# file that use a type of Danmakufu.Host by its short name: the file needs `using Danmakufu.Host;` as well."""
    if re.search(r"^\s*(?:global )?using Danmakufu\.Host;", text, re.M) and re.search(r"^\s*(?:global )?using Danmakufu;", text, re.M):
        return []  # already done
    use = re.compile(r"(?<![\w.])(?:" + "|".join(HOST_TYPES) + r")\b")
    return [number for number, line in enumerate(text.splitlines(), 1) if use.search(line.split("//", 1)[0])]


def script_files(folder: Path) -> list[Path]:
    found = []
    for path in sorted(folder.rglob("*")):
        inside = path.relative_to(folder).parts[:-1]
        if any(part in ("bin", "obj") or part.startswith(".") for part in inside):
            continue
        if path.suffix in (".cs", ".lua", ".luau") and path.is_file():
            found.append(path)
    return found


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--write", action="store_true", help="change the files instead of listing the changes")
    args = parser.parse_args()
    if not args.folder.is_dir():
        parser.error(f"{args.folder} is not a folder")

    changed, hand = 0, []
    for path in script_files(args.folder):
        name = path.relative_to(args.folder).as_posix()
        data = path.read_bytes()
        try:
            text = data.decode("utf-8")  # (a byte order mark and the line ends stay as they are)
        except UnicodeDecodeError:
            if b"Danmakufu.Host" in data or b"@std/" in data:
                hand.append(f"{name}: is not UTF-8, left alone")
            continue

        csharp = path.suffix == ".cs"
        if csharp:
            hand += [f"{name}:{line}: uses a type that is still in Danmakufu.Host: add `using Danmakufu.Host;`" for line in by_hand(text)]
        new = migrate_csharp(text) if csharp else migrate_luau(text)
        if new == text:
            continue

        changed += 1
        lines = [number for number, (a, b) in enumerate(zip(text.split("\n"), new.split("\n")), 1) if a != b]
        print(f"{name}: line {', '.join(map(str, lines))}")
        if args.write:
            path.write_bytes(new.encode("utf-8"))

    print(f"{changed} file(s) {'changed' if args.write else 'would change'}")
    if hand:
        print("\nTo do by hand:", *hand, sep="\n  ")
    return 0


if __name__ == "__main__":
    sys.exit(main())
