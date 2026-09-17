#!/usr/bin/env python3
"""Report missing Ricarten NPC definitions and client quest documents.

This reads the existing legacy assets; it does not copy or generate dialogue.
Run from any directory with: python3 tools/audit_ricarten_npc_assets.py
"""

from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]
SERVER = ROOT / "bin/Server"
CLIENT = ROOT / "bin/Client"
NPC_RECORD_SIZE = 504  # Original 32-bit .spc record, before native conversion.


def resolve_case_insensitive(root: Path, relative: str) -> Path | None:
    current = root
    for part in relative.replace("\\", "/").split("/"):
        if not part:
            continue
        if not current.is_dir():
            return None
        current = next((entry for entry in current.iterdir()
                        if entry.name.casefold() == part.casefold()), None)
        if current is None:
            return None
    return current if current.is_file() else None


def ricarten_npcs() -> list[str]:
    stage = resolve_case_insensitive(SERVER, "GameServer/Field/village-2.ase.spc")
    if stage is None:
        raise FileNotFoundError("Ricarten SPC file is missing")
    data = stage.read_bytes()
    if len(data) % NPC_RECORD_SIZE:
        raise ValueError(f"Unexpected SPC record length: {stage}")
    names = set()
    for offset in range(0, len(data), NPC_RECORD_SIZE):
        record = data[offset:offset + NPC_RECORD_SIZE]
        for match in re.finditer(rb"GameServer\\npc\\[^\x00]{1,90}\.npc", record, re.I):
            names.add(match.group().decode("ascii").replace("\\", "/"))
    return sorted(names, key=str.casefold)


def quest_documents() -> list[str]:
    source = (ROOT / "src/game/quests/sinQuest.cpp").read_bytes()
    paths = re.findall(rb'image\\\\Sinimage\\\\Quest\\\\[^"\r\n]+\.sin', source, re.I)
    return sorted({path.decode("ascii").replace("\\\\", "/")
                   for path in paths}, key=str.casefold)


def main() -> int:
    missing_npc = []
    missing_overlay = []
    for npc in ricarten_npcs():
        definition = resolve_case_insensitive(SERVER, npc)
        if definition is None:
            missing_npc.append(npc)
            continue
        data = definition.read_bytes()
        overlay = re.search(rb'name\\([^"\r\n]+)', data, re.I)
        if overlay:
            overlay_path = f"GameServer/NPC/name/{overlay.group(1).decode('ascii')}"
            if resolve_case_insensitive(SERVER, overlay_path) is None:
                missing_overlay.append(f"{npc} -> {overlay_path}")

    missing_docs = [path for path in quest_documents()
                    if resolve_case_insensitive(CLIENT, path) is None]
    for title, paths in (("Missing server NPC definitions", missing_npc),
                         ("Missing server NPC overlays", missing_overlay),
                         ("Missing client quest documents", missing_docs)):
        print(f"{title} ({len(paths)}):")
        for path in paths:
            print(f"  {path}")
    return 1 if missing_npc or missing_overlay or missing_docs else 0


if __name__ == "__main__":
    raise SystemExit(main())
