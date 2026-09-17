#!/usr/bin/env python3
"""Capture hashes and environment metadata for a render baseline.

This tool never launches the game and never writes supplied artifacts.
"""
import argparse
import hashlib
import json
import platform
import subprocess
import sys
from pathlib import Path


def digest(path):
    h = hashlib.sha256()
    size = 0
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(chunk); size += len(chunk)
    return {"path": str(path), "filesize": size, "sha256": h.hexdigest()}


def git(root, *args):
    try:
        return subprocess.check_output(["git", "-C", str(root), *args],
                                       stderr=subprocess.DEVNULL, text=True).strip()
    except (OSError, subprocess.CalledProcessError):
        return None


def required_file(value, label):
    path = Path(value).resolve()
    if not path.is_file():
        raise SystemExit("%s must be an existing regular file: %s" % (label, value))
    return path


def main():
    parser = argparse.ArgumentParser(description="Write a render evidence manifest")
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--metrics", required=True, help="CSV measurements artifact")
    parser.add_argument("--binary", required=True, help="game binary artifact")
    parser.add_argument("--config", help="optional ptReg/config artifact (hashed only)")
    parser.add_argument("--asset", action="append", default=[], help="asset artifact; repeatable")
    parser.add_argument("--scene", required=True, help="human-readable scene description")
    parser.add_argument("--entity-count", required=True, type=int)
    args = parser.parse_args()
    if args.entity_count < 0:
        parser.error("--entity-count must be non-negative")
    metrics = required_file(args.metrics, "--metrics")
    binary = required_file(args.binary, "--binary")
    config = required_file(args.config, "--config") if args.config else None
    assets = [required_file(item, "--asset") for item in args.asset]
    root = Path(__file__).resolve().parents[1]
    try:
        diff = subprocess.check_output(["git", "-C", str(root), "diff", "HEAD", "--binary"],
                                       stderr=subprocess.DEVNULL)
        diff_hash = hashlib.sha256(diff).hexdigest()
    except (OSError, subprocess.CalledProcessError):
        diff_hash = None
    manifest = {
        "schema": 1,
        "kind": "render-evidence-manifest",
        "replay": False,
        "scene": args.scene,
        "entity_count": args.entity_count,
        "measurements": digest(metrics),
        "binary": digest(binary),
        "config": digest(config) if config else None,
        "assets": [digest(path) for path in sorted(assets, key=str)],
        "git": {"head": git(root, "rev-parse", "HEAD"),
                "branch": git(root, "branch", "--show-current"),
                "dirty": bool(git(root, "status", "--porcelain")),
                "diff_sha256": diff_hash},
        "python": {"version": platform.python_version(),
                   "implementation": platform.python_implementation(),
                   "platform": sys.platform, "machine": platform.machine()},
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    try:
        with args.output.open("x", encoding="utf-8") as stream:
            json.dump(manifest, stream, indent=2, sort_keys=True); stream.write("\n")
    except FileExistsError:
        raise SystemExit("output already exists (exclusive create): %s" % args.output)


if __name__ == "__main__":
    main()
