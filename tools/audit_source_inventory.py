#!/usr/bin/env python3
"""Produce a deterministic inventory of legacy C++ sources and build hints.

This tool only reads the checkout.  A compile_commands.json, when supplied,
is evidence of active compilation; otherwise activity is deliberately marked
unknown rather than inferred from directory names.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
from pathlib import Path

CPP = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx"}
CONTROL = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b")


def uncomment(text: str) -> str:
    """Remove comments while preserving strings and line numbers.

    This is a small lexical scanner, intentionally not a C++ parser. Raw
    strings are handled for common delimiters; unusual malformed literals are
    left intact and may produce conservative conditional/include results.
    """
    out, i, state, raw_end = [], 0, "code", ""
    while i < len(text):
        if state == "code":
            if text.startswith("//", i):
                state, i = "line", i + 2; out.extend("  "); continue
            if text.startswith("/*", i):
                state, i = "block", i + 2; out.extend("  "); continue
            if text.startswith('R"', i):
                end = text.find("(", i + 2)
                if end >= 0 and end - i <= 20:
                    raw_end = ")" + text[i + 2:end] + '"'
                    state, i = "raw", i
                    continue
            if text[i] in ('"', "'"):
                state = text[i]
            out.append(text[i]); i += 1
        elif state == "line":
            if text[i] == "\n": state = "code"; out.append("\n")
            else: out.append(" ")
            i += 1
        elif state == "block":
            if text.startswith("*/", i): state, i = "code", i + 2; out.extend("  ")
            else: out.append("\n" if text[i] == "\n" else " "); i += 1
        elif state == "raw":
            out.append(text[i])
            if text.startswith(raw_end, i):
                for _ in range(len(raw_end) - 1): i += 1; out.append(text[i])
                i += 1; state = "code"
            else: i += 1
        else:  # ordinary quoted literal
            out.append(text[i])
            if text[i] == "\\" and i + 1 < len(text): i += 1; out.append(text[i])
            elif text[i] == state: state = "code"
            i += 1
    return "".join(out)


def source_files(root: Path):
    roots = [root / "src", root / "Shared"]
    return sorted(p for base in roots for p in base.rglob("*")
                  if p.is_file() and p.suffix.lower() in CPP)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    ap.add_argument("--compile-commands", type=Path)
    ap.add_argument("--output", type=Path, required=True)
    args = ap.parse_args()
    root = args.root.resolve()
    cc = args.compile_commands or root / "build" / "compile_commands.json"
    commands = []
    if cc.exists():
        commands = json.loads(cc.read_text())
    active = {}
    for e in commands:
        if not e.get("file"): continue
        base = Path(e.get("directory", str(root)))
        path = Path(e["file"])
        if not path.is_absolute(): path = base / path
        target = re.findall(r"CMakeFiles/([^/]+)\.dir", e.get("command", "") + " " + e.get("output", ""))
        active.setdefault(path.resolve(), set()).update(target)
    active = {path: sorted(targets) for path, targets in active.items()}
    cmake_files = [root / "CMakeLists.txt"] + sorted((root / "src").rglob("CMakeLists.txt"))
    cmake_files = [p for p in cmake_files if p.is_file()]
    cmake = "\n".join(p.read_text(errors="replace") for p in cmake_files)
    cmake_refs = set(re.findall(r"(?:PROJECT_SOURCE_DIR|CMAKE_CURRENT_SOURCE_DIR)}/([^\s\)\"]+\.(?:cpp|cc|cxx|h|hpp))", cmake))
    entries = []
    for path in source_files(root):
        raw = path.read_text(errors="replace")
        clean = uncomment(raw)
        rel = path.relative_to(root).as_posix()
        defs = sorted(set(m.group(1) for m in re.finditer(r"^\s*#\s*(?:if|ifdef|ifndef|elif).*?\b(_W_SERVER|WIN32|_WIN32|__linux__|__APPLE__)\b", clean, re.M)))
        is_header = path.suffix.lower() in {".h", ".hh", ".hpp", ".hxx"}
        if commands:
            activity = ("header-not-translation-unit" if is_header and path.resolve() not in active
                        else "active" if path.resolve() in active else "not-in-compile-commands")
        else:
            activity = "unknown"
        target = active.get(path.resolve(), [])
        entries.append({"path": rel, "loc": len(raw.splitlines()),
                        "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
                        "activity": activity, "target_membership": sorted(target),
                        "domain_suggestion": ("transport" if path.name.startswith("smwsock") else
                                              "protocol" if path.name.startswith("netplay") or path.name == "smPacket.h" else
                                              "game/domain-review"),
                        "compile_conditionals": defs,
                        "cmake_reference": rel in cmake_refs})
    report = {"schema": 1, "root": str(root),
              "compile_commands": str(cc) if cc.exists() else None,
              "activity_policy": "active only from compile_commands.json; unknown when absent",
              "cmake_files": sorted(p.relative_to(root).as_posix() for p in cmake_files),
              "source_count": len(entries), "sources": entries}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
