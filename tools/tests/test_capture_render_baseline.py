import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOL = Path(__file__).resolve().parents[1] / "capture_render_baseline.py"


class CaptureBaselineTests(unittest.TestCase):
    def test_manifest_hashes_files_and_exclusive_output(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            files = {name: root / name for name in ("metrics.csv", "game.bin", "ptReg", "a.smd")}
            files["metrics.csv"].write_bytes(b"frame,fps\n1,60\n")
            files["game.bin"].write_bytes(b"binary-secret-looking-content")
            files["ptReg"].write_bytes(b"configuration")
            files["a.smd"].write_bytes(b"asset")
            output = root / "manifest.json"
            command = [sys.executable, str(TOOL), "--output", str(output),
                       "--metrics", str(files["metrics.csv"]), "--binary", str(files["game.bin"]),
                       "--config", str(files["ptReg"]), "--asset", str(files["a.smd"]),
                       "--scene", "baseline scene", "--entity-count", "100"]
            subprocess.run(command, check=True)
            manifest = json.loads(output.read_text())
            self.assertEqual(manifest["measurements"]["sha256"],
                             hashlib.sha256(files["metrics.csv"].read_bytes()).hexdigest())
            self.assertEqual(manifest["binary"]["filesize"], len(b"binary-secret-looking-content"))
            self.assertEqual(manifest["entity_count"], 100)
            self.assertNotIn("binary-secret-looking-content", output.read_text())
            result = subprocess.run(command, text=True, capture_output=True)
            self.assertNotEqual(result.returncode, 0)


if __name__ == "__main__":
    unittest.main()
