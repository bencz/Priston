"""PristonFieldSpawns on the Bamboo Forest (field 0) of tests/assets_test/Server.

Run from that directory with the tool's path as the only argument (CTest field-spawns).
"""

from __future__ import annotations

import math
import re
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOL = Path(sys.argv.pop(1)) if len(sys.argv) > 1 else None
POINT_MOST = 200


def read_points(path: Path) -> list[tuple[int, int]]:
    data = path.read_bytes()
    return [(x, z) for state, x, z in (struct.unpack_from("<iii", data, offset) for offset in range(0, len(data), 12))
            if state]


class FieldSpawnTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.TemporaryDirectory()
        folder = Path(cls.folder.name)
        cls.output = folder / "fore-3.spp"
        cls.again = folder / "again.spp"
        cls.walk = folder / "walk.txt"
        cls.result = subprocess.run([str(TOOL), "0", str(cls.output), "--walk", str(cls.walk)], capture_output=True,
                                    text=True, timeout=300)
        if cls.result.returncode:
            raise RuntimeError(f"PristonFieldSpawns failed: {cls.result.stderr}")
        subprocess.run([str(TOOL), "0", str(cls.again)], capture_output=True, text=True, timeout=300, check=True)
        cls.points = read_points(cls.output)
        cls.anchors = []
        cls.walked = set()
        for line in cls.walk.read_text().splitlines():
            parts = line.split()
            if parts[0] == "anchor":
                cls.anchors.append((int(parts[1]), int(parts[2])))
            else:
                cls.walked.add((int(parts[0]) // 32, int(parts[1]) // 32))

    @classmethod
    def tearDownClass(cls):
        cls.folder.cleanup()

    def test_the_file_is_the_servers_and_repeats(self):
        self.assertEqual(self.result.returncode, 0, self.result.stderr)
        self.assertEqual(self.output.stat().st_size, POINT_MOST * 12)
        self.assertEqual(self.output.read_bytes(), self.again.read_bytes())
        self.assertGreater(len(self.points), 50)

    def test_a_bad_request_or_a_field_without_places_writes_nothing(self):
        folder = Path(self.folder.name)
        for arguments, code in ((["Stemple"], 2), (["0", "--grid", "32x"], 2), (["0", "--clear", "100000"], 1)):
            output = folder / "nothing.spp"
            result = subprocess.run([str(TOOL), arguments[0], str(output), *arguments[1:]], capture_output=True,
                                    text=True, timeout=300)
            self.assertEqual(result.returncode, code, arguments)
            self.assertFalse(output.exists(), arguments)

    def test_points_are_spaced_on_the_walk_away_from_the_arrivals(self):
        spacing = int(re.search(r"(\d+) apart", self.result.stdout).group(1))
        self.assertGreaterEqual(spacing, 250)
        for index, point in enumerate(self.points):
            self.assertIn((point[0] // 32, point[1] // 32), self.walked)
            self.assertTrue(all(math.dist(point, anchor) >= 600 for anchor in self.anchors))
            self.assertTrue(all(math.dist(point, other) >= spacing for other in self.points[index + 1:]))

    def test_the_walk_covers_the_original_points(self):
        # The field's own spawn points, placed in play: nearly all are within reach of the laid out ones.
        original = read_points(Path("GameServer/Field/fore-3.ase.spp"))
        near = [point for point in original if min(math.dist(point, laid) for laid in self.points) < 600]
        self.assertGreaterEqual(len(near) / len(original), 0.9)


if __name__ == "__main__":
    unittest.main()
