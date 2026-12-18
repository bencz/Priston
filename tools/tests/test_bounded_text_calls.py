"""No new unbounded text copy: lstrcpy, lstrcat, strcpy, strcat, wsprintf and sprintf stay only where a pointer
destination still needs them.

Text into an array goes through core/text/BoundedText.h (Copy, Append, std::snprintf with Capacity). The calls left
write through a pointer parameter or live in code that is being removed; a file may only lose them.
"""
from __future__ import annotations

import re
import subprocess
import unittest
from pathlib import Path

REPOSITORY = Path(__file__).resolve().parents[2]
CALL = re.compile(rb"(?:(?<![\w.:>])|(?<=std::))(lstrcpy|lstrcat|strcpy|strcat|wsprintf|sprintf)\s*\(")
ALLOWED = {
    "src/Server/DllServer.cpp": 110,
    "src/Server/Svr_Damge.cpp": 2,
    "src/app/config/fileread.cpp": 8,
    "src/app/sinSubMain.cpp": 1,
    "src/app/sinUtil.cpp": 4,
    "src/assets/models/checkname.h": 4,
    "src/game/social/clan/services/isaocheck.cpp": 11,
    "src/game/social/clan/tjclan.cpp": 1,
    "src/game/social/clan/tjclan.h": 1,
    "src/game/world/field.cpp": 2,
    "src/network/dispatch/netplay.cpp": 7,
    "src/presentation/ui/help/sinHelp.cpp": 3,
    "src/presentation/ui/party/HoParty.cpp": 3,
    "src/presentation/ui/party/HoParty.h": 1,
}


def code_positions(data: bytes) -> bytearray:
    """1 where a byte is code, 0 inside comments and string or character literals (CP949 aware)."""
    mask = bytearray(len(data))
    i, n = 0, len(data)
    while i < n:
        pair = data[i:i + 2]
        if pair == b"//":
            while i < n and data[i] != 0x0A:
                i += 1
            continue
        if pair == b"/*":
            end = data.find(b"*/", i + 2)
            i = n if end < 0 else end + 2
            continue
        if data[i] in (0x22, 0x27):
            quote = data[i]
            i += 1
            while i < n and data[i] != quote and data[i] != 0x0A:
                i += 2 if data[i] == 0x5C or data[i] >= 0x81 else 1
            i += 1
            continue
        mask[i] = 1
        i += 2 if data[i] >= 0x81 else 1
    return mask


def unbounded_calls(data: bytes) -> int:
    mask = code_positions(data)
    return sum(1 for match in CALL.finditer(data) if mask[match.start()])


class BoundedTextCallTests(unittest.TestCase):
    def test_no_file_gains_an_unbounded_copy(self):
        listed = subprocess.run(["git", "ls-files", "-z", "src"], cwd=REPOSITORY, capture_output=True, check=True)
        found = {}
        for name in listed.stdout.decode("utf-8").split("\0"):
            if not name.endswith((".c", ".cpp", ".h", ".inl")) or "/win32_compat/" in name or "/third_party/" in name:
                continue
            count = unbounded_calls((REPOSITORY / name).read_bytes())
            if count:
                found[name] = count
        grown = {name: count for name, count in found.items() if count > ALLOWED.get(name, 0)}
        self.assertEqual(grown, {}, "use Priston::Text::Copy/Append or std::snprintf with Capacity")

    def test_comments_and_literals_do_not_count(self):
        self.assertEqual(unbounded_calls(b'// lstrcpy(a, b);\n/* wsprintf(a, "x"); */\nchar s[] = "strcpy(";\n'), 0)
        self.assertEqual(unbounded_calls(b"lstrcpy(a, b); x.wsprintf(c); std::strcpy(d, e); snprintf(f, 2, g);\n"), 2)


if __name__ == "__main__":
    unittest.main()
