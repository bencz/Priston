#!/usr/bin/env python3
"""Converts character records from version 160 to 170: life, mana and stamina widen from shorts to ints.

Version 160 held the six values (current and maximum of each) as shorts at character offset 292; version 170 holds
them as ints, so every later byte of the record moves 12 bytes on (src/serialization/LegacyRecordData.cpp). The form
code and checksum cover the widened fields and are written again. Stop the server before running it.

Usage: convert_life_record.py [--dry-run] <record.dat or directory>...
Directories are searched recursively for *.dat (userdata, userdata_backup, deleted).
"""

import argparse
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import character_record as record  # noqa: E402


OLD_VERSION = 160
OLD_CHARACTER_SIZE = 464
OLD_HEADER_SIZE = 1776
OLD_DATA_SIZE_OFFSET = record.CHARACTER_START + OLD_CHARACTER_SIZE + record.SAVE_INFO_SIZE + record.THROW_ITEM_SIZE + 12
VITALS = 6


def old_version(data):
    return record.read_u32(data, record.CHARACTER_START + OLD_CHARACTER_SIZE)


def is_old(data):
    return (len(data) >= OLD_HEADER_SIZE and old_version(data) == OLD_VERSION
            and record.read_i32(data, 0) == OLD_HEADER_SIZE + record.read_i32(data, OLD_DATA_SIZE_OFFSET))


def is_current(data):
    return (len(data) >= record.HEADER_SIZE and record.save_version(data) == record.RECORD_VERSION
            and record.read_i32(data, 0) == record.HEADER_SIZE + record.read_i32(data, record.DATA_SIZE_OFFSET))


def convert(data):
    data_size = record.read_i32(data, OLD_DATA_SIZE_OFFSET)
    if record.read_i32(data, 0) != OLD_HEADER_SIZE + data_size or len(data) < OLD_HEADER_SIZE + data_size:
        raise ValueError("the record size does not match its data")
    vitals_start = record.CHARACTER_START + record.LIFE_OFFSET
    vitals = struct.unpack_from(f"<{VITALS}h", data, vitals_start)
    converted = bytearray(data[:vitals_start] + struct.pack(f"<{VITALS}i", *vitals) + data[vitals_start + VITALS * 2:])
    record.write_i32(converted, 0, record.HEADER_SIZE + data_size)
    record.write_u32(converted, record.SAVE_INFO_START, record.RECORD_VERSION)
    record.write_u32(converted, record.FORM_OFFSET, record.form_code(converted))
    record.write_u32(converted, record.CHECKSUM_OFFSET, record.character_checksum(converted))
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

    # Every file is converted and validated in memory first, so a bad file stops the run before any write.
    pending = []
    skipped = 0
    for path in records(args.paths):
        raw = bytearray(path.read_bytes())
        if len(raw) >= 8 and record.read_i32(raw, 0) == 0 and record.read_u32(raw, 4) == 0:
            # InsertCharData's placeholder for a character that has not saved yet.
            skipped += 1
            continue
        if len(raw) < OLD_HEADER_SIZE or record.read_u32(raw, 4) != record.RECORD_CODE:
            raise ValueError(f"{path}: invalid character record header")
        old, current = is_old(raw), is_current(raw)
        if old == current:
            raise ValueError(f"{path}: neither a version {OLD_VERSION} nor a version {record.RECORD_VERSION} record"
                             if not old else f"{path}: reads as both version {OLD_VERSION} and {record.RECORD_VERSION}")
        if current:
            skipped += 1
            continue
        pending.append((path, convert(raw)))

    for path, updated in pending:
        if args.dry_run:
            print(f"Would convert {path}")
            continue
        backup = record.replace_record(path, updated)
        record.read_record(path)
        print(f"Converted {path}; version {OLD_VERSION} kept as {backup}")
    print(f"{len(pending)} converted, {skipped} empty or already at version {record.RECORD_VERSION}")


if __name__ == "__main__":
    main()
