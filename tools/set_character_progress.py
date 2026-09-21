#!/usr/bin/env python3
"""Safely update a legacy character record's level and class tier."""

import argparse
import os
from pathlib import Path
import re
import shutil
import struct
import tempfile
from datetime import datetime


HEADER_SIZE = 1776
CHARACTER_START = 16
CHARACTER_SIZE = 464
RECORD_CODE = 0x48470081
FORM_OFFSET = CHARACTER_START + 368
CHECKSUM_OFFSET = CHARACTER_START + CHARACTER_SIZE + 24

# These offsets are the stable 32-bit on-disk layout in LegacyRecordData.cpp.
FORM_FIELDS = (
    (96, 64), (184, 4), (188, 4), (192, 4), (196, 4), (200, 4),
    (204, 4), (184, 4), (208, 4), (212, 4), (216, 8), (224, 4),
    (228, 4), (232, 4), (236, 4), (240, 4), (244, 4), (248, 4),
    (252, 4), (256, 4), (260, 16), (276, 16), (292, 4), (296, 4),
    (300, 4), (316, 4), (320, 4), (324, 4), (336, 4), (388, 4),
)


def read_i32(data, offset):
    return struct.unpack_from("<i", data, offset)[0]


def read_u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def write_i32(data, offset, value):
    struct.pack_into("<i", data, offset, value)


def write_u32(data, offset, value):
    struct.pack_into("<I", data, offset, value)


def character_file_stem(path):
    # Some historical Linux backups used literal Windows separators in names.
    return Path(path.name.replace("\\", "/").split("/")[-1]).stem


def form_code(data):
    code = 0
    index = 10
    for offset, size in FORM_FIELDS:
        for byte in data[CHARACTER_START + offset:CHARACTER_START + offset + size]:
            signed = byte if byte < 128 else byte - 256
            code = (code + signed * ((index & 0x1FFF) + 1)) & 0xFFFFFFFF
            index += 1
    return code


def character_checksum(data):
    character = data[CHARACTER_START:CHARACTER_START + CHARACTER_SIZE]
    # The original checksum traverses the native 64-bit smCHAR_INFO. Its
    # transient pointer and trailing alignment bytes are zero after decode.
    native = character[:328] + bytes(8) + character[332:] + bytes(4)
    key = sum(native) & 0xFFFFFFFF
    return sum((key + index) * byte for index, byte in enumerate(native)) & 0xFFFFFFFF


def read_record(path):
    data = bytearray(path.read_bytes())
    if len(data) < HEADER_SIZE or read_u32(data, 4) != RECORD_CODE:
        raise ValueError(f"{path}: invalid character record header")
    name = data[CHARACTER_START:CHARACTER_START + 32].split(b"\0", 1)[0]
    if not name or not name.isascii() or name.decode("ascii").lower() != character_file_stem(path).lower():
        raise ValueError(f"{path}: character name does not match the filename")
    item_count = read_i32(data, 1764)
    data_size = read_i32(data, 1772)
    if not 0 <= item_count <= 200 or data_size < 0 or read_i32(data, 0) != HEADER_SIZE + data_size or len(data) < HEADER_SIZE + data_size:
        raise ValueError(f"{path}: invalid record size or item count")
    if read_u32(data, FORM_OFFSET) != form_code(data):
        raise ValueError(f"{path}: invalid character form code")
    if read_u32(data, CHECKSUM_OFFSET) != character_checksum(data):
        raise ValueError(f"{path}: invalid character checksum")
    return data


def experience_table():
    table = {}
    source = Path(__file__).resolve().parent.parent / "src/game/actors/progression/LevelTable.h"
    for line in source.read_text().splitlines():
        match = re.fullmatch(r"\s*(\d+)(?:ULL)?,\s*//\s*(\d+)\s*", line)
        if match:
            table[int(match.group(2))] = int(match.group(1))
    if len(table) < 151 or table[1] != 0:
        raise ValueError("incomplete level table")
    return table


def update_progress(data, level, tier, table):
    if level < 1 or level + 1 not in table or tier not in range(4):
        raise ValueError("level or class tier is outside the supported range")
    old_level = read_i32(data, CHARACTER_START + 184)
    if old_level < 1 or old_level + 1 not in table:
        raise ValueError("source character has an invalid level")
    old_experience = (read_i32(data, CHARACTER_START + 388) << 32) | read_u32(data, CHARACTER_START + 316)
    if not table[old_level] <= old_experience < table[old_level + 1]:
        raise ValueError("source character level and experience disagree")

    quest_log = read_u32(data, CHARACTER_START + CHARACTER_SIZE + 144)
    bonus = 5 * bool(quest_log & 1) + 5 * bool(quest_log & 4) + 5 * bool(quest_log & 8)
    if level >= 80 and quest_log & 64:
        bonus += (level - 79) * 2
    if level >= 90 and quest_log & 128:
        bonus += (level - 89) * 3
    spent = sum(abs(read_i32(data, CHARACTER_START + offset)) for offset in (188, 192, 196, 200, 204))
    state_points = 99 + (level - 1) * 5 + bonus - spent
    if state_points < 0:
        raise ValueError("allocated attributes exceed the target level's points")

    experience = table[level]
    write_i32(data, CHARACTER_START + 184, level)
    write_i32(data, CHARACTER_START + 316, (experience & 0xFFFFFFFF) - (1 << 32) if experience & 0x80000000 else experience & 0xFFFFFFFF)
    write_i32(data, CHARACTER_START + 388, experience >> 32)
    write_i32(data, CHARACTER_START + 320, min(table[level + 1], 0x7FFFFFFF))
    write_i32(data, CHARACTER_START + 336, state_points)
    write_u32(data, CHARACTER_START + 372, tier)
    write_u32(data, FORM_OFFSET, form_code(data))
    write_u32(data, CHECKSUM_OFFSET, character_checksum(data))
    return old_level, experience, state_points


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", type=Path)
    parser.add_argument("--restore-from", type=Path, help="valid record to preserve character data from")
    parser.add_argument("--level", type=int, required=True)
    parser.add_argument("--tier", type=int, required=True, help="class index, 0 through 3 (fourth class is 3)")
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    original = read_record(args.target)
    source = args.restore_from or args.target
    if character_file_stem(source).lower() != character_file_stem(args.target).lower():
        raise ValueError("source and target must have the same character name")
    updated = read_record(source)
    old_level, experience, state_points = update_progress(updated, args.level, args.tier, experience_table())
    if read_u32(updated, FORM_OFFSET) != form_code(updated) or read_u32(updated, CHECKSUM_OFFSET) != character_checksum(updated):
        raise ValueError("edited character did not pass checksum validation")
    print(f"{source}: level {old_level} -> {args.level}, class tier {args.tier + 1}, XP {experience}, free attributes {state_points}, items {read_i32(updated, 1764)}")
    if args.dry_run:
        return

    stamp = datetime.now().strftime("%Y%m%d-%H%M%S")
    backup = args.target.with_name(args.target.name + f".bak-{stamp}")
    if backup.exists():
        raise FileExistsError(backup)
    shutil.copy2(args.target, backup)
    descriptor, temporary = tempfile.mkstemp(prefix=args.target.name + ".", dir=args.target.parent)
    try:
        with os.fdopen(descriptor, "wb") as output:
            output.write(updated)
            output.flush()
            os.fsync(output.fileno())
        os.chmod(temporary, args.target.stat().st_mode)
        os.replace(temporary, args.target)
        directory = os.open(args.target.parent, os.O_DIRECTORY)
        try:
            os.fsync(directory)
        finally:
            os.close(directory)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)
    if read_record(args.target) != updated:
        raise ValueError("written record differs from verified data")
    print(f"Updated {args.target}; previous record saved as {backup} ({len(original)} bytes)")


if __name__ == "__main__":
    main()
