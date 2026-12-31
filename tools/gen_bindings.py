#!/usr/bin/env python3
"""Generates the script bindings of the engine's C ABI: Luau functions and their editor definitions.

Scripts call back into the executor through the functions declared with DNH_INTEROP_API in
src/danmakufu/interop/*.hpp. Those headers are the single source of truth: this script reads them and
writes
  src/danmakufu/scripting/luau/LuauBindings.g.cpp                 one Luau C function per function, in the table `native`
  src/danmakufu/scripting/dotnet/DotNetBindings.g.cpp             hands every function's address to the managed host (Coral internal calls)
  extras/dotnet/src/Danmakufu.Host/Host/Native.g.cs               the managed side: one function-pointer field and one wrapper per function
  data/game/types/native.d.luau                                   the table `native` as Luau types, for the editor (luau-lsp)
  data/game/types/std/bullets/ds.luau                             the shot-graphic constants of data/game/script/stdlib/bullets/ds.lua, as a typed stub
  docs/scripting/luau/api/*.md                                    the reference of the standard library, from the typed stubs in data/game/types/std:
                                                                  an index (README.md) and one page per module, and globals.md from
                                                                  data/game/types/engine.d.luau
so a signature exists in one place only and cannot drift.

    gen_bindings.py            rewrite the generated files, and delete the reference pages of modules that are gone
    gen_bindings.py --check    fail if a generated file is out of date or left over, if an export is defined without a declaration, if
                               data/game/script/stdlib calls a native that does not exist, or if a library function in data/game/types/std has
                               no --- comment
                               (used by the `interop_bindings` test)

Every declaration has to fit on its own: `DNH_INTEROP_API <type> <Name>(<params>);`, with a comment before it rather than
after, and parameters from the small set of types below (anything else is an error, so it cannot silently go unmapped).
"""

from __future__ import annotations

import argparse
import re
import sys
import textwrap
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADERS = ROOT / "src" / "danmakufu" / "interop"
MANAGED_ONLY = {"StageRunInterop.hpp"}  # headers whose functions are for the managed host, not in the Luau table `native`
LUAU_OUTPUT = ROOT / "src" / "danmakufu" / "scripting" / "luau" / "LuauBindings.g.cpp"
DOTNET_CPP_OUTPUT = ROOT / "src" / "danmakufu" / "scripting" / "dotnet" / "DotNetBindings.g.cpp"
DOTNET_CS_OUTPUT = ROOT / "extras" / "dotnet" / "src" / "Danmakufu.Host" / "Host" / "Native.g.cs"
LUAU_TYPES_OUTPUT = ROOT / "data" / "game" / "types" / "native.d.luau"
LIBRARY_GROUPS = ["core", "game", "bullets", "draw", "ui", "engine", "math"]  # in the order of the reference
LIBRARY = ROOT / "data" / "game" / "script" / "stdlib"
DS_SOURCE = LIBRARY / "bullets" / "ds.lua"
STUBS = ROOT / "data" / "game" / "types" / "std"
DS_TYPES_OUTPUT = STUBS / "bullets" / "ds.luau"
API_DOC_FOLDER = ROOT / "docs" / "scripting" / "luau" / "api"

# C type -> (the type name it was mapped from, is a UTF-8 string)
SCALARS = {
    "void": ("void", False),
    "int32_t": ("int", False),
    "uint32_t": ("uint", False),
    "int64_t": ("long", False),
    "float": ("float", False),
    "double": ("double", False),
}
# Pointee types that may appear behind a pointer. Structs are described to scripts as tables.
POINTEES = {
    "int32_t": "int",
    "uint32_t": "uint",
    "int64_t": "long",
    "uint8_t": "byte",
    "float": "float",
    "double": "double",
    "danmakufu::stage::Event": "StgEvent",
}

DECLARATION = re.compile(r"DNH_INTEROP_API\s+([^;{()]*?)\s*\(([^)]*)\)\s*;", re.S)
DEFINITION = re.compile(r"^DNH_INTEROP_API\s+[^\n(]*?\b(\w+)\s*\([^)]*\)\s*\{", re.M)

class Param:
    def __init__(self, cs_type: str, name: str, is_string: bool, is_pointer: bool, c_base: str = ""):
        self.cs_type = cs_type
        self.name = name
        self.is_string = is_string
        self.is_pointer = is_pointer
        self.c_base = c_base  # the C type without const / pointer: 'int32_t', 'float', 'danmakufu::stage::Event' ...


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
            return Param("string", "", True, False, "char")
        if base in POINTEES:
            return Param(POINTEES[base] + "*", "", False, True, base)
        sys.exit(f"{where}: unsupported pointer type '{c_type}'")
    if base in SCALARS:
        return Param(SCALARS[base][0], "", False, False, base)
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


# ---- Luau ----
#
# A C pointer carries no size, so how each pointer parameter crosses into Luau is written down here, per function. A
# pointer parameter that is not listed makes the generation fail, so a new one cannot silently go unmapped.
#   ("out", N)                  a result of N values: returned after the function's own return value
#   ("list", size, per, cap)    a result buffer of `per` elements for each of up to `size` (a parameter, clamped to `cap`);
#                               the return value says how many `size` units were filled. Returned as one table.
#   ("events", size, per, cap)  the same, the elements being StgEvent records (tables with kind, hitType, objectId, a, b, x, y, value)
#   ("array", count, cap)       an array from a Luau table (nil = none); `count` is derived from it, so it is not a parameter
BUFFERS: dict[str, dict[str, tuple]] = {
    "Stg_GetEnemyIntersectionPosition": {"out2": ("out", 2)},
    "Stg_GetStgFrame": {"out4": ("out", 4)},
    "Stg_GetShotIdInCircle": {"out": ("list", "max", 1, 1 << 16)},
    "Stg_CrLaser_GetNode": {"out": ("out", 5)},
    "Dnh_Camera_GetPosition": {"out": ("out", 3)},
    "Dnh_Primitive_GetVertex": {"out": ("out", 7)},
    "Dnh_Primitive_SetVertexData": {"values": ("array", "count", 1 << 18)},
    "Dnh_Primitive_GetVertexData": {"out": ("list", "capacity", 1, 1 << 18)},
    "Dnh_Primitive_SetIndices": {"indices": ("array", "count", 1 << 20)},
    "Dnh_Primitive_GetIndices": {"out": ("list", "capacity", 1, 1 << 20)},
    "Dnh_Sprite_GetRects": {"out": ("out", 8)},
    "Stg_Object_GetLooks": {"out": ("out", 7)},
    "Dnh_Camera2D_Get": {"out": ("out", 5)},
    "Dnh_Camera2D_GetMatrix": {"out": ("out", 16)},
    "Dnh_Camera_GetAngles": {"out": ("out", 3)},
    "Dnh_Graphics_GetMonitorSize": {"out": ("out", 2)},
    "Dnh_Input_GetVirtualKeyMapping": {"out": ("out", 2)},
    "Dnh_Camera_GetMatrix": {"out": ("out", 16)},
    "Stg_Col_GetIntersectedEnemies": {"out": ("list", "max", 1, 1 << 16)},
    "Stg_Col_GetIntersectedShots": {"out": ("list", "max", 1, 1 << 16)},
    "Stg_GetAllEnemyId": {"out": ("list", "max", 1, 1 << 16)},
    "Stg_GetAllShotId": {"out": ("list", "max", 1, 1 << 16)},
    "Stg_GetAllItemId": {"out": ("list", "max", 1, 1 << 16)},
    "Stg_GetItemIdInCircle": {"out": ("list", "max", 1, 1 << 16)},
    "Stg_GetEnemyIntersectionPositions": {"out": ("list", "count", 2, 1 << 12)},
    "Stg_Replay_CopyFrames": {"out": ("list", "capacity", 1, 1 << 24)},
    "Stg_PatternShot_Fire": {"idsOut": ("list", "capacity", 1, 1 << 16)},
    "Stg_Fire": {"spec": ("array", "count", 1 << 16), "idsOut": ("list", "capacity", 1, 1 << 16)},
    "Stg_Emitter_Create": {"spec": ("array", "count", 1 << 16)},
    "Stg_Program_Bind": {"section": ("array", "count", 1 << 16)},
    "Stg_Program_CopyLastErrors": {"out": ("list", "capacity", 1, 1 << 20)},
    "Stg_ProgramGroup_Set": {"values": ("array", "count", 3)},
    "Stg_Replay_CopyProgramRecord": {"out": ("list", "capacity", 1, 1 << 24)},
    "Stg_Replay_CheckPrograms": {"record": ("array", "count", 1 << 24)},
    "Stg_ProgramGroup_Get": {"out": ("list", "capacity", 1, 3)},
    "Stg_Move_SetMotion": {"motion": ("array", "count", 1 << 12)},
    "Stg_DrainEvents": {"buffer": ("events", "capacity", 1, 1 << 16)},
    "Stg_PatternShot_AddTransform": {"params": ("array", "count", 16)},
    "Stg_PatternShot_SetTransform": {"params": ("array", "count", 16)},
    "Stg_Replay_Start": {"frames": ("array", "count", 1 << 24)},
    "Dnh_Shader_SetFloats": {"values": ("array", "count", 1024)},
    "Dnh_Shader_GetFloats": {"out": ("list", "capacity", 1, 1024)},
    "Dnh_Material_SetFloats": {"values": ("array", "count", 1024)},
    "Dnh_Material_GetFloats": {"out": ("list", "capacity", 1, 1024)},
    "Stg_GetShotDataInfo": {"out": ("out", 14)},
    "Stg_GetShotDataCircles": {"out": ("list", "max", 3, 1 << 10)},
    "Stg_Enemy_GetHitPositions": {"out": ("list", "max", 2, 1 << 12)},
    "Dnh_Texture_GetSize": {"out": ("out", 2)},
    "Dnh_System_CopyGameName": {"out": ("list", "capacity", 1, 1 << 12)},
    "Dnh_System_CopyArgument": {"out": ("list", "capacity", 1, 1 << 16)},
    "Dnh_Image_CopyEncoded": {"out": ("list", "capacity", 1, 1 << 26)},
}


def luau_read(param: Param, index: int) -> str:
    if param.is_string:
        return f"luau::checkCString(L, {index})"
    if param.c_base in ("float", "double"):
        return f"static_cast<{param.c_base}>(luaL_checknumber(L, {index}))"
    return f"luau::checkInteger<{param.c_base}>(L, {index})"


def luau_function(fn: Function) -> list[str]:
    specs = BUFFERS.get(fn.name, {})
    for p in fn.params:
        if p.is_pointer and p.name not in specs:
            sys.exit(f"{fn.header}: {fn.name}: pointer parameter '{p.name}' has no entry in BUFFERS")
    for name in specs:
        if not any(p.name == name for p in fn.params):
            sys.exit(f"BUFFERS lists '{name}' for {fn.name}, which has no such parameter")

    derived = {spec[1] for spec in specs.values() if spec[0] == "array"}  # counts that come from a table's length
    sizes = {spec[1]: spec for spec in specs.values() if spec[0] in ("list", "events")}

    out = [f"static int l_{fn.name}(lua_State *L) {{"]

    # the arguments Luau passes, in order
    index = 1
    for p in fn.params:
        if p.is_pointer and specs[p.name][0] in ("out", "list", "events"):
            continue
        if p.name in derived:
            continue
        if p.is_pointer:  # an array
            kind, count, cap = specs[p.name]
            out.append(f"  const std::vector<{p.c_base}> {p.name}Values = luau::readNumberArray<{p.c_base}>(L, {index}, {cap});")
        elif p.is_string:
            out.append(f"  const char *{p.name} = {luau_read(p, index)};")
        else:
            out.append(f"  const {p.c_base} {p.name} = {luau_read(p, index)};")
        index += 1

    # the buffers the C function fills
    for p in fn.params:
        if not p.is_pointer:
            continue
        spec = specs[p.name]
        if spec[0] == "out":
            out.append(f"  {p.c_base} {p.name}[{spec[1]}] = {{}};")
        elif spec[0] in ("list", "events"):
            _, size, per, cap = spec
            out.append(f"  const usize {size}Units = luau::clampBuffer({size}, {cap});")
            out.append(f"  std::vector<{p.c_base}> {p.name}({size}Units * {per});")

    def argument(p: Param) -> str:
        if p.is_pointer:
            spec = specs[p.name]
            if spec[0] == "array":
                return f"{p.name}Values.empty() ? nullptr : {p.name}Values.data()"
            return p.name if spec[0] == "out" else f"{p.name}.data()"
        if p.name in derived:
            return f"static_cast<{p.c_base}>({next(q.name for q in fn.params if q.is_pointer and specs[q.name][0] == 'array' and specs[q.name][1] == p.name)}Values.size())"
        if p.name in sizes:
            return f"static_cast<{p.c_base}>({p.name}Units)"
        return p.name

    call = f"{fn.name}({', '.join(argument(p) for p in fn.params)})"
    returns_void = fn.returns.c_base == "void"
    out.append(f"  {'' if returns_void else 'const ' + fn.returns.c_base + ' result = '}{call};")

    listed = [(p, specs[p.name]) for p in fn.params if p.is_pointer and specs[p.name][0] in ("list", "events")]
    fixed = [(p, specs[p.name]) for p in fn.params if p.is_pointer and specs[p.name][0] == "out"]
    if listed:
        p, spec = listed[0]
        push = "pushEvents" if spec[0] == "events" else "pushNumbers"
        out.append(f"  luau::{push}(L, {p.name}, static_cast<usize>(result) * {spec[2]});")
        out.append("  return 1;")
    else:
        pushed = 0
        if not returns_void:
            out.append("  lua_pushnumber(L, static_cast<double>(result));")
            pushed += 1
        for p, spec in fixed:
            for i in range(spec[1]):
                out.append(f"  lua_pushnumber(L, static_cast<double>({p.name}[{i}]));")
            pushed += spec[1]
        out.append(f"  return {pushed};")
    out.append("}")
    return out


def render_luau(functions: list[Function]) -> str:
    headers = sorted({fn.header for fn in functions})
    out = [
        "// <auto-generated>",
        "// Written by tools/gen_bindings.py from src/danmakufu/interop/*.hpp - do not edit by hand.",
        "// Declare the function with DNH_INTEROP_API in the C++ header and run the script.",
        "// </auto-generated>",
        '#include "danmakufu/scripting/luau/LuauBindings.hpp"',
        "",
        '#include "danmakufu/scripting/luau/LuauBindingSupport.hpp"',
        *[f'#include "danmakufu/interop/{h}"' for h in headers],
        "",
        "// The engine's C ABI as the Luau table `native`: native.Stg_GetShotCountAll() and so on. Numbers in, numbers out;",
        "// pointer parameters become tables or extra results (see tools/gen_bindings.py BUFFERS).",
        "namespace danmakufu {",
        "namespace {",
    ]
    for fn in functions:
        out.extend(luau_function(fn))
        out.append("")
    out.append("const NativeEntry INTEROP_NATIVES[] = {")
    for fn in functions:
        out.append(f'  {{"{fn.name}", l_{fn.name}}},')
    out.append("};")
    out.append("} // namespace")
    out.append("")
    out.append("Span<const NativeEntry> interopNatives() { return INTEROP_NATIVES; }")
    out.append("} // namespace danmakufu")
    return "\n".join(out) + "\n"


LUA_KEYWORDS = {
    "and", "break", "do", "else", "elseif", "end", "false", "for", "function", "if", "in", "local", "nil", "not", "or",
    "repeat", "return", "then", "true", "until", "while", "continue", "type", "export",
}


def luau_type_of(param: Param) -> str:
    return "string" if param.is_string else "number"


def luau_declaration(fn: Function) -> str:
    """`Name: (a: number, b: string) -> number` for the declaration file; follows what l_<Name> takes and returns."""
    specs = BUFFERS.get(fn.name, {})
    derived = {spec[1] for spec in specs.values() if spec[0] == "array"}

    args = []
    for p in fn.params:
        if p.is_pointer and specs[p.name][0] in ("out", "list", "events"):
            continue
        if p.name in derived:
            continue
        name = p.name + "_" if p.name in LUA_KEYWORDS else p.name
        if p.is_pointer:  # an array from a table, nil = none
            args.append(f"{name}: {{number}}?")
        else:
            args.append(f"{name}: {luau_type_of(p)}")

    listed = [spec for p in fn.params if p.is_pointer for spec in [specs[p.name]] if spec[0] in ("list", "events")]
    if listed:
        returns = "{StgEvent}" if listed[0][0] == "events" else "{number}"
    else:
        values = [] if fn.returns.c_base == "void" else ["number"]
        for p in fn.params:
            if p.is_pointer and specs[p.name][0] == "out":
                values += ["number"] * specs[p.name][1]
        returns = "()" if not values else values[0] if len(values) == 1 else "(" + ", ".join(values) + ")"
    return f"  {fn.name}: ({', '.join(args)}) -> {returns},"


def render_luau_types(functions: list[Function]) -> str:
    out = [
        "-- <auto-generated>",
        "-- Written by tools/gen_bindings.py from src/danmakufu/interop/*.hpp - do not edit by hand.",
        "-- The engine's C ABI as the table `native`, for the editor (luau-lsp definition file). Scripts normally use the",
        "-- library in script/stdlib rather than calling these directly.",
        "-- </auto-generated>",
        "",
        "-- What Stg_DrainEvents returns, one table per event",
        "export type StgEvent = { kind: number, hitType: number, objectId: number, a: number, b: number, x: number, y: number, value: number }",
        "",
        "declare native: {",
    ]
    header = None
    for fn in functions:
        if fn.header != header:
            if header is not None:
                out.append("")
            out.append(f"  -- ---- {fn.header}")
            header = fn.header
        out.append(luau_declaration(fn))
    out.append("}")
    return "\n".join(out) + "\n"


def render_ds_types() -> str:
    """The typed stub of @std/bullets/ds: the same names and numbers as the library file (so the editor completes DS.BALL_S_RED)."""
    constants = re.findall(r"^\s*([A-Z][A-Z0-9_]*) = (\d+),", DS_SOURCE.read_text(encoding="utf-8"), re.M)
    if not constants:
        sys.exit(f"no constants found in {DS_SOURCE}")
    out = [
        "--!strict",
        "-- The default shot graphics of script/default_system/Default_ShotData.toml: the DS_* constants of Default_ShotConst.txt without",
        "-- the prefix (DS.BALL_S_RED). Written by tools/gen_bindings.py from data/game/script/stdlib/bullets/ds.lua - do not edit by hand.",
        "--",
        "--     Shot.fireOne(boss.x, boss.y, { style = DS.BALL_S_RED, motion = Motion.linear { speed = 3, angle = 90 } })",
        "local DS = {",
    ]
    out += [f"  {name} = {value}," for name, value in constants]
    out += ["}", "", "return DS", ""]
    return "\n".join(out)


# ---- the library reference, from the typed stubs ----

def _balanced_end(lines: list[str], start: int) -> int:
    """Index of the line where the braces opened from `start` close."""
    depth = 0
    for i in range(start, len(lines)):
        depth += lines[i].count("{") - lines[i].count("}")
        if depth <= 0 and (i > start or "{" in lines[start]):
            return i
    return len(lines) - 1


def _split_signature(rest: str) -> tuple[str, str]:
    """'(a: number): Rect return nil :: any end' -> ('a: number', 'Rect')."""
    depth = 0
    for i, ch in enumerate(rest):
        depth += ch == "("
        depth -= ch == ")"
        if depth == 0:
            params, tail = rest[1:i], rest[i + 1:].strip()
            break
    else:
        return rest, ""
    tail = re.sub(r"\s+end\s*$", "", tail)
    tail = tail.split(" return ")[0].strip()
    return params, tail[1:].strip() if tail.startswith(":") else ""


def _split_top_level(text: str, separator: str) -> list[str]:
    """Splits at the separators that stand outside every bracket."""
    parts, depth, start = [], 0, 0
    for i, ch in enumerate(text):
        depth += ch in "({"
        depth -= ch in ")}"
        if depth == 0 and text.startswith(separator, i):
            parts.append(text[start:i])
            start = i + len(separator)
    return [part.strip() for part in parts + [text[start:]]]


def _call_signatures(kind: str) -> list[tuple[str, str]]:
    """The (parameters, result) of a function type, one for each overload of `(f) & (g)`; none if it is no function."""
    signatures = []
    for overload in _split_top_level(kind, " & "):
        if overload.startswith("((") and overload.endswith(")") and len(_split_top_level(overload, "->")) == 1:
            overload = overload[1:-1]
        parts = _split_top_level(overload, "->")
        if len(parts) < 2 or not (parts[0].startswith("(") and parts[0].endswith(")")):
            return []
        signatures.append((parts[0][1:-1], " -> ".join(parts[1:])))
    return signatures


def _comment_blocks(comments: list[str]) -> list[tuple[bool, list[str]]]:
    """A comment (its lines without the dashes) as blocks: (is it code, its lines). A line indented by three spaces or more is code;
    blank lines end a paragraph, and stay inside an example that goes on after them."""
    blocks: list[tuple[bool, list[str]]] = []
    blanks = 0
    for line in comments:
        if not line.strip():
            blanks += 1
            continue
        code = line.startswith("   ")
        if blocks and blocks[-1][0] == code and (code or not blanks):
            blocks[-1][1].extend([""] * blanks + [line.rstrip()])
        else:
            blocks.append((code, [line.rstrip()]))
        blanks = 0
    return [(code, textwrap.dedent("\n".join(lines)).split("\n") if code else [line.strip() for line in lines]) for code, lines in blocks]


def _escape_prose(text: str) -> str:
    """What markdown would take for a tag or an escape, shown as it is; code between backticks is left alone."""
    parts = re.split(r"(`[^`]*`)", text)
    return "".join(part if part.startswith("`") else part.replace("\\", "\\\\").replace("<", "&lt;") for part in parts)


def _render_blocks(blocks: list[tuple[bool, list[str]]]) -> str:
    return "\n\n".join("\n".join(["```lua", *lines, "```"]) if code else _escape_prose("\n".join(lines)) for code, lines in blocks)


def _member_doc(comments: list[str]) -> str:
    """The text of a function's `---` lines (without the dashes), as it follows the function in a list: the prose on one line, an
    example as a code block of the list item."""
    blocks = [(code, lines if code else [" ".join(lines)]) for code, lines in _comment_blocks(comments)]
    return "\n".join("    " + line if i and line else line for i, line in enumerate(_render_blocks(blocks).split("\n")))


def class_table_functions(lines: list[str]) -> list[tuple[int, str, str, list[tuple[str, str]], str]]:
    """The functions declared in the type of a class table, `Name = {} :: { fn: (...) -> ... }`, on its own (`local BossScene = ...`)
    or as a field of the module's table (`local Objects = { Mesh = ... }`): (line index, table, function, signatures, doc) each."""
    found = []
    owner = ""
    i = 0
    while i < len(lines):
        line = lines[i]
        if m := re.match(r"local ([A-Za-z0-9_]+) = \{$", line):
            owner = m.group(1) + "."
        elif line == "}":
            owner = ""
        m = re.match(r"(local |  )([A-Za-z0-9_]+) = \{\} :: \{(.*)$", line)
        if not m or (m.group(1) == "  " and not owner):
            i += 1
            continue

        table = (owner if m.group(1) == "  " else "") + m.group(2)
        end = i if m.group(3) else i + _balanced_end(["{"] + lines[i + 1:], 0)
        if end == i:
            members = [(i, part) for part in _split_top_level(m.group(3).rstrip(", ").removesuffix("}"), ",")]
        else:
            members = [(j, lines[j].strip()) for j in range(i + 1, end)]
        comments: list[str] = []
        for number, member in members:
            if member.startswith("---"):
                comments.append(lines[number].strip()[3:])
                continue
            if declared := re.match(r"([A-Za-z0-9_]+): (.*?),?$", member):
                if signatures := _call_signatures(declared.group(2)):
                    found.append((number, table, declared.group(1), signatures, _member_doc(comments)))
            comments = []
        i = end + 1
    return found


def module_intro(lines: list[str]) -> list[tuple[bool, list[str]]]:
    """The comment at the top of a stub, which says what the module is, as blocks (_comment_blocks)."""
    intro = []
    for line in lines[1:]:
        if not line.startswith("--") or line.startswith("---"):
            break
        intro.append(line[2:])
    return _comment_blocks(intro)


def first_sentence(intro: list[tuple[bool, list[str]]]) -> str:
    """The first paragraph of a module's comment up to its first full stop that is not inside code or brackets."""
    text = " ".join(next((lines for code, lines in intro if not code), []))
    code, depth = False, 0
    for i, c in enumerate(text):
        if c == "`":
            code = not code
        elif code:
            continue
        elif c in "([":
            depth += 1
        elif c in ")]":
            depth -= 1
        elif c == "." and depth <= 0 and text[i + 1:i + 2] in ("", " "):
            return _escape_prose(text[:i + 1])
    return _escape_prose(text)


def library_stubs() -> list[Path]:
    """The modules of the reference, sorted by name. What is in internal/ is there for the library itself."""
    return sorted((path for path in STUBS.rglob("*.luau") if path.parent.name != "internal"), key=lambda path: path.stem)


def module_name(path: Path) -> str:
    """The name a script requires the module of this stub by: "@std/bullets/shot"."""
    return "@std/" + path.relative_to(STUBS).with_suffix("").as_posix()


def render_module_doc(path: Path) -> str:
    lines = path.read_text(encoding="utf-8").splitlines()
    name = module_name(path)
    out = [f"# {name}", "", API_DOC_MARKER, "", "[Luau API reference](README.md)", "", f"`require(\"{name}\")`", ""]

    intro = module_intro(lines)
    if intro:
        out += [_render_blocks(intro), ""]

    functions, types, docs = [], [], []
    i = 0
    while i < len(lines):
        line = lines[i]
        if line.startswith("---"):
            docs.append(line[3:])
        elif line.startswith("function "):
            m = re.match(r"function ([A-Za-z0-9_]+)([.:])([A-Za-z0-9_]+)(\(.*)", line)
            if m:
                params, ret = _split_signature(m.group(4))
                functions.append((m.group(1), m.group(2), m.group(3), params, ret, _member_doc(docs)))
            docs = []
        elif line.startswith("export type "):
            end = _balanced_end(lines, i)
            head = line[len("export type "):].split("=", 1)
            members, member_docs = [], []
            for body in lines[i + 1:end]:
                stripped = body.strip()
                if stripped.startswith("---"):
                    member_docs.append(stripped[3:].strip())
                    continue
                m = re.match(r"([A-Za-z0-9_]+\??|\[string\]): (.*?),?$", stripped)
                if m:
                    members.append((m.group(1), m.group(2), _escape_prose(" ".join(member_docs))))
                member_docs = []
            summary = _render_blocks(_comment_blocks(docs))
            base = re.match(r"\s*([A-Za-z0-9_.]+) &", head[1]) if len(head) > 1 else None
            types.append((head[0].strip(), base.group(1) if base else "", summary, members))
            i = end
            docs = []
        elif line.strip() == "" or line.startswith("--"):
            if line.strip() == "":
                docs = []
        else:
            docs = []
        i += 1

    if name == "ds":
        constants = [line.strip().rstrip(",") for line in lines[lines.index("local DS = {") + 1:lines.index("}")]]
        out += ["| Name | Id |", "| --- | --- |", *("| `{}` | {} |".format(*c.split(" = ")) for c in constants), ""]

    if name == "enums":
        body = "\n".join(lines[lines.index("local Enums = {") + 1:lines.index("}")])
        out += ["```lua", "Enums = {", body, "}", "```", ""]

    class_functions = class_table_functions(lines)
    if functions or class_functions:
        out += ["## Functions", ""]
        for module, sep, fn, params, ret, doc in functions:
            out.append(f"- `{module}{sep}{fn}({params}){': ' + ret if ret and ret != '()' else ''}`" + (f" - {doc}" if doc else ""))
            if "\n" in doc:
                out.append("")  # (an example ends the item: the next one needs a blank line before it)
        for _, table, fn, signatures, doc in class_functions:
            calls = " or ".join(f"`{table}.{fn}({params}){': ' + ret if ret != '()' else ''}`" for params, ret in signatures)
            out.append(f"- {calls}" + (f" - {doc}" if doc else ""))
            if "\n" in doc:
                out.append("")
        out.append("")
    for type_name, base, summary, members in types:
        out += [f"## Type `{type_name}`" + (f" (also everything in `{base}`)" if base else ""), ""]
        if summary:
            out += [summary, ""]
        if members:
            out += ["| field | type | |", "| --- | --- | --- |"]
            for member, kind, doc in members:
                out.append(f"| `{member}` | `{kind.replace('|', chr(92) + '|')}` | {doc} |")
            out.append("")
    return "\n".join(out).rstrip("\n") + "\n"


ENGINE_TYPES = ROOT / "data" / "game" / "types" / "engine.d.luau"
API_DOC_MARKER = "<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->"


def render_globals_doc() -> str:
    """The page of what the engine adds to a script's world, from the definition file of the editor: a section per declaration, with the
    comment above it, and the members of a table with theirs."""
    lines = ENGINE_TYPES.read_text(encoding="utf-8").splitlines()
    out = ["# Luau globals", "", API_DOC_MARKER.replace("typed stubs in data/game/types/std", "definition file data/game/types/engine.d.luau")
           .replace("edit the stubs", "edit that file"), "", "[Luau API reference](README.md)", "",
           "What the engine adds to the language, there in every script without a `require`.", ""]
    globals_, types, comments = [], [], []
    i = 0
    while i < len(lines):
        line = lines[i]
        table = re.match(r"(?:declare (\w+): |type (\w+) = )\{$", line)
        simple = re.match(r"(?:declare function (\w+)(\(.*)|declare (\w+): (.+)|type (\w+) = (.+))$", line)
        if line.startswith("--"):
            comments.append(line[2:])
        elif table:
            members, docs = [], []
            i += 1
            while lines[i] != "}":
                body = lines[i].strip()
                if body.startswith("--"):
                    docs.append(body[2:].strip())
                elif m := re.match(r"(\w+): (.*?),?$", body):
                    members.append((m.group(1), m.group(2), _escape_prose(" ".join(docs))))
                    docs = []
                i += 1
            (globals_ if table.group(1) else types).append((table.group(1) or table.group(2), "", comments, members))
            comments = []
        elif simple:
            function, call, value, value_type, name, of = simple.groups()
            declaration = function + call if function else f"{value}: {value_type}" if value else f"type {name} = {of}"
            (types if name else globals_).append((function or value or name, declaration, comments, []))
            comments = []
        elif not line.strip():
            comments = []
        i += 1
    for kind, items in (("", globals_), ("Type ", types)):
        for name, declaration, docs, members in items:
            out += [f"## {kind}`{name}`", ""]
            if declaration:
                out += ["```lua", declaration, "```", ""]
            if docs:
                out += [_render_blocks(_comment_blocks(docs)), ""]
            if members:
                out += ["| name | type | |", "| --- | --- | --- |"]
                out += [f"| `{member}` | `{kind_.replace('|', chr(92) + '|')}` | {doc} |" for member, kind_, doc in members]
                out.append("")
    return "\n".join(out).rstrip("\n") + "\n"


def undocumented_functions() -> list[str]:
    """Every library function of the reference has a `---` line above it: the editor's tooltip and the reference come from it."""
    problems = []
    for path in sorted(STUBS.rglob("*.luau")):
        lines = path.read_text(encoding="utf-8").splitlines()
        for number, line in enumerate(lines, 1):
            if line.startswith("function ") and (number < 2 or not lines[number - 2].startswith("---")):
                name = line[len("function "):].split("(", 1)[0].split("<", 1)[0]
                problems.append(f"{path.relative_to(ROOT).as_posix()}:{number}: {name} has no --- comment above it")
        for index, table, fn, _, doc in class_table_functions(lines):
            if not doc and fn != "new":  # (what a class makes is told by its type)
                problems.append(f"{path.relative_to(ROOT).as_posix()}:{index + 1}: {table}.{fn} has no --- comment above it")
    return problems


def render_api_docs() -> list[tuple[Path, str]]:
    """The pages of the reference: the index, then one per module."""
    index = [
        "# Luau API reference",
        "",
        API_DOC_MARKER,
        "",
        "The standard library, `require(\"@std/<group>/<module>\")`, as the editor sees it: a page per module. The engine's own globals (`task`, `script`,",
        "`fs`, `io`, `yield`, ...) need no `require`: they are in [Luau globals](globals.md).",
    ]
    pages = []
    group = ""
    for path in sorted(library_stubs(), key=lambda path: (LIBRARY_GROUPS.index(path.parent.name), path.stem)):
        if path.parent.name != group:
            group = path.parent.name
            index += ["", f"## {group}", "", "| Module | What it is |", "| --- | --- |"]
        summary = first_sentence(module_intro(path.read_text(encoding="utf-8").splitlines())).replace("|", "\\|")
        index.append(f"| [{path.stem}]({path.stem}.md) | {summary} |")
        pages.append((API_DOC_FOLDER / f"{path.stem}.md", render_module_doc(path)))
    pages.append((API_DOC_FOLDER / "globals.md", render_globals_doc()))
    return [(API_DOC_FOLDER / "README.md", "\n".join(index) + "\n"), *pages]


def leftover_api_docs(pages: set[Path]) -> list[Path]:
    """The pages this script wrote for modules that are gone."""
    return [path for path in sorted(API_DOC_FOLDER.glob("*.md"))
            if path not in pages and API_DOC_MARKER in path.read_text(encoding="utf-8")]


# ---- .NET ----
#
# The managed host (extras/dotnet/src/Danmakufu.Host) calls the engine through function pointers. The executor hands each function's
# address to the host at start-up (Coral's "internal calls": a static field of the named type is set to the address), so
# nothing is exported from the executable and there is no P/Invoke name lookup. Each function gets
#   private static delegate* unmanaged[Cdecl]<...> Fn_<Name>;     set by the executor
#   internal static <ret> <Name>(<params>)                        what managed code calls; strings are UTF-8 encoded here
# The wrappers keep the signatures of the previous P/Invoke bindings (string, int*, ...), so framework code reads the same.

DOTNET_NATIVE_TYPE = "Danmakufu.Host.Native"

CS_KEYWORDS = {
    "abstract", "as", "base", "bool", "break", "byte", "case", "catch", "char", "checked", "class", "const", "continue",
    "decimal", "default", "delegate", "do", "double", "else", "enum", "event", "explicit", "extern", "false", "finally",
    "fixed", "float", "for", "foreach", "goto", "if", "implicit", "in", "int", "interface", "internal", "is", "lock", "long",
    "namespace", "new", "null", "object", "operator", "out", "override", "params", "private", "protected", "public",
    "readonly", "ref", "return", "sbyte", "sealed", "short", "sizeof", "stackalloc", "static", "string", "struct", "switch",
    "this", "throw", "true", "try", "typeof", "uint", "ulong", "unchecked", "unsafe", "ushort", "using", "virtual", "void",
    "volatile", "while",
}


def cs_ident(name: str) -> str:
    return "@" + name if name in CS_KEYWORDS else name


def cs_pointer_type(param: Param) -> str:
    """The type a parameter has in the function pointer: a string is the address of NUL-terminated UTF-8."""
    return "byte*" if param.is_string else param.cs_type


def render_dotnet_cpp(functions: list[Function]) -> str:
    headers = sorted({fn.header for fn in functions})
    out = [
        "// <auto-generated>",
        "// Written by tools/gen_bindings.py from src/danmakufu/interop/*.hpp - do not edit by hand.",
        "// Declare the function with DNH_INTEROP_API in the C++ header and run the script.",
        "// </auto-generated>",
        '#include "danmakufu/scripting/dotnet/DotNetBindings.hpp"',
        "",
        *[f'#include "danmakufu/interop/{h}"' for h in headers],
        "",
        "// Gives the managed host the address of every function of the engine's C ABI: each one is stored in the static field",
        f"// Fn_<Name> of {DOTNET_NATIVE_TYPE} (extras/dotnet/src/Danmakufu.Host/Host/Native.g.cs).",
        "namespace danmakufu {",
        "void registerDotNetNatives(Coral::ManagedAssembly &host) {",
    ]
    for fn in functions:
        out.append(f'  host.AddInternalCall("{DOTNET_NATIVE_TYPE}", "Fn_{fn.name}", reinterpret_cast<void *>(&{fn.name}));')
    out.append("  host.UploadInternalCalls();")
    out.append("}")
    out.append("} // namespace danmakufu")
    return "\n".join(out) + "\n"


def render_dotnet_cs(functions: list[Function]) -> str:
    out = [
        "// <auto-generated>",
        "// Written by tools/gen_bindings.py from src/danmakufu/interop/*.hpp - do not edit by hand.",
        "// Declare the function with DNH_INTEROP_API in the C++ header and run the script.",
        "// </auto-generated>",
        "using System.Runtime.CompilerServices;",
        "",
        "#pragma warning disable CS0649 // the Fn_ fields are assigned by the executor, through reflection",
        "",
        "namespace Danmakufu.Host;",
        "",
        "/// <summary>The engine's C ABI, as declared by the native Interop headers. The executor fills the <c>Fn_</c> fields before any script runs.</summary>",
        "internal static unsafe partial class Native",
        "{",
    ]
    header = ""
    for fn in functions:
        if fn.header != header:
            header = fn.header
            out.append(f"    // ---- {header}")

        ret = fn.returns.cs_type
        pointer_params = ", ".join([cs_pointer_type(p) for p in fn.params] + [ret])
        out.append(f"    private static delegate* unmanaged[Cdecl]<{pointer_params}> Fn_{fn.name};")

        wrapper_params = ", ".join(f"{p.cs_type} {cs_ident(p.name)}" for p in fn.params)
        args = ", ".join(f"p_{p.name}" if p.is_string else cs_ident(p.name) for p in fn.params)
        call = f"Fn_{fn.name}({args});" if ret == "void" else f"return Fn_{fn.name}({args});"
        out.append("    [MethodImpl(MethodImplOptions.AggressiveInlining)]")
        out.append(f"    internal static {ret} {fn.name}({wrapper_params})")
        out.append("    {")
        indent = "        "
        for p in fn.params:
            if p.is_string:
                out.append(f"{indent}fixed (byte* p_{p.name} = Utf8Z({cs_ident(p.name)}))")
                indent += "    "
        out.append(f"{indent}{call}")
        out.append("    }")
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
    """Exports defined in a .cpp without a declaration in the headers."""
    found = []
    for path in sorted(HEADERS.glob("*.cpp")):
        for match in DEFINITION.finditer(strip_comments(path.read_text(encoding="utf-8-sig"))):
            if match.group(1) not in declared:
                found.append(f"{path.name}: {match.group(1)} is defined but not declared in a header")
    # the exports of the other directories (stage/, script/ ... have none any more, but a new file might)
    for path in sorted((ROOT / "src").rglob("*.cpp")):
        if path.parent == HEADERS or path in (LUAU_OUTPUT, DOTNET_CPP_OUTPUT):  # (the generated bindings only call the exports)
            continue
        if "DNH_INTEROP_API" in path.read_text(encoding="utf-8-sig"):
            found.append(f"{path.relative_to(ROOT).as_posix()}: exports belong under src/danmakufu/interop/")
    return found


def unknown_natives(declared: set[str]) -> list[str]:
    """Natives the bundled Luau library calls that no header declares: a wrapper with a misspelt one fails only when a script uses it."""
    found = []
    for path in sorted(LIBRARY.rglob("*.lua")):
        for number, line in enumerate(path.read_text(encoding="utf-8-sig").splitlines(), 1):
            for name in re.findall(r"\bnative\.(\w+)", line):
                if name not in declared:
                    found.append(f"{path.relative_to(ROOT).as_posix()}:{number}: native.{name} does not exist")
    return found


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="verify instead of writing")
    args = parser.parse_args()

    functions = collect()
    luau_functions = [fn for fn in functions if fn.header not in MANAGED_ONLY]
    outputs = [
        (LUAU_OUTPUT, render_luau(luau_functions)),
        (DOTNET_CPP_OUTPUT, render_dotnet_cpp(functions)),
        (DOTNET_CS_OUTPUT, render_dotnet_cs(functions)),
        (LUAU_TYPES_OUTPUT, render_luau_types(luau_functions)),
        (DS_TYPES_OUTPUT, render_ds_types()),
        *render_api_docs(),
    ]
    leftovers = leftover_api_docs({path for path, _ in outputs})

    if args.check:
        declared = {fn.name for fn in functions}
        problems = undeclared_definitions(declared) + unknown_natives({fn.name for fn in luau_functions}) + undocumented_functions()
        for path, text in outputs:
            current = path.read_text(encoding="utf-8") if path.exists() else ""
            if current.replace("\r\n", "\n") != text:
                problems.append(f"{path.relative_to(ROOT).as_posix()} is out of date: run tools/gen_bindings.py")
        problems += [f"{path.relative_to(ROOT).as_posix()} is of a module that is gone: run tools/gen_bindings.py" for path in leftovers]
        for problem in problems:
            print(problem, file=sys.stderr)
        return 1 if problems else 0

    for path, text in outputs:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8", newline="\n")
        print(f"wrote {path.relative_to(ROOT).as_posix()}")
    for path in leftovers:
        path.unlink()
        print(f"deleted {path.relative_to(ROOT).as_posix()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
