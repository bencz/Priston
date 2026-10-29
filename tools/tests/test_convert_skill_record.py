import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import character_record as record  # noqa: E402

CONVERT = TOOLS / "convert_skill_record.py"
OLD_LEVEL_QUEST_LOG = 144


def make_v150(name, slot16=7, slot15=3):
    data = bytearray(record.HEADER_SIZE)
    record.write_i32(data, 0, record.HEADER_SIZE)
    record.write_u32(data, 4, record.RECORD_CODE)
    data[record.CHARACTER_START:record.CHARACTER_START + len(name)] = name.encode("ascii")
    record.write_i32(data, record.CHARACTER_START + 184, 80)
    info = record.SAVE_INFO_START
    record.write_u32(data, info, 150)
    skill = info + record.SKILL_INFO_OFFSET
    for index in range(16):
        data[skill + index] = index % 10 if index else slot16
        struct.pack_into("<H", data, skill + 16 + index * 2, 100 + index)
        data[skill + 48 + index] = 0x10 + index
    data[skill + 15] = slot15
    struct.pack_into("<2H", data, skill + 64, 4, 9)
    record.write_u32(data, info + OLD_LEVEL_QUEST_LOG, 0x48)
    record.write_u32(data, record.FORM_OFFSET, record.form_code(data))
    record.write_u32(data, record.CHECKSUM_OFFSET, record.character_checksum(data))
    return data


class ConvertSkillRecordTests(unittest.TestCase):
    def run_tool(self, *paths):
        return subprocess.run([sys.executable, str(CONVERT), *map(str, paths)], check=True,
                              capture_output=True, text=True).stdout

    def test_slots_move_to_their_index_and_fields_shift(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "7").mkdir()
            path = root / "7" / "Keeper.dat"
            path.write_bytes(make_v150("Keeper"))
            self.assertIn("1 converted", self.run_tool(root))
            data = record.read_record(path)
            skill = record.SAVE_INFO_START + record.SKILL_INFO_OFFSET
            points = list(data[skill:skill + 20])
            self.assertEqual(points[:14], [slot % 10 for slot in range(1, 15)])
            self.assertEqual(points[14:20], [3, 7, 0, 0, 0, 0])
            mastery = struct.unpack_from("<20H", data, skill + 20)
            self.assertEqual(mastery[15], 100)
            self.assertEqual(mastery[0], 101)
            self.assertEqual(data[skill + 60 + 15], 0x10)
            self.assertEqual(struct.unpack_from("<2H", data, skill + 80), (4, 9))
            self.assertEqual(record.read_u32(data, record.SAVE_INFO_START + record.LEVEL_QUEST_LOG_OFFSET), 0x48)
            self.assertEqual(len(list(root.rglob("Keeper.dat.bak-*"))), 1)
            self.assertIn("0 converted, 1 empty or already", self.run_tool(root))

    def test_new_character_placeholder_is_skipped(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "Fresh.dat"
            path.write_bytes(bytes(24576))
            self.assertIn("0 converted, 1 empty", self.run_tool(path))
            self.assertEqual(path.read_bytes(), bytes(24576))

    def test_slot16_without_slot15_is_dropped(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "Novice.dat"
            path.write_bytes(make_v150("Novice", slot16=5, slot15=0))
            self.run_tool(path)
            data = record.read_record(path)
            skill = record.SAVE_INFO_START + record.SKILL_INFO_OFFSET
            self.assertEqual(data[skill + 15], 0)
            self.assertEqual(struct.unpack_from("<H", data, skill + 20 + 30)[0], 0)

    def test_unlearned_slot16_keeps_its_mastery_and_key(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "Keys.dat"
            path.write_bytes(make_v150("Keys", slot16=0, slot15=0))
            self.run_tool(path)
            data = record.read_record(path)
            skill = record.SAVE_INFO_START + record.SKILL_INFO_OFFSET
            self.assertEqual(struct.unpack_from("<H", data, skill + 20 + 30)[0], 100)
            self.assertEqual(data[skill + 60 + 15], 0x10)

    def test_a_bad_file_stops_the_run_before_any_write(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            good = root / "Alpha.dat"
            good.write_bytes(make_v150("Alpha"))
            bad = make_v150("Beta")
            record.write_u32(bad, record.SAVE_INFO_START, 140)
            (root / "Beta.dat").write_bytes(bad)
            result = subprocess.run([sys.executable, str(CONVERT), str(root)], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(good.read_bytes(), bytes(make_v150("Alpha")))

    def test_unknown_version_is_refused(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "Odd.dat"
            data = make_v150("Odd")
            record.write_u32(data, record.SAVE_INFO_START, 140)
            path.write_bytes(data)
            result = subprocess.run([sys.executable, str(CONVERT), str(path)], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(path.read_bytes(), bytes(data))


if __name__ == "__main__":
    unittest.main()
