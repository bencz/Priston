import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


TOOL = Path(__file__).resolve().parents[1] / "audit_source_inventory.py"


class SourceInventoryTests(unittest.TestCase):
    def run_inventory(self, root, entries):
        db = root / "compile_commands.json"
        db.write_text(json.dumps(entries))
        out = root / "report.json"
        subprocess.run([sys.executable, str(TOOL), "--root", str(root),
                        "--compile-commands", str(db), "--output", str(out)],
                       check=True)
        return {item["path"]: item for item in json.loads(out.read_text())["sources"]}

    def test_relative_duplicate_targets_and_raw_hash(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "src").mkdir()
            (root / "Shared").mkdir()
            payload = b'// not #include "fake.h"\nconst char* s = "// #ifdef _W_SERVER";\n'
            payload += b"\xff\x00\n"
            source = root / "src" / "transport.cpp"
            source.write_bytes(payload)
            entries = [
                {"directory": str(root), "file": "src/transport.cpp",
                 "output": "CMakeFiles/PristonClient.dir/src/transport.cpp.o"},
                {"directory": str(root), "file": "src/transport.cpp",
                 "output": "CMakeFiles/PristonServer.dir/src/transport.cpp.o"},
            ]
            report = self.run_inventory(root, entries)
            item = report["src/transport.cpp"]
            self.assertEqual(item["activity"], "active")
            self.assertEqual(item["target_membership"],
                             ["PristonClient", "PristonServer"])
            self.assertEqual(item["sha256"], hashlib.sha256(payload).hexdigest())
            self.assertEqual(item["compile_conditionals"], [])

    def test_header_is_not_inactive_and_comments_are_ignored(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "src").mkdir()
            (root / "Shared").mkdir()
            header = root / "Shared" / "protocol.hpp"
            header.write_text('/* #ifdef _W_SERVER */\nconst char* x = R"tag(#include "fake.h")tag";\n')
            source = root / "src" / "world.cpp"
            source.write_text('int world() { return 1; }\n')
            report = self.run_inventory(root, [{"directory": str(root), "file": "src/world.cpp"}])
            self.assertEqual(report["Shared/protocol.hpp"]["activity"],
                             "header-not-translation-unit")
            self.assertEqual(report["Shared/protocol.hpp"]["compile_conditionals"], [])

    def test_domain_sources_and_local_include_candidates(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "src/app").mkdir(parents=True)
            (root / "src/render/shaders/glsl").mkdir(parents=True)
            (root / "cmake").mkdir()
            source = root / "src/app/Frame.cpp"
            source.write_text('#include "Frame.h"\n#ifdef _W_SERVER\n#endif\n')
            (root / "src/app/Frame.h").write_text('#pragma once\n')
            (root / "src/render/shaders/glsl/world.glsl").write_text('void main() {}\n')
            (root / "cmake/GameSources.cmake").write_text(
                'set(SOURCES "${PROJECT_SOURCE_DIR}/src/app/Frame.cpp")\n')
            report = self.run_inventory(root, [{"directory": str(root), "file": str(source)}])
            item = report["src/app/Frame.cpp"]
            self.assertTrue(item["cmake_reference"])
            self.assertEqual(item["domain_suggestion"], "app")
            self.assertEqual(item["quoted_includes"], [{"include": "Frame.h",
                "local_candidates": ["src/app/Frame.h"]}])
            self.assertEqual(item["conditional_directives"], ["#ifdef _W_SERVER", "#endif"])
            self.assertEqual(report["src/render/shaders/glsl/world.glsl"]["activity"],
                             "shader-not-translation-unit")


if __name__ == "__main__":
    unittest.main()
