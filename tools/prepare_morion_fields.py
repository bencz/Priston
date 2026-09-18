#!/usr/bin/env python3
"""Install the original Morion areas alongside release invasion assets.

The archived area uses its own texture directory and server configuration keys.
Original and release files are never overwritten. Run without --apply to inspect
the installation; the installed game does not depend on the backup directory.
"""

import argparse
from pathlib import Path
import re


ORIGINAL = b"forever-fall"
ARCHIVE = b"morion-peace"
AREA_NAMES = ("forever-fall-02", "forever-fall-01", "pilai")


def relocate(data: bytes, suffix: str) -> bytes:
    # Equal-length paths preserve all offsets and name-blob lengths in SMD/SMB.
    assert len(ORIGINAL) == len(ARCHIVE)
    if suffix.lower() in (".smd", ".smb", ".ase"):
        data = re.sub(rb"(?i)field[\\/]forever-fall[\\/]",
                      lambda match: match[0][:6] + ARCHIVE + match[0][-1:], data)
    return data


def installation(backup_client: Path, backup_server: Path, client: Path, server: Path):
    source = backup_client / "Field/forever-fall"
    if not source.is_dir():
        raise ValueError(f"Original area assets not found: {source}")
    for area in AREA_NAMES:
        if not (source / (area + ".smd")).is_file():
            raise ValueError(f"Original stage not found: {area}")
    for root in (client, server):
        if not root.is_dir():
            raise ValueError(f"Runtime directory not found: {root}")
    files = {}
    configs = {p.name.lower(): p for p in (backup_server / "GameServer/Field").iterdir() if p.is_file()}
    for path in source.rglob("*"):
        if path.is_file() and path.suffix.lower() != ".db":
            data = relocate(path.read_bytes(), path.suffix)
            for root in (client, server):
                files[root / "Field/morion-peace" / path.relative_to(source)] = data
    for area in AREA_NAMES:
        for extension in ("spm", "spc", "spp"):
            filename = f"{area}.ASE.{extension}"
            path = configs.get(filename.lower())
            if path is None:
                if extension == "spc" or (area == "pilai" and extension == "spp"):
                    continue
                raise ValueError(f"Original area configuration not found: {filename}")
            files[server / "GameServer/Field/morion-peace" / filename] = path.read_bytes()
        for folder, name in (("map", area + ".tga"), ("title", area + "t.tga")):
            path = backup_client / "Field" / folder / name
            if path.is_file():
                files[client / "Field" / folder / ("morion-" + name)] = path.read_bytes()
    # Validate every destination before making changes. Re-running is idempotent.
    for path, data in files.items():
        if path.exists() and (not path.is_file() or path.read_bytes() != data):
            raise ValueError(f"Refusing to replace different existing content: {path}")
    return files


def main():
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--backup-client", type=Path, default=root / "bin/backup/Client")
    parser.add_argument("--backup-server", type=Path, default=root / "bin/backup/Server")
    parser.add_argument("--client", type=Path, default=root / "bin/Client")
    parser.add_argument("--server", type=Path, default=root / "bin/Server")
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    files = installation(args.backup_client, args.backup_server, args.client, args.server)
    pending = [(path, data) for path, data in files.items() if not path.exists()]
    print(f"{len(files)} files verified; {len(pending)} files to install ({sum(len(data) for _, data in pending)} bytes)")
    if args.apply:
        for path, data in pending:
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as output:
                output.write(data)
        print("Original areas installed; release invasion assets preserved.")


if __name__ == "__main__":
    main()
