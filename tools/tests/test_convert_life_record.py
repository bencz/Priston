import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import character_record as record  # noqa: E402
import convert_life_record as convert  # noqa: E402

CONVERT = TOOLS / "convert_life_record.py"
VITALS = (1200, 32000, 300, 400, -5, 150)


def make_v160(name):
    """A version 160 record: the 464-byte character with its vitals as shorts, then the save info."""
    data_size = 4
    data = bytearray(convert.OLD_HEADER_SIZE + data_size)
    record.write_i32(data, 0, convert.OLD_HEADER_SIZE + data_size)
    record.write_u32(data, 4, record.RECORD_CODE)
    character = record.CHARACTER_START
    data[character:character + len(name)] = name.encode("ascii")
    record.write_i32(data, character + record.LEVEL_OFFSET, 80)
    struct.pack_into("<6h", data, character + record.LIFE_OFFSET, *VITALS)
    record.write_i32(data, character + 316, 777777)
    record.write_i32(data, character + 336, 42)
    record.write_u32(data, character + convert.OLD_CHARACTER_SIZE, convert.OLD_VERSION)
    record.write_i32(data, convert.OLD_DATA_SIZE_OFFSET, data_size)
    data[convert.OLD_HEADER_SIZE:] = b"\x01\x02\x03\x04"
    return data


class ConvertLifeRecordTests(unittest.TestCase):
    def test_vitals_widen_and_the_rest_moves_on(self):
        converted = convert.convert(make_v160("Panzer"))
        character = record.CHARACTER_START
        self.assertEqual(len(converted), record.HEADER_SIZE + 4)
        self.assertEqual(record.read_i32(converted, 0), record.HEADER_SIZE + 4)
        self.assertEqual(struct.unpack_from("<6i", converted, character + record.LIFE_OFFSET), VITALS)
        self.assertEqual(record.read_i32(converted, character + record.EXPERIENCE_OFFSET), 777777)
        self.assertEqual(record.read_i32(converted, character + record.STATE_POINT_OFFSET), 42)
        self.assertEqual(record.save_version(converted), record.RECORD_VERSION)
        self.assertEqual(record.read_i32(converted, record.DATA_SIZE_OFFSET), 4)
        self.assertEqual(converted[record.HEADER_SIZE:], b"\x01\x02\x03\x04")
        self.assertEqual(record.read_u32(converted, record.FORM_OFFSET), record.form_code(converted))
        self.assertEqual(record.read_u32(converted, record.CHECKSUM_OFFSET), record.character_checksum(converted))

    def test_the_tool_converts_once_and_keeps_a_backup(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "Panzer.dat"
            path.write_bytes(make_v160("Panzer"))
            (Path(folder) / "Empty.dat").write_bytes(bytes(16))
            first = subprocess.run([sys.executable, str(CONVERT), folder], capture_output=True, text=True, check=True)
            self.assertIn("1 converted, 1 empty", first.stdout)
            record.read_record(path)
            self.assertEqual(len(list(Path(folder).glob("Panzer.dat.bak-*"))), 1)
            second = subprocess.run([sys.executable, str(CONVERT), folder], capture_output=True, text=True, check=True)
            self.assertIn("0 converted, 2 empty or already", second.stdout)

    def test_another_version_stops_the_run(self):
        with tempfile.TemporaryDirectory() as folder:
            data = make_v160("Mago")
            record.write_u32(data, record.CHARACTER_START + convert.OLD_CHARACTER_SIZE, 150)
            (Path(folder) / "Mago.dat").write_bytes(data)
            result = subprocess.run([sys.executable, str(CONVERT), folder], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("neither a version 160 nor a version 170 record", result.stderr)

    def test_an_old_record_holding_the_new_version_number_still_converts(self):
        data = make_v160("Arqueira")
        record.write_u32(data, record.SAVE_INFO_START, record.RECORD_VERSION)
        self.assertTrue(convert.is_old(data))
        self.assertFalse(convert.is_current(data))
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "Arqueira.dat"
            path.write_bytes(data)
            result = subprocess.run([sys.executable, str(CONVERT), folder], capture_output=True, text=True, check=True)
            self.assertIn("1 converted", result.stdout)
            self.assertEqual(struct.unpack_from("<6i", path.read_bytes(), record.CHARACTER_START + record.LIFE_OFFSET),
                             VITALS)


class RecordCodeTests(unittest.TestCase):
    def test_codes_match_the_server(self):
        """tests/CharacterRecordTests.cpp decodes the same bytes and checks the same two values."""
        data = bytearray(record.HEADER_SIZE)
        for index in range(record.CHARACTER_SIZE):
            data[record.CHARACTER_START + index] = (index * 37 + 11) & 0xFF
        pointer = record.CHARACTER_START + record.POINTER_OFFSET
        data[pointer:pointer + 4] = bytes(4)
        self.assertEqual(record.character_checksum(data), 0xD8C86A10)
        self.assertEqual(record.form_code(data), 0xFFFEEAA2)


if __name__ == "__main__":
    unittest.main()
