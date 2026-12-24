#!/usr/bin/env python3
"""Generate 2-plane (1 gray) and 3-plane (2 grays) SSD1309 test bitplanes.

Uses stem-solid, curve-only anti-aliasing: pixels with >= 45% coverage snap to
100% white (all planes ON -> full brightness, zero flicker on stems), while
only 15%..45% curve/diagonal edge pixels use gray levels.

Usage:
  python3 gen_aa_demo.py                # text comparison + bottom swatch bar
  python3 gen_aa_demo.py --calibration  # full-screen gradient on left display
"""

import argparse
from PIL import Image, ImageDraw, ImageFont

ROBOTO = "/usr/share/fonts/truetype/Roboto-Regular.ttf"
LIBERATION = "/usr/share/fonts/truetype/LiberationSans-Regular.ttf"
W, H = 128, 64


def render_text(y, text, path, size, binary=False):
    font = ImageFont.truetype(path, size)
    tmp = Image.new("L", (W, H), 0)
    td = ImageDraw.Draw(tmp)
    td.text((2, y), text, fill=255, font=font)
    if binary:
        tmp = tmp.point(lambda p: 255 if p >= 115 else 0)
    return tmp


def composite_max(base, layer):
    out = Image.new("L", (W, H), 0)
    bp, lp, op = base.load(), layer.load(), out.load()
    for y in range(H):
        for x in range(W):
            op[x, y] = max(bp[x, y], lp[x, y])
    return out


def quantize_curve_aa(img, n_planes):
    px = img.load()
    planes = [[0] * (W * (H // 8)) for _ in range(n_planes)]
    for y in range(H):
        page = y // 8
        bit = 1 << (y % 8)
        for x in range(W):
            v = px[x, y]
            if n_planes == 2:
                lvl = 2 if v >= 115 else (1 if v >= 45 else 0)
            else:
                lvl = 3 if v >= 115 else (2 if v >= 75 else (1 if v >= 40 else 0))
            for p in range(n_planes):
                if lvl > p:
                    planes[p][page * W + x] |= bit
    return planes


def build_left(calibration):
    img = Image.new("L", (W, H), 0)
    if calibration:
        return img
    img = composite_max(img, render_text(0,  "Cutoff -12.5 dB", ROBOTO, 10, binary=True))
    img = composite_max(img, render_text(14, "Cutoff -12.5 dB", ROBOTO, 10, binary=False))
    img = composite_max(img, render_text(29, "Polymer / Vibrato", ROBOTO, 10, binary=False))
    return img


def add_swatches(planes, n_planes, y_start):
    n_swatches = n_planes + 1
    sw = W // n_swatches
    for s in range(n_swatches):
        for y in range(y_start, H):
            page = y // 8
            bit = 1 << (y % 8)
            for x in range(s * sw, min(W, (s + 1) * sw)):
                is_border = (y == y_start or y == H - 1 or x == s * sw)
                lvl = n_planes if is_border else s
                for p in range(n_planes):
                    if lvl > p:
                        planes[p][page * W + x] |= bit
                    else:
                        planes[p][page * W + x] &= ~bit


def build_right():
    img = Image.new("L", (W, H), 0)
    img = composite_max(img, render_text(0,  "Resonance 48.2%", ROBOTO, 10, binary=True))
    img = composite_max(img, render_text(13, "Resonance 48.2%", ROBOTO, 10, binary=False))
    img = composite_max(img, render_text(26, "Filter Drive 100%", ROBOTO, 9, binary=False))
    img = composite_max(img, render_text(38, "Filter Drive 100%", LIBERATION, 10, binary=False))
    img = composite_max(img, render_text(51, "0123456789%/-dB", ROBOTO, 10, binary=False))
    return img


def emit_array(f, name, planes):
    f.write(f"static const uint8_t {name}[{len(planes)}][1024] = {{\n")
    for p in planes:
        f.write("  {\n")
        for i in range(0, 1024, 16):
            row = ", ".join(f"0x{b:02X}" for b in p[i:i + 16])
            f.write(f"    {row},\n")
        f.write("  },\n")
    f.write("};\n\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--calibration", action="store_true",
                    help="Render full-screen vertical shade bars on the left OLED")
    ap.add_argument("-o", "--output", default="aa_demo_planes.h")
    args = ap.parse_args()

    y_swatch = 0 if args.calibration else 49
    lp2 = quantize_curve_aa(build_left(args.calibration), 2)
    add_swatches(lp2, 2, y_swatch)
    lp3 = quantize_curve_aa(build_left(args.calibration), 3)
    add_swatches(lp3, 3, y_swatch)

    with open(args.output, "w") as f:
        f.write("#pragma once\n#include <stdint.h>\n\n")
        emit_array(f, "leftPlanes2", lp2)
        emit_array(f, "rightPlanes2", quantize_curve_aa(build_right(), 2))
        emit_array(f, "leftPlanes3", lp3)
        emit_array(f, "rightPlanes3", quantize_curve_aa(build_right(), 3))

    print(f"Generated {args.output}")


if __name__ == "__main__":
    main()
