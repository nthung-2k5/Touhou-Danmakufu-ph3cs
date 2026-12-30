#!/usr/bin/env python3
"""Tests of tools/migrate_api.py: what it changes, what it leaves alone, and that its list of modules is the library's."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import migrate_api  # noqa: E402


class MigrateApi(unittest.TestCase):
    def test_module_list_is_the_library(self):
        library = ROOT / "data" / "game" / "script" / "stdlib"
        found = {path.stem: path.parent.name for path in library.rglob("*.lua")}
        self.assertEqual(found, migrate_api.MODULES)

    def test_csharp(self):
        for old, new in {
            "using Danmakufu.Host;": "using Danmakufu;",
            "global using static Danmakufu.Host.Stage;": "global using static Danmakufu.Stage;",
            "using L = Danmakufu.Host.Layers.Default;": "using L = Danmakufu.Layers.Default;",
            "var p = new Danmakufu.Host.PlayerChoice(a, b);": "var p = new Danmakufu.PlayerChoice(a, b);",
            "Danmakufu.Host.ScriptLoadContext.PathOf(a)": "Danmakufu.Host.ScriptLoadContext.PathOf(a)",
            'Load("Danmakufu.Host.dll", "Danmakufu.Host")': 'Load("Danmakufu.Host.dll", "Danmakufu.Host")',
            "using MyDanmakufu.HostTools;": "using MyDanmakufu.HostTools;",
        }.items():
            self.assertEqual(migrate_api.migrate_csharp(old), new)
            self.assertEqual(migrate_api.migrate_csharp(new), new, "a second run changes nothing")

    def test_luau(self):
        for old, new in {
            'require("@std/shot")': 'require("@std/bullets/shot")',
            "require('@std/framework_state')": "require('@std/internal/framework_state')",
            'require("@std/stgobject") require("@std/stages")': 'require("@std/game/stgobject") require("@std/game/stages")',
            'require("@std/unknown") require("./shot")': 'require("@std/unknown") require("./shot")',
        }.items():
            self.assertEqual(migrate_api.migrate_luau(old), new)
            self.assertEqual(migrate_api.migrate_luau(new), new, "a second run changes nothing")

    def test_folder(self):
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            (folder / "obj").mkdir()
            script = "\ufeffusing Danmakufu.Host;\r\n// 弾幕\r\nvar a = ScriptLoadContext.PathOf(b);\r\n".encode("utf-8")
            (folder / "A.cs").write_bytes(script)
            (folder / "obj" / "B.cs").write_bytes(script)
            (folder / "old.lua").write_bytes('require("@std/shot") -- 弾'.encode("cp932"))

            def run(*options: str) -> str:
                command = [sys.executable, "-I", "-X", "utf8", str(ROOT / "tools" / "migrate_api.py"), name, *options]
                return subprocess.run(command, check=True, capture_output=True, encoding="utf-8").stdout

            listed = run()
            self.assertIn("1 file(s) would change", listed)
            self.assertIn("A.cs: line 1", listed)
            self.assertIn("A.cs:3:", listed)
            self.assertIn("old.lua: is not UTF-8", listed)
            self.assertEqual((folder / "A.cs").read_bytes(), script)

            self.assertIn("1 file(s) changed", run("--write"))
            self.assertEqual((folder / "A.cs").read_bytes(), script.replace(b"Danmakufu.Host", b"Danmakufu"))
            self.assertEqual((folder / "obj" / "B.cs").read_bytes(), script)


if __name__ == "__main__":
    unittest.main()
