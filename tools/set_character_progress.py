#!/usr/bin/env python3
"""Safely update a character record's level and class tier."""

import argparse
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from character_record import (  # noqa: E402
    ATTRIBUTE_OFFSETS, CHANGE_JOB_OFFSET, CHARACTER_START, CHECKSUM_OFFSET, EXPERIENCE_HIGH_OFFSET, EXPERIENCE_OFFSET,
    FORM_OFFSET, ITEM_COUNT_OFFSET, LEVEL_OFFSET, LEVEL_QUEST_LOG_OFFSET, NEXT_EXPERIENCE_OFFSET, SAVE_INFO_START,
    STATE_POINT_OFFSET, character_checksum, character_file_stem, form_code, read_i32, read_record, read_u32,
    replace_record, write_i32, write_u32,
)

TIER_COUNT = 5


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
    if level < 1 or level + 1 not in table or tier not in range(TIER_COUNT):
        raise ValueError("level or class tier is outside the supported range")
    old_level = read_i32(data, CHARACTER_START + LEVEL_OFFSET)
    if old_level < 1 or old_level + 1 not in table:
        raise ValueError("source character has an invalid level")
    old_experience = ((read_i32(data, CHARACTER_START + EXPERIENCE_HIGH_OFFSET) << 32) |
                      read_u32(data, CHARACTER_START + EXPERIENCE_OFFSET))
    if not table[old_level] <= old_experience < table[old_level + 1]:
        raise ValueError("source character level and experience disagree")

    quest_log = read_u32(data, SAVE_INFO_START + LEVEL_QUEST_LOG_OFFSET)
    bonus = 5 * bool(quest_log & 1) + 5 * bool(quest_log & 4) + 5 * bool(quest_log & 8)
    if level >= 80 and quest_log & 64:
        bonus += (level - 79) * 2
    if level >= 90 and quest_log & 128:
        bonus += (level - 89) * 3
    spent = sum(abs(read_i32(data, CHARACTER_START + offset)) for offset in ATTRIBUTE_OFFSETS)
    state_points = 99 + (level - 1) * 5 + bonus - spent
    if state_points < 0:
        raise ValueError("allocated attributes exceed the target level's points")

    experience = table[level]
    write_i32(data, CHARACTER_START + LEVEL_OFFSET, level)
    write_i32(data, CHARACTER_START + EXPERIENCE_OFFSET,
              (experience & 0xFFFFFFFF) - (1 << 32) if experience & 0x80000000 else experience & 0xFFFFFFFF)
    write_i32(data, CHARACTER_START + EXPERIENCE_HIGH_OFFSET, experience >> 32)
    write_i32(data, CHARACTER_START + NEXT_EXPERIENCE_OFFSET, min(table[level + 1], 0x7FFFFFFF))
    write_i32(data, CHARACTER_START + STATE_POINT_OFFSET, state_points)
    write_u32(data, CHARACTER_START + CHANGE_JOB_OFFSET, tier)
    write_u32(data, FORM_OFFSET, form_code(data))
    write_u32(data, CHECKSUM_OFFSET, character_checksum(data))
    return old_level, experience, state_points


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", type=Path)
    parser.add_argument("--restore-from", type=Path, help="valid record to preserve character data from")
    parser.add_argument("--level", type=int, required=True)
    parser.add_argument("--tier", type=int, required=True, help="class index, 0 through 4 (fifth class is 4)")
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
    print(f"{source}: level {old_level} -> {args.level}, class tier {args.tier + 1}, XP {experience}, free attributes {state_points}, items {read_i32(updated, ITEM_COUNT_OFFSET)}")
    if args.dry_run:
        return

    backup = replace_record(args.target, updated)
    read_record(args.target)
    print(f"Updated {args.target}; previous record saved as {backup} ({len(original)} bytes)")


if __name__ == "__main__":
    main()
