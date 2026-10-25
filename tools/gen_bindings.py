#!/usr/bin/env python3
"""Generates the C# P/Invoke declarations of the engine's C ABI.

The managed scripts call back into the executor through the functions declared with DNH_INTEROP_API in
source/DnhExecutor/Scripting/Interop/*.hpp. Those headers are the single source of truth: this script reads them and
writes managed/Danmakufu.Host/Native.g.cs, one [LibraryImport] declaration per function, so a signature exists in one
place only and cannot drift from the other side.

    gen_bindings.py            rewrite Native.g.cs
    gen_bindings.py --check    fail if Native.g.cs is out of date, or if a hand-written [LibraryImport] exists elsewhere
                               in the managed sources (used by the `interop_bindings` test)

Every declaration has to fit on its own: `DNH_INTEROP_API <type> <Name>(<params>);`, with a comment before it rather than
after, and parameters from the small set of types below (anything else is an error, so it cannot silently go unmapped).
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADERS = ROOT / "source" / "DnhExecutor" / "Scripting" / "Interop"
MANAGED = ROOT / "managed"
OUTPUT = MANAGED / "Danmakufu.Host" / "Native.g.cs"

# C type -> (C# type, is a UTF-8 string)
SCALARS = {
    "void": ("void", False),
    "int32_t": ("int", False),
    "uint32_t": ("uint", False),
    "int64_t": ("long", False),
    "float": ("float", False),
    "double": ("double", False),
}
# Pointee types that may appear behind a pointer. Structs are mirrored by a C# struct of the same name.
POINTEES = {
    "int32_t": "int",
    "uint32_t": "uint",
    "float": "float",
    "double": "double",
    "StgEvent": "StgEvent",
}

DECLARATION = re.compile(r"DNH_INTEROP_API\s+([^;{()]*?)\s*\(([^)]*)\)\s*;", re.S)
DEFINITION = re.compile(r"^DNH_INTEROP_API\s+[^\n(]*?\b(\w+)\s*\([^)]*\)\s*\{", re.M)

# A parameter named like one of these needs an @ in C#
CS_KEYWORDS = {
    "abstract", "as", "base", "bool", "break", "byte", "case", "catch", "char", "checked", "class", "const", "continue",
    "decimal", "default", "delegate", "do", "double", "else", "enum", "event", "explicit", "extern", "false", "finally",
    "fixed", "float", "for", "foreach", "goto", "if", "implicit", "in", "int", "interface", "internal", "is", "lock",
    "long", "namespace", "new", "null", "object", "operator", "out", "override", "params", "private", "protected",
    "public", "readonly", "ref", "return", "sbyte", "sealed", "short", "sizeof", "stackalloc", "static", "string",
    "struct", "switch", "this", "throw", "true", "try", "typeof", "uint", "ulong", "unchecked", "unsafe", "ushort",
    "using", "virtual", "void", "volatile", "while",
}


class Param:
    def __init__(self, cs_type: str, name: str, is_string: bool, is_pointer: bool):
        self.cs_type = cs_type
        self.name = name
        self.is_string = is_string
        self.is_pointer = is_pointer

    def render(self) -> str:
        name = "@" + self.name if self.name in CS_KEYWORDS else self.name
        return f"{self.cs_type} {name}"


class Function:
    def __init__(self, header: str, name: str, returns: Param, params: list[Param]):
        self.header = header
        self.name = name
        self.returns = returns
        self.params = params

    @property
    def uses_strings(self) -> bool:
        return any(p.is_string for p in self.params)

    @property
    def uses_pointers(self) -> bool:
        return self.returns.is_pointer or any(p.is_pointer for p in self.params)


def strip_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def split_type_and_name(declarator: str) -> tuple[str, str]:
    """'const char *pathUtf8' -> ('const char *', 'pathUtf8'); 'int32_t' alone has no name."""
    declarator = declarator.strip()
    match = re.fullmatch(r"(.*?)([A-Za-z_]\w*)", declarator, re.S)
    if match and match.group(1).strip() and not match.group(1).strip().endswith(("const", "unsigned")):
        return match.group(1).strip(), match.group(2)
    return declarator, ""


def map_type(c_type: str, where: str) -> Param:
    c_type = re.sub(r"\s+", " ", c_type.strip())
    pointer = c_type.endswith("*")
    base = c_type.rstrip("* ").strip()
    base = re.sub(r"^const\s+", "", base)

    if pointer:
        if base == "char":
            return Param("string", "", True, False)
        if base in POINTEES:
            return Param(POINTEES[base] + "*", "", False, True)
        sys.exit(f"{where}: unsupported pointer type '{c_type}'")
    if base in SCALARS:
        return Param(SCALARS[base][0], "", False, False)
    sys.exit(f"{where}: unsupported type '{c_type}'")


def parse_header(path: Path) -> list[Function]:
    text = strip_comments(path.read_text(encoding="utf-8-sig"))
    functions = []
    for match in DECLARATION.finditer(text):
        head, raw_params = match.group(1).strip(), match.group(2).strip()
        head = re.sub(r"\s*\*\s*", "* ", head)  # 'T *Name' / 'T* Name' / 'T * Name'
        ret_type, name = split_type_and_name(head)
        where = f"{path.name}: {name}"
        if not name:
            sys.exit(f"{path.name}: cannot read the declaration '{head}'")

        params = []
        if raw_params and raw_params != "void":
            for raw in raw_params.split(","):
                p_type, p_name = split_type_and_name(raw)
                if not p_name:
                    sys.exit(f"{where}: parameter '{raw.strip()}' needs a name")
                param = map_type(p_type, where)
                param.name = p_name
                params.append(param)
        functions.append(Function(path.name, name, map_type(ret_type, where), params))
    return functions


def render(functions: list[Function]) -> str:
    seen: dict[str, str] = {}
    for fn in functions:
        if fn.name in seen:
            sys.exit(f"{fn.name} is declared in both {seen[fn.name]} and {fn.header}")
        seen[fn.name] = fn.header

    out = [
        "// <auto-generated>",
        "// Written by tools/gen_bindings.py from source/DnhExecutor/Scripting/Interop/*.hpp - do not edit by hand.",
        "// Declare the function with DNH_INTEROP_API in the C++ header and run the script.",
        "// </auto-generated>",
        "using System.Runtime.InteropServices;",
        "",
        "namespace Danmakufu.Host;",
        "",
        "/// <summary>The engine's C ABI, as declared by the native Interop headers.</summary>",
        "internal static unsafe partial class Native",
        "{",
    ]
    header = None
    for fn in functions:
        if fn.header != header:
            if header is not None:
                out.append("")
            out.append(f"    // ---- {fn.header}")
            header = fn.header
        attribute = "[LibraryImport(HostBridge.NativeLibraryName"
        if fn.uses_strings:
            attribute += ", StringMarshalling = StringMarshalling.Utf8"
        attribute += ")]"
        params = ", ".join(p.render() for p in fn.params)
        out.append(f"    {attribute}")
        out.append(f"    internal static partial {fn.returns.cs_type} {fn.name}({params});")
    out.append("}")
    return "\n".join(out) + "\n"


def collect() -> list[Function]:
    functions: list[Function] = []
    for path in sorted(HEADERS.glob("*.hpp")):
        functions.extend(parse_header(path))
    if not functions:
        sys.exit(f"no DNH_INTEROP_API declarations found under {HEADERS}")
    return functions


def undeclared_definitions(declared: set[str]) -> list[str]:
    """Exports defined in a .cpp without a declaration in the headers (so without a managed binding)."""
    found = []
    for path in sorted(HEADERS.glob("*.cpp")):
        for match in DEFINITION.finditer(strip_comments(path.read_text(encoding="utf-8-sig"))):
            if match.group(1) not in declared:
                found.append(f"{path.name}: {match.group(1)} is defined but not declared in a header")
    # the exports of the other directories (Common/, Objects/ ... have none any more, but a new file might)
    for path in sorted((ROOT / "source").rglob("*.cpp")):
        if path.parent == HEADERS:
            continue
        if "DNH_INTEROP_API" in path.read_text(encoding="utf-8-sig"):
            found.append(f"{path.relative_to(ROOT).as_posix()}: exports belong under Scripting/Interop/")
    return found


def hand_written_imports() -> list[str]:
    found = []
    for path in sorted(MANAGED.rglob("*.cs")):
        parts = path.relative_to(MANAGED).parts
        if "obj" in parts or "bin" in parts or path == OUTPUT:
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8-sig").splitlines(), 1):
            if "[LibraryImport" in line or "[DllImport" in line:
                found.append(f"{path.relative_to(ROOT).as_posix()}:{number}")
    return found


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="verify instead of writing")
    args = parser.parse_args()

    functions = collect()
    text = render(functions)

    if args.check:
        problems = undeclared_definitions({fn.name for fn in functions})
        current = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if current.replace("\r\n", "\n") != text:
            problems.append(f"{OUTPUT.relative_to(ROOT).as_posix()} is out of date: run tools/gen_bindings.py")
        for place in hand_written_imports():
            problems.append(f"{place}: hand-written P/Invoke; declare it with DNH_INTEROP_API instead")
        for problem in problems:
            print(problem, file=sys.stderr)
        return 1 if problems else 0

    OUTPUT.write_text(text, encoding="utf-8", newline="\n")
    print(f"wrote {OUTPUT.relative_to(ROOT).as_posix()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
