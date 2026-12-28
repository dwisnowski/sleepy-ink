"""Converts an SVG into a Sleepy Ink plot file (.sip) for the plotter firmware.

    uv run --python 3.12 --with vpype python scripts/svg_to_plot.py art/svg/lighthouse.svg
    pio run -e plotter -t uploadfs

Scales the drawing to fit the 250x122 screen, merges touching lines, orders strokes so the pen
travels as little as possible, and writes data/plots/<name>.sip. Options add a border, a stroke-font
title block, or dotted grid paper.
"""

import argparse
import math
import struct
from pathlib import Path

import numpy as np
import vpype as vp
from shapely.geometry import LineString

W, H = 250, 122
ROOT = Path(__file__).resolve().parent.parent


def greedy_order(lines: list[np.ndarray]) -> list[np.ndarray]:
    """Nearest-neighbour stroke order, flipping strokes when their far end is closer."""
    remaining = list(lines)
    ordered = []
    pos = 0j
    while remaining:
        best, best_d, flip = 0, math.inf, False
        for i, line in enumerate(remaining):
            for end, is_flip in ((line[0], False), (line[-1], True)):
                d = abs(end - pos)
                if d < best_d:
                    best, best_d, flip = i, d, is_flip
        line = remaining.pop(best)
        if flip:
            line = line[::-1]
        ordered.append(line)
        pos = line[-1]
    return ordered


def text_lines(text: str, cap: float, x: float, baseline: float) -> list[np.ndarray]:
    """Hershey stroke text with capital letters `cap` pixels tall, starting at (x, baseline)."""
    size = 100 * cap / vp.text_line("H", size=100).height()
    glyph_baseline = vp.text_line("H", size=size).bounds()[3]
    lc = vp.text_line(text, size=size)
    lc.translate(x, baseline - glyph_baseline)
    return list(lc)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("svg", type=Path)
    ap.add_argument("-o", "--output", type=Path, help="default: data/plots/<svg name>.sip")
    ap.add_argument("--title", help="add a title block with this text (implies --frame)")
    ap.add_argument("--frame", action="store_true", help="draw a border around the drawing")
    ap.add_argument("--grid", action="store_true", help="draw on dotted grid paper")
    ap.add_argument("--margin", type=float, default=4.0, help="space around the drawing, in pixels")
    ap.add_argument("--simplify", type=float, default=0.35, help="path simplification tolerance, in pixels")
    args = ap.parse_args()
    frame = args.frame or bool(args.title)

    lc, _, _ = vp.read_svg(str(args.svg), quantization=0.1)
    if lc.is_empty():
        raise SystemExit("no paths found in the SVG (text must be converted to paths first)")

    # Fit into the available area, keeping the aspect ratio.
    box_x0, box_y0, box_x1, box_y1 = args.margin, args.margin, W - 1 - args.margin, H - 1 - args.margin
    if frame:
        box_x0, box_y0, box_x1, box_y1 = box_x0 + 3, box_y0 + 3, box_x1 - 3, box_y1 - 3
    if args.title:
        box_y1 -= 12
    x0, y0, x1, y1 = lc.bounds()
    scale = min((box_x1 - box_x0) / max(x1 - x0, 1e-9), (box_y1 - box_y0) / max(y1 - y0, 1e-9))
    lc.translate(-x0, -y0)
    lc.scale(scale)
    lc.translate(box_x0 + ((box_x1 - box_x0) - (x1 - x0) * scale) / 2,
                 box_y0 + ((box_y1 - box_y0) - (y1 - y0) * scale) / 2)
    lc.merge(tolerance=0.6, flip=True)

    drawing = greedy_order([line for line in lc if len(line) > 0])
    if frame:
        b = [complex(2, 2), complex(W - 3, 2), complex(W - 3, H - 3), complex(2, H - 3), complex(2, 2)]
        drawing.insert(0, np.array(b))
    if args.title:
        ty = H - 3 - 11
        drawing.append(np.array([complex(2, ty), complex(W - 3, ty)]))
        drawing.extend(text_lines(args.title.upper(), 6.0, 7, H - 3 - 3))

    strokes = []
    for line in drawing:
        if len(line) > 2 and args.simplify > 0:
            simple = LineString([(p.real, p.imag) for p in line]).simplify(args.simplify)
            coords = list(simple.coords)
        else:
            coords = [(p.real, p.imag) for p in line]
        pts = []
        for x, y in coords:
            q = (min(W - 1, max(0, round(x))), min(H - 1, max(0, round(y))))
            if not pts or pts[-1] != q:
                pts.append(q)
        if pts:
            strokes.append(pts)

    out = args.output or ROOT / "data" / "plots" / (args.svg.stem + ".sip")
    out.parent.mkdir(parents=True, exist_ok=True)
    blob = bytearray(b"SIP1")
    blob.append(1 if args.grid else 0)
    blob += struct.pack("<H", len(strokes))
    for pts in strokes:
        blob += struct.pack("<H", len(pts))
        for x, y in pts:
            blob += bytes((x, y))
    out.write_bytes(blob)

    length = sum(math.dist(a, b) for pts in strokes for a, b in zip(pts, pts[1:]))
    points = sum(len(p) for p in strokes)
    print(f"wrote {out.relative_to(ROOT) if out.is_relative_to(ROOT) else out}: "
          f"{len(strokes)} strokes, {points} points, {length:.0f} px of pen path, {len(blob)} bytes")


if __name__ == "__main__":
    main()
