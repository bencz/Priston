"""Every tracked C/C++ source is ASCII or CP949, the code page the compiler reads them in (/source-charset:.949).

A UTF-8 file, with or without a byte order mark, compiles its non-ASCII string literals to '?' (C4566) and its
comments to noise; CP949 text that happens to be valid UTF-8 does not occur in practice.
"""
from __future__ import annotations

import subprocess
import unittest
from pathlib import Path

REPOSITORY = Path(__file__).resolve().parents[2]
SUFFIXES = (".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".inl")


def tracked_sources() -> list[Path]:
    listed = subprocess.run(["git", "ls-files", "-z"], cwd=REPOSITORY, capture_output=True, check=True).stdout
    return [REPOSITORY / name for name in listed.decode("utf-8").split("\0") if name.endswith(SUFFIXES)]


def problem(data: bytes) -> str | None:
    if data.startswith(b"\xef\xbb\xbf"):
        return "has a UTF-8 byte order mark"
    if all(byte < 0x80 for byte in data):
        return None
    try:
        data.decode("cp949")
    except UnicodeDecodeError as error:
        return f"is not CP949 ({error.reason} at byte {error.start})"
    try:
        data.decode("utf-8")
    except UnicodeDecodeError:
        return None
    return "is UTF-8, not CP949"


class SourceEncodingTests(unittest.TestCase):
    def test_sources_are_ascii_or_cp949(self):
        sources = tracked_sources()
        self.assertGreater(len(sources), 500)
        problems = [f"{path.relative_to(REPOSITORY)} {found}" for path in sources
                    if (found := problem(path.read_bytes()))]
        self.assertEqual(problems, [])

    def test_the_check_tells_the_encodings_apart(self):
        korean = "계급"
        self.assertIsNone(problem(b"int x;\n"))
        self.assertIsNone(problem(f"// {korean}\n".encode("cp949")))
        self.assertIsNotNone(problem(f"// {korean}\n".encode("utf-8")))
        self.assertIsNotNone(problem(b"\xef\xbb\xbfint x;\n"))
        self.assertIsNotNone(problem(b"// \xff\xff\n"))


if __name__ == "__main__":
    unittest.main()
