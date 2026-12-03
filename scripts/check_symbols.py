#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (c) 2025-2026 Oliver Gardiner
"""Check library symbols against the rules in docs/design/symbol-style-guide.md.

Usage (from the repository root):

    python scripts/check_symbols.py                      # check core/symbols
    python scripts/check_symbols.py path/to/new.json     # check specific files
    python scripts/check_symbols.py --baseline origin/main
    python scripts/check_symbols.py --sheet build/symbols.svg

Errors make the script exit with status 1; warnings do not unless --strict is
given. The checks are the machine-checkable subset of the style guide and the
library contract in DECISIONS.md. They do not replace looking at the symbol:
use --sheet to render every symbol on one contact sheet and compare it with
its neighbours.

Checks
------
Errors
  * required fields present, known primitive kinds, fillColor only "black"
  * unique symbol IDs and unique terminal names within a symbol
  * every symbol file is listed in manifest.json, and the manifest lists no
    missing file; the symbol's category matches its manifest placement
  * every terminal is the exposed end of a visible Line/Polyline/Path lead
  * docs/symbol-catalogue.md matches the symbols (regenerate it with
    python scripts/schematic_symbols.py catalogue --write)
  * with --baseline REF: a symbol that existed at REF keeps the same terminal
    count, order, names and positions (released-interface contract)
Warnings
  * terminal coordinates not multiples of 10 (style guide section 2)
  * lead at a terminal is not horizontal or vertical
  * two-terminal passives whose terminals are not 40 units apart
"""

from __future__ import annotations

import argparse
import json
import math
import subprocess
import sys
from pathlib import Path

KINDS = {"Line", "Polyline", "Polygon", "Circle", "Path"}
REQUIRED = ("id", "name", "category", "referencePrefix", "showsReference",
            "primitives", "terminals")
EPS = 1e-6


def on_grid(v: float, step: float) -> bool:
    return abs(v / step - round(v / step)) < EPS


def path_points(segments):
    """Return (end points of the path, all vertices) for a Path primitive."""
    pts = []
    for seg in segments:
        cmd, *nums = seg
        if cmd in ("M", "L") and len(nums) == 2:
            pts.append((nums[0], nums[1]))
        elif cmd == "C" and len(nums) == 6:
            pts.append((nums[4], nums[5]))
    return pts


def lead_segments(symbol):
    """Yield (a, b) straight segments whose ends could be a terminal lead."""
    for p in symbol["primitives"]:
        kind = p["kind"]
        if kind == "Line" and len(p["points"]) == 2:
            a, b = (tuple(q) for q in p["points"])
            yield a, b
            yield b, a
        elif kind == "Polyline" and len(p["points"]) >= 2:
            pts = [tuple(q) for q in p["points"]]
            yield pts[0], pts[1]
            yield pts[-1], pts[-2]
        elif kind == "Path":
            pts = path_points(p["segments"])
            if len(pts) >= 2:
                yield pts[0], pts[1]
                yield pts[-1], pts[-2]


def check_symbol(path: Path, d: dict, errors: list, warns: list):
    where = path.name

    def err(msg):
        errors.append(f"{where}: {msg}")

    def warn(msg):
        warns.append(f"{where}: {msg}")

    for key in REQUIRED:
        if key not in d:
            err(f"missing field '{key}'")
    if any(k not in d for k in REQUIRED):
        return

    for i, p in enumerate(d["primitives"]):
        kind = p.get("kind")
        if kind not in KINDS:
            err(f"primitive {i}: unknown kind {kind!r}")
            continue
        if "fillColor" in p and p["fillColor"] != "black":
            err(f"primitive {i}: fillColor must be 'black' (white is the default)")
        if kind == "Circle" and ("radius" not in p or len(p.get("points", [])) != 1):
            err(f"primitive {i}: Circle needs one centre point and a radius")
        coords = []
        if kind == "Path":
            for seg in p.get("segments", []):
                coords.extend(seg[1:])
        else:
            for pt in p.get("points", []):
                coords.extend(pt)
        for v in coords:
            if not isinstance(v, (int, float)) or not math.isfinite(v):
                err(f"primitive {i}: non-numeric coordinate {v!r}")

    terms = d["terminals"]
    names = [t["name"] for t in terms]
    if len(set(names)) != len(names):
        err("duplicate terminal names")

    segs = list(lead_segments(d))
    for t in terms:
        tip = (t["x"], t["y"])
        for axis in ("x", "y"):
            if not on_grid(t[axis], 10):
                warn(f"terminal '{t['name']}' {axis}={t[axis]} is not a multiple of 10")
        joined = [(a, b) for a, b in segs
                  if (abs(a[0] - tip[0]) < EPS and abs(a[1] - tip[1]) < EPS)]
        if not joined:
            err(f"terminal '{t['name']}' at {tip} is not the end of a visible lead")
            continue
        if not any(abs(a[0] - b[0]) < EPS or abs(a[1] - b[1]) < EPS for a, b in joined):
            warn(f"terminal '{t['name']}' lead is not horizontal or vertical")

    if d["category"].startswith("Passives") and len(terms) == 2:
        a, b = terms
        span = abs(a["x"] - b["x"]) + abs(a["y"] - b["y"])
        if abs(span - 40) > EPS:
            warn(f"two-terminal passive spans {span:g} units (style guide default is 40)")


def load_manifest(sym_dir: Path):
    """Return {filename: category path} from the nested category manifest."""
    manifest = json.loads((sym_dir / "manifest.json").read_text(encoding="utf-8"))
    placement = {}

    def walk(node, trail):
        here = trail + [node["name"]]
        for f in node.get("symbols", []):
            placement[f] = "/".join(here)
        for c in node.get("children", []):
            walk(c, here)

    for n in manifest.get("categories", []):
        walk(n, [])
    return placement


def git_show(ref: str, rel: str):
    r = subprocess.run(["git", "show", f"{ref}:{rel}"], capture_output=True,
                       text=True, encoding="utf-8")
    return json.loads(r.stdout) if r.returncode == 0 else None


def check_baseline(ref, files, errors, root):
    for f in files:
        rel = f.resolve().relative_to(root).as_posix()
        old = git_show(ref, rel)
        if old is None:
            continue  # new symbol
        new = json.loads(f.read_text(encoding="utf-8"))
        if old["id"] != new["id"]:
            errors.append(f"{f.name}: id changed from {old['id']} to {new['id']}")
        pick = lambda s: [(t["name"], t["x"], t["y"]) for t in s["terminals"]]
        if pick(old) != pick(new):
            errors.append(f"{f.name}: terminals changed since {ref} "
                          "(count, order, names and positions are frozen once released)")


# ---------------------------------------------------------------- contact sheet
def prim_svg(p):
    kind = p["kind"]
    fill = "none"
    if p.get("filled"):
        fill = "#000" if p.get("fillColor") == "black" else "#fff"
    if kind == "Line":
        (x1, y1), (x2, y2) = p["points"]
        return f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}"/>'
    if kind in ("Polyline", "Polygon"):
        pts = " ".join(f"{x},{y}" for x, y in p["points"])
        tag = "polygon" if kind == "Polygon" else "polyline"
        return f'<{tag} points="{pts}" fill="{fill}"/>'
    if kind == "Circle":
        (cx, cy), = p["points"]
        return f'<circle cx="{cx}" cy="{cy}" r="{p["radius"]}" fill="{fill}"/>'
    if kind == "Path":
        d = " ".join(" ".join(str(v) for v in seg) for seg in p["segments"])
        return f'<path d="{d}" fill="{fill}"/>'
    return ""


def write_sheet(symbols, out: Path):
    cell, cols = 130, 8
    rows = (len(symbols) + cols - 1) // cols
    w, h = cols * cell, rows * cell + 10
    parts = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" '
             f'viewBox="0 0 {w} {h}" font-family="sans-serif" font-size="7">',
             '<rect width="100%" height="100%" fill="#fff"/>']
    for i, (name, d) in enumerate(symbols):
        cx = (i % cols) * cell + cell / 2
        cy = (i // cols) * cell + cell / 2 - 6
        parts.append(f'<rect x="{cx - cell/2 + 3}" y="{cy - cell/2 + 9}" '
                     f'width="{cell - 6}" height="{cell - 6}" fill="none" '
                     'stroke="#e3e6ec" stroke-width="0.5"/>')
        parts.append(f'<g transform="translate({cx},{cy}) scale(0.9)" fill="none" '
                     'stroke="#000" stroke-width="1" stroke-linecap="square">')
        parts.extend(prim_svg(p) for p in d["primitives"])
        for t in d["terminals"]:
            parts.append(f'<circle cx="{t["x"]}" cy="{t["y"]}" r="2.5" '
                         'stroke="#1f77b4" stroke-width="0.6"/>')
        parts.append("</g>")
        parts.append(f'<text x="{cx}" y="{cy + cell/2 - 2}" text-anchor="middle">'
                     f'{d["id"] if len(d["id"]) <= 24 else d["id"][:11] + ".." + d["id"][-11:]}</text>')
    parts.append("</svg>")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(parts), encoding="utf-8")


def check_catalogue(sym_dir: Path, errors: list):
    """The authoring catalogue must describe the current symbols."""
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import schematic_symbols
    expected = schematic_symbols.catalogue(schematic_symbols.load_symbols(sym_dir), sym_dir)
    path = schematic_symbols.CATALOGUE
    try:
        current = path.read_text(encoding="utf-8").replace(chr(13) + chr(10), chr(10))
    except OSError:
        current = None
    if current != expected:
        errors.append("docs/symbol-catalogue.md is missing or out of date; run "
                      "python scripts/schematic_symbols.py catalogue --write")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("files", nargs="*", type=Path,
                    help="symbol JSON files (default: every file in core/symbols)")
    ap.add_argument("--symbols-dir", type=Path, default=Path("core/symbols"))
    ap.add_argument("--baseline", metavar="REF",
                    help="git ref to compare released terminal interfaces against")
    ap.add_argument("--sheet", metavar="OUT.svg", type=Path,
                    help="write a contact sheet of the checked symbols")
    ap.add_argument("--strict", action="store_true", help="treat warnings as errors")
    args = ap.parse_args()

    sym_dir = args.symbols_dir
    placement = load_manifest(sym_dir)
    files = args.files or sorted(p for p in sym_dir.glob("*.json")
                                 if p.name != "manifest.json")
    errors, warns, loaded, ids = [], [], [], {}

    for f in files:
        try:
            d = json.loads(f.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as e:
            errors.append(f"{f.name}: cannot read ({e})")
            continue
        check_symbol(f, d, errors, warns)
        if "id" in d:
            if d["id"] in ids:
                errors.append(f"{f.name}: id {d['id']} also used by {ids[d['id']]}")
            ids[d["id"]] = f.name
            loaded.append((f.name, d))
        if f.name not in placement:
            errors.append(f"{f.name}: not listed in manifest.json")
        elif d.get("category") and d["category"] != placement[f.name]:
            errors.append(f"{f.name}: category '{d['category']}' does not match "
                          f"manifest placement '{placement[f.name]}'")

    if not args.files:
        for name in placement:
            if not (sym_dir / name).exists():
                errors.append(f"manifest.json lists missing file {name}")

    if not args.files:
        check_catalogue(sym_dir, errors)

    if args.baseline:
        root = Path(subprocess.run(["git", "rev-parse", "--show-toplevel"],
                                   capture_output=True, text=True).stdout.strip())
        check_baseline(args.baseline, files, errors, root)

    if args.sheet:
        write_sheet(loaded, args.sheet)
        print(f"contact sheet: {args.sheet}")

    for m in errors:
        print(f"ERROR   {m}")
    for m in warns:
        print(f"warning {m}")
    print(f"{len(loaded)} symbols checked: {len(errors)} errors, {len(warns)} warnings")
    return 1 if errors or (args.strict and warns) else 0


if __name__ == "__main__":
    sys.exit(main())
