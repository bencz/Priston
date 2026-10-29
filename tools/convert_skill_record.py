#!/usr/bin/env python3
"""Converts character records from version 150 (16 skill slots) to 160 (20 skill slots).

Version 150 stored skill slots 1..15 at their own index and slot 16 at index 0 of each 16-entry array;
version 160 keeps slots 1..20 at index slot-1 (record.cpp RecordSkill). The fields after RECORD_SKILL move
16 bytes on, into the reserve at the end of sGAME_SAVE_INFO. Stop the server before running it.

Usage: convert_skill_record.py [--dry-run] <record.dat or directory>...
Directories are searched recursively for *.dat (userdata, userdata_backup, deleted).
"""

import argparse
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import character_record as record  # noqa: E402


OLD_VERSION = 150
OLD_SLOTS = 16
OLD_SKILL_INFO_SIZE = OLD_SLOTS * 4 + 4
GROWTH = record.SKILL_INFO_SIZE - OLD_SKILL_INFO_SIZE


def old_slot(index):
    return OLD_SLOTS if index == 0 else index


def convert(data):
    info = record.SAVE_INFO_START
    skill = info + record.SKILL_INFO_OFFSET
    end = info + record.SAVE_INFO_SIZE
    if any(data[end - GROWTH:end]):
        raise ValueError("the save reserve that version 160 takes is not empty")
    points = data[skill:skill + OLD_SLOTS]
    mastery = struct.unpack_from(f"<{OLD_SLOTS}H", data, skill + OLD_SLOTS)
    keys = data[skill + OLD_SLOTS * 3:skill + OLD_SLOTS * 4]
    select = data[skill + OLD_SLOTS * 4:skill + OLD_SKILL_INFO_SIZE]
    # Version 150's loader dropped index 0 when it had points but slot 15 had none: it predates slot 16.
    slot16_valid = not (points[0] > 0 and points[OLD_SLOTS - 1] == 0)

    new_points = bytearray(record.SKILL_SLOT_COUNT)
    new_mastery = [0] * record.SKILL_SLOT_COUNT
    new_keys = bytearray(record.SKILL_SLOT_COUNT)
    for index in range(OLD_SLOTS):
        slot = old_slot(index)
        if slot == OLD_SLOTS and not slot16_valid:
            continue
        new_points[slot - 1] = points[index]
        new_mastery[slot - 1] = mastery[index]
        new_keys[slot - 1] = keys[index]

    skill_info = bytes(new_points) + struct.pack(f"<{record.SKILL_SLOT_COUNT}H", *new_mastery) + bytes(new_keys) + bytes(select)
    tail = data[skill + OLD_SKILL_INFO_SIZE:end - GROWTH]
    converted = bytearray(data)
    converted[skill:end] = skill_info + tail
    record.write_u32(converted, info, record.RECORD_VERSION)
    return converted


def records(paths):
    for path in paths:
        if path.is_dir():
            yield from sorted(p for p in path.rglob("*.dat") if p.is_file())
        else:
            yield path


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("paths", nargs="+", type=Path)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    # Every file is validated and converted in memory first, so a bad file stops the run before any write.
    pending = []
    skipped = 0
    for path in records(args.paths):
        raw = path.read_bytes()
        if len(raw) >= 8 and record.read_i32(raw, 0) == 0 and record.read_u32(raw, 4) == 0:
            # InsertCharData's placeholder for a character that has not saved yet.
            skipped += 1
            continue
        data = record.read_record(path, version=None, character_codes=False)
        version = record.save_version(data)
        if version == record.RECORD_VERSION:
            skipped += 1
            continue
        if version != OLD_VERSION:
            raise ValueError(f"{path}: record version {version}; only {OLD_VERSION} converts")
        pending.append((path, convert(data)))

    for path, updated in pending:
        if args.dry_run:
            print(f"Would convert {path}")
            continue
        backup = record.replace_record(path, updated)
        record.read_record(path, character_codes=False)
        print(f"Converted {path}; version {OLD_VERSION} kept as {backup}")
    print(f"{len(pending)} converted, {skipped} empty or already at version {record.RECORD_VERSION}")


if __name__ == "__main__":
    main()
