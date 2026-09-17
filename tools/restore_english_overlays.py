#!/usr/bin/env python3
"""Restore verified English names/dialogue after importing ZeroPT data.

Only copies text already present in bin/backup/Server. NPC names are reviewed
individually because several ZeroPT NPC files reuse an old filename for a
different character. Item names are copied only when non-name item definitions
match the backup exactly.
"""

import argparse
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]
CURRENT = ROOT / "bin/Server/GameServer"
BACKUP = ROOT / "bin/backup/Server/GameServer"
ENGLISH_NAME = re.compile(rb"^[ \t]*\*E_NAME\b", re.IGNORECASE)
ENGLISH_CHAT = re.compile(rb"^[ \t]*\*E_CHAT\b", re.IGNORECASE)
NAME_FIELDS = {
    b"*NAME", b"*E_NAME", b"*J_NAME", "*이름".encode("cp949"),
    "*연결파일".encode("cp949"),
}

# Checked against the name and role of the corresponding ZeroPT NPC.
VERIFIED_NPCS = {
    "acasia-store", "bcn02", "bcn04", "blesscatle-guard",
    "bridge-guard", "daemon", "derik", "desert-guard", "dungeon-keeper",
    "flypitcher-store", "force-master", "fury", "itempost",
    "mrcave-keeper", "navisko-civilian2", "navisko-dragoman",
    "navisko-equip", "navisko-magic", "navisko-store",
    "phillay-civilian1", "phillay-civilian2", "phillay-dragoman1",
    "phillay-guard1", "phillay-guard3", "phillay-imbue",
    "phillay-master", "phillay-store", "phillay-warehouse", "ray",
    "real_clanmaster", "ricarden-equip1", "ricarden-equip2",
    "ricarden-guard2", "ricarden-imbue", "ricarden-master",
    "ricarden-store", "ricarden-warehouse", "ruiden-civilian1",
    "ruiden-equip", "ruiden-magic", "ruiden-store", "sod_01", "sod_02",
    "sod_03", "sod_04", "sod_05", "tmcave-keeper", "wfzone",
    "yura-force-master", "yura-guard", "yura-guard1", "yura-guard2",
    "yura-store", "yura-warehouse",
}


def files_by_name(directory: Path, suffix: str) -> dict[str, Path]:
    return {path.name.lower(): path for path in directory.iterdir()
            if path.is_file() and path.suffix.lower() == suffix}


def gameplay_fields(path: Path) -> list[bytes]:
    fields = []
    for raw in path.read_bytes().splitlines():
        line = raw.strip()
        if not line or line.startswith(b"//"):
            continue
        if line.split(None, 1)[0].upper() in NAME_FIELDS:
            continue
        fields.append(b" ".join(line.split()).upper())
    return fields


def source_lines(path: Path, pattern: re.Pattern[bytes]) -> list[bytes]:
    return [line for line in path.read_bytes().splitlines()
            if pattern.match(line)]


def restore(target: Path, source: Path, include_chat: bool, apply: bool) -> bool:
    data = target.read_bytes()
    if source_lines(target, ENGLISH_NAME):
        return False
    names = source_lines(source, ENGLISH_NAME)
    if len(names) != 1:
        return False
    addition = names
    if include_chat and not source_lines(target, ENGLISH_CHAT):
        addition += source_lines(source, ENGLISH_CHAT)
    newline = b"\r\n" if b"\r\n" in data else b"\n"
    if apply:
        target.write_bytes(data.rstrip(b"\r\n") + newline +
                           newline.join(addition) + newline)
    return True


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--apply", action="store_true",
                        help="write verified English lines to bin/Server")
    args = parser.parse_args()
    restored = {"NPC": 0, "OpenItem": 0}

    for kind in restored:
        current = CURRENT / kind
        backup = BACKUP / kind
        if not current.is_dir() or not backup.is_dir():
            raise SystemExit(f"Missing current or backup {kind} assets")
        current_names = files_by_name(current / "name", ".zhoon")
        backup_names = files_by_name(backup / "name", ".zhoon")
        current_data = files_by_name(current, ".npc" if kind == "NPC" else ".txt")
        backup_data = files_by_name(backup, ".npc" if kind == "NPC" else ".txt")

        for key, target in current_names.items():
            source = backup_names.get(key)
            if not source:
                continue
            stem = target.stem.lower()
            if kind == "NPC":
                if stem not in VERIFIED_NPCS:
                    continue
            else:
                data_key = stem + ".txt"
                item = current_data.get(data_key)
                old_item = backup_data.get(data_key)
                if not item or not old_item or gameplay_fields(item) != gameplay_fields(old_item):
                    continue
            if restore(target, source, kind == "NPC", args.apply):
                restored[kind] += 1

    verb = "Restored" if args.apply else "Would restore"
    for kind, count in restored.items():
        print(f"{verb} {count} verified English {kind} overlays")


if __name__ == "__main__":
    main()
