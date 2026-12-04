#!/usr/bin/env python3
"""Verify every embedded asset referenced by the firmware actually exists.

The firmware addresses assets through LVGL's 'S:' drive, which maps onto the
SPIFFS 'storage' partition built from spiffs_image/. A typo or a renamed file
only shows up at runtime as a blank sprite, so check it at build time instead.

Usage:
    tools/asset_refs.py            # check, exit 1 on missing assets
    tools/asset_refs.py --list     # also list the referenced assets
"""
import argparse
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
ASSETS = ROOT / "spiffs_image"
SOURCES = ROOT / "main" / "src"
PATTERN = re.compile(r'"S:/([^"]*)"')


def references() -> dict[str, set[str]]:
    """Map asset path -> set of files that reference it."""
    found: dict[str, set[str]] = {}
    for src in sorted(SOURCES.rglob("*")):
        if src.suffix not in {".c", ".cpp", ".h", ".hpp"}:
            continue
        text = src.read_text(errors="ignore")
        for match in PATTERN.finditer(text):
            found.setdefault(match.group(1), set()).add(str(src.relative_to(ROOT)))
    return found


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--list", action="store_true", help="print all references")
    args = ap.parse_args()

    if not ASSETS.is_dir():
        print(f"missing asset tree: {ASSETS}", file=sys.stderr)
        return 1

    missing: list[tuple[str, set[str]]] = []
    patterns: list[str] = []
    checked = 0

    for path, users in sorted(references().items()):
        if "%" in path:
            # printf-style path (e.g. "S:/Bg/Level%d.bin"): expand the usual range.
            if path == "Bg/Level%d.bin":
                expanded = [f"Bg/Level{i}.bin" for i in range(1, 7)]
            else:
                patterns.append(path)
                continue
        else:
            expanded = [path]

        for candidate in expanded:
            checked += 1
            target = ASSETS / candidate
            exists = target.is_file() or target.is_dir()
            if not exists:
                missing.append((candidate, users))
            elif args.list:
                print(f"ok   {candidate}")

    for path in patterns:
        print(f"skip {path} (runtime-formatted path)", file=sys.stderr)

    if missing:
        print(f"MISSING {len(missing)} asset reference(s):", file=sys.stderr)
        for path, users in missing:
            print(f"  S:/{path}", file=sys.stderr)
            for user in sorted(users):
                print(f"      referenced by {user}", file=sys.stderr)
        return 1

    print(f"OK: {checked} asset reference(s) resolve in spiffs_image/")
    return 0


if __name__ == "__main__":
    sys.exit(main())
