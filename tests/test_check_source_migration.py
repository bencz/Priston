import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


TOOL = Path(__file__).resolve().parents[1] / "tools" / "check_source_migration.py"


def entry(root, source, target, definitions=()):
    command = ["c++"] + ["-D" + definition for definition in definitions]
    command += ["-o", "CMakeFiles/%s.dir/%s.o" % (target, source), "-c", str(root / source)]
    return {"directory": str(root), "file": str(root / source), "command": " ".join(command)}


class SourceMigrationTests(unittest.TestCase):
    def compare(self, before, after, mapping=None, allow_new=()):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            before_path = root / "before.json"
            after_path = root / "after.json"
            map_path = root / "map.json"
            before_path.write_text(json.dumps(before))
            after_path.write_text(json.dumps(after))
            map_path.write_text(json.dumps(mapping or {}))
            command = [sys.executable, str(TOOL), "--root", str(root), "--before", str(before_path),
                       "--after", str(after_path), "--map", str(map_path)]
            for path in allow_new:
                command += ["--allow-new", path]
            run = subprocess.run(command, text=True, capture_output=True)
            return run, json.loads(run.stdout)

    def test_mapping_preserves_duplicate_target_membership_and_definitions(self):
        root = Path("/repo")
        before = [entry(root, "src/RenderOld.cpp", "PristonClient", ("PRISTON_RENDER_OPENGL=1",)),
                  entry(root, "src/RenderOld.cpp", "PristonClient", ("PRISTON_RENDER_OPENGL=1",)),
                  entry(root, "src/RenderOld.cpp", "PristonServer", ("_W_SERVER=1",))]
        after = [entry(root, "src/RenderNew.cpp", "PristonClient", ("PRISTON_RENDER_OPENGL=1",)),
                 entry(root, "src/RenderNew.cpp", "PristonClient", ("PRISTON_RENDER_OPENGL=1",)),
                 entry(root, "src/RenderNew.cpp", "PristonServer", ("_W_SERVER=1",))]
        run, report = self.compare(before, after, {"src/RenderOld.cpp": "src/RenderNew.cpp"})
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertTrue(report["ok"])

    def test_duplicate_count_is_detected(self):
        root = Path("/repo")
        before = [entry(root, "src/A.cpp", "Client"), entry(root, "src/A.cpp", "Client")]
        run, report = self.compare(before, [entry(root, "src/A.cpp", "Client")])
        self.assertNotEqual(run.returncode, 0)
        self.assertTrue(report["missing"])
        self.assertTrue(report["changed_membership"])

    def test_missing_source_is_detected(self):
        root = Path("/repo")
        run, report = self.compare([entry(root, "src/A.cpp", "Client")], [])
        self.assertNotEqual(run.returncode, 0)
        self.assertEqual(report["missing"][0]["before_source"], "src/A.cpp")

    def test_wrong_role_definition_is_detected(self):
        root = Path("/repo")
        before = [entry(root, "src/A.cpp", "Client", ("PRISTON_RENDER_OPENGL=1",))]
        after = [entry(root, "src/A.cpp", "Client", ("_W_SERVER=1",))]
        run, report = self.compare(before, after)
        self.assertNotEqual(run.returncode, 0)
        self.assertTrue(report["changed_role_definitions"])

    def test_reassigned_target_and_explicit_new_source_are_handled(self):
        root = Path("/repo")
        before = [entry(root, "src/A.cpp", "Client")]
        after = [entry(root, "src/A.cpp", "Server"), entry(root, "src/New.cpp", "Client")]
        run, report = self.compare(before, after, allow_new=("src/New.cpp",))
        self.assertNotEqual(run.returncode, 0)
        self.assertTrue(report["changed_membership"])
        self.assertEqual(report["allowed_new"][0]["source"], "src/New.cpp")

    def test_mapping_source_must_exist_in_before_database(self):
        root = Path("/repo")
        run, report = self.compare([entry(root, "src/A.cpp", "Client")],
                                   [entry(root, "src/A.cpp", "Client")],
                                   {"src/Missing.cpp": "src/New.cpp"})
        self.assertNotEqual(run.returncode, 0)
        self.assertTrue(report["mapping_errors"])


if __name__ == "__main__":
    unittest.main()
