#!/usr/bin/env python3
"""Inventory migration candidates; this is a lexical audit, not proof of bugs or ABI safety."""

import argparse
from collections import Counter
import json
from pathlib import Path
import re


def mask_comments(source):
    pattern = r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|//[^\n]*|/\*[\s\S]*?\*/'

    def replace(match):
        text = match.group()
        if text.startswith("//") or text.startswith("/*"):
            return "".join("\n" if character == "\n" else " " for character in text)
        return text

    return re.sub(pattern, replace, source)


PATTERNS = {
    "binary_io": r"\b(?:fread|fwrite|ReadFile|WriteFile)\s*\(",
    "structure_io": r"\b(?:fread|fwrite|ReadFile|WriteFile)\s*\([^;]{0,600}?\bsizeof\s*\(",
    "narrow_cast": r"\(\s*(?:DWORD|int|UINT|LONG|long)\s*\)\s*(?:&|(?:lp|p)[A-Z]\w*)",
    "native_width": r"\b(?:unsigned\s+long|long\s+int|time_t|size_t|uintptr_t|intptr_t)\b",
    "x86_assembly": r"\b(?:__asm|_asm)\b",
    "server_switch": r"^\s*#\s*(?:if|ifdef|ifndef|elif)\b[^\n]*\b_W_SERVER\b",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, help="Write JSON to this file instead of stdout")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    source_map = json.loads((root / "cmake/LegacySourceMap.json").read_text())
    findings = []
    missing = []
    paths = set()
    for entry in source_map:
        paths.update(entry.get("extracted_paths", []))
        if entry["path"] and entry.get("status") != "replaced_by_corrected_engine":
            paths.add(entry["path"])
    for relative_path in sorted(paths):
        path = root / relative_path
        if not path.exists():
            missing.append(relative_path)
            continue
        if path.suffix.lower() not in (".h", ".cpp", ".c"):
            continue
        code = mask_comments(path.read_bytes().decode("latin1"))
        lines = code.splitlines()
        for category, pattern in PATTERNS.items():
            for match in re.finditer(pattern, code, flags=re.MULTILINE):
                offset = match.start()
                # A preprocessor match may start on whitespace before its line.
                while offset < match.end() and code[offset].isspace():
                    offset += 1
                line = code.count("\n", 0, offset) + 1
                findings.append({
                    "path": relative_path, "line": line, "category": category,
                    "source": lines[line - 1].strip()[:240],
                })
    report = {
        "scope": "Moved original client/server/shared sources; excludes TestEngine and smtoase",
        "interpretation": "Lexical candidates, including inactive preprocessor branches. Categories overlap. Human inspection and layout fixtures remain required.",
        "missing_sources": missing,
        "counts": dict(sorted(Counter(item["category"] for item in findings).items())),
        "findings": sorted(findings, key=lambda item: (item["path"], item["line"], item["category"])),
    }
    output = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.write_text(output)
        print(json.dumps(report["counts"]))
    else:
        print(output, end="")
    return 1 if missing else 0


if __name__ == "__main__":
    raise SystemExit(main())
