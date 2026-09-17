#!/usr/bin/env python3
"""Verify compile_commands membership and role flags across a source move.

The mapping JSON is a simple object whose keys and values are repository-relative
translation-unit paths.  Every before entry is compared with the mapped after
path, including duplicate target entries and every -D definition.
"""
from __future__ import annotations

import argparse
import collections
import json
import re
import shlex
import sys
from pathlib import Path


TARGET = re.compile(r"CMakeFiles[\\/](?P<target>[^\\/]+)\.dir(?:[\\/]|$)")


def normalize_relative(path: str, directory: str, root: Path) -> str:
    """Return a repository-relative path, falling back to a src/tests anchor.

    Compile databases copied from another checkout often retain absolute paths.
    `--before-root`/`--after-root` handles that explicitly; the anchor fallback
    makes a copied database usable when its source tree still has the customary
    src/ or tests/ layout.
    """
    candidate = Path(path)
    if not candidate.is_absolute():
        candidate = Path(directory) / candidate
    candidate = candidate.resolve(strict=False)
    try:
        return candidate.relative_to(root).as_posix()
    except ValueError:
        parts = candidate.parts
        for index, part in enumerate(parts):
            if part in {"src", "tests"}:
                return Path(*parts[index:]).as_posix()
    return candidate.as_posix()


def command_tokens(entry: dict) -> list[str]:
    arguments = entry.get("arguments")
    if isinstance(arguments, list):
        return [str(argument) for argument in arguments]
    command = entry.get("command", "")
    if not isinstance(command, str):
        return []
    try:
        return shlex.split(command)
    except ValueError:
        # Definitions are still recoverable from a malformed shell command.
        return command.split()


def definitions(entry: dict) -> tuple[str, ...]:
    result: list[str] = []
    tokens = command_tokens(entry)
    index = 0
    while index < len(tokens):
        token = tokens[index]
        value = None
        if token in {"-D", "/D"}:
            if index + 1 < len(tokens):
                value = tokens[index + 1]
                index += 1
        elif token.startswith("-D") and len(token) > 2:
            value = token[2:]
        elif token.startswith("/D") and len(token) > 2:
            value = token[2:]
        if value:
            result.append(value)
        index += 1
    return tuple(sorted(result))


def target(entry: dict) -> str | None:
    arguments = entry.get("arguments")
    if not isinstance(arguments, list):
        arguments = []
    haystack = " ".join((str(entry.get("command", "")), str(entry.get("output", "")),
                          " ".join(str(argument) for argument in arguments)))
    match = TARGET.search(haystack)
    return match.group("target") if match else None


def load_database(path: Path, root: Path) -> tuple[dict[str, list[tuple[str, tuple[str, ...]]]], list[str]]:
    raw = json.loads(path.read_text())
    if not isinstance(raw, list):
        raise ValueError(f"{path}: compile_commands JSON must be an array")
    result: dict[str, list[tuple[str, tuple[str, ...]]]] = collections.defaultdict(list)
    errors: list[str] = []
    for number, entry in enumerate(raw):
        if not isinstance(entry, dict) or not entry.get("file"):
            errors.append(f"entry {number}: missing file")
            continue
        parsed_target = target(entry)
        if not parsed_target:
            errors.append(f"entry {number}: target not found under CMakeFiles/<target>.dir")
            continue
        source = normalize_relative(str(entry["file"]), str(entry.get("directory", root)), root)
        result[source].append((parsed_target, definitions(entry)))
    return dict(result), errors


def counter_membership(records: list[tuple[str, tuple[str, ...]]]) -> collections.Counter:
    return collections.Counter(item[0] for item in records)


def role_definitions(records: list[tuple[str, tuple[str, ...]]], target_name: str) -> collections.Counter:
    return collections.Counter(defs for target, defs in records if target == target_name)


def report_comparison(before: dict[str, list[tuple[str, tuple[str, ...]]]],
                      after: dict[str, list[tuple[str, tuple[str, ...]]]],
                      mapping: dict[str, str], allow_new: set[str]) -> dict:
    mapped_sources: dict[str, str] = {}
    mapping_errors: list[str] = []
    for source in sorted(mapping):
        if source not in before:
            mapping_errors.append(f"mapping source is absent from before database: {source}")
    reverse: dict[str, str] = {}
    for source in before:
        destination = mapping.get(source, source)
        mapped_sources[source] = destination
        previous = reverse.get(destination)
        if previous and previous != source:
            mapping_errors.append(f"multiple before sources map to {destination}: {previous}, {source}")
        reverse[destination] = source

    missing: list[dict] = []
    unexpected: list[dict] = []
    changed_membership: list[dict] = []
    changed_role_definitions: list[dict] = []
    for source, expected_records in sorted(before.items()):
        destination = mapped_sources[source]
        actual_records = after.get(destination, [])
        expected_membership = counter_membership(expected_records)
        actual_membership = counter_membership(actual_records)
        if expected_membership != actual_membership:
            changed_membership.append({"before_source": source, "after_source": destination,
                                       "before": dict(sorted(expected_membership.items())),
                                       "after": dict(sorted(actual_membership.items()))})

        for target_name in sorted(set(expected_membership) | set(actual_membership)):
            expected_defs = role_definitions(expected_records, target_name)
            actual_defs = role_definitions(actual_records, target_name)
            if expected_defs != actual_defs and target_name in expected_membership and target_name in actual_membership:
                changed_role_definitions.append({"before_source": source, "after_source": destination,
                                                 "target": target_name,
                                                 "before": {" ".join(key): count for key, count in sorted(expected_defs.items())},
                                                 "after": {" ".join(key): count for key, count in sorted(actual_defs.items())}})

        expected = collections.Counter(expected_records)
        actual = collections.Counter(actual_records)
        for (target_name, defs), count in sorted((expected - actual).items()):
            missing.append({"before_source": source, "after_source": destination,
                            "target": target_name, "definitions": list(defs), "count": count})
        for (target_name, defs), count in sorted((actual - expected).items()):
            unexpected.append({"source": destination, "target": target_name,
                               "definitions": list(defs), "count": count})

    expected_after_sources = set(mapped_sources.values())
    allowed = []
    for source, records in sorted(after.items()):
        if source in expected_after_sources:
            continue
        if source in allow_new:
            allowed.append({"source": source, "entries": len(records)})
            continue
        for target_name, defs in sorted(records):
            unexpected.append({"source": source, "target": target_name,
                               "definitions": list(defs), "count": 1})

    return {"missing": missing, "unexpected": unexpected,
            "changed_membership": changed_membership,
            "changed_role_definitions": changed_role_definitions,
            "mapping_errors": mapping_errors, "allowed_new": allowed}


def relative_argument(value: str) -> str:
    path = Path(value)
    if path.is_absolute() or ".." in path.parts:
        raise argparse.ArgumentTypeError("path must be repository-relative")
    return path.as_posix()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", required=True, type=Path,
                        help="repository root; both databases normally use this checkout")
    parser.add_argument("--before", required=True, type=Path, help="before compile_commands.json")
    parser.add_argument("--after", required=True, type=Path, help="after compile_commands.json")
    parser.add_argument("--map", required=True, type=Path, dest="mapping", help="old-to-new relative source JSON")
    parser.add_argument("--before-root", type=Path, help="source root recorded by the before database")
    parser.add_argument("--after-root", type=Path, help="source root recorded by the after database")
    parser.add_argument("--allow-new", action="append", default=[], type=relative_argument,
                        help="after-only repository-relative source path; may be repeated")
    parser.add_argument("--output", type=Path, help="optional report path; stdout is always JSON")
    args = parser.parse_args()

    root = args.root.resolve()
    before_root = (args.before_root or root).resolve()
    after_root = (args.after_root or root).resolve()
    try:
        mapping = json.loads(args.mapping.read_text())
        if not isinstance(mapping, dict) or not all(isinstance(key, str) and isinstance(value, str)
                                                     for key, value in mapping.items()):
            raise ValueError("--map must be a JSON object of old relative path to new relative path")
        mapping = {relative_argument(key): relative_argument(value) for key, value in mapping.items()}
        before, before_errors = load_database(args.before, before_root)
        after, after_errors = load_database(args.after, after_root)
    except (OSError, ValueError, json.JSONDecodeError) as error:
        parser.error(str(error))

    report = {"schema": 1, "root": str(root), "before": str(args.before), "after": str(args.after),
              "before_root": str(before_root), "after_root": str(after_root), "mapping": mapping}
    report.update(report_comparison(before, after, mapping, set(args.allow_new)))
    report["database_errors"] = before_errors + after_errors
    report["ok"] = not any(report[key] for key in ("missing", "unexpected", "changed_membership",
                                                     "changed_role_definitions", "mapping_errors",
                                                     "database_errors"))
    output = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(output)
    sys.stdout.write(output)
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
