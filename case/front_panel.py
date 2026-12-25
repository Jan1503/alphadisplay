"""Front panel for the Alphadisplay: red acrylic with a hole grille over the speaker.

For now this writes only a test piece: the speaker grille on a small coupon, to try out
how the laser cuts the acrylic before the whole panel is cut.

All sizes are nominal (mm). Set the kerf offset in LightBurn, not here.

    python case/front_panel.py
"""
import math
from pathlib import Path

from PIL import Image, ImageDraw

HERE = Path(__file__).parent

# Speaker opening the grille has to cover (oval, mm)
SPEAKER_W = 45.0
SPEAKER_H = 25.0

# Grille: round holes in a hexagonal grid
HOLE_D = 3.0      # hole diameter
WEB = 1.5         # material left between two holes
PITCH = HOLE_D + WEB

# Test coupon around the grille
COUPON_W = 60.0
COUPON_H = 40.0
COUPON_R = 3.0    # corner radius

CUT_INNER = "#ff0000"   # LightBurn layer 1: holes
CUT_OUTER = "#0000ff"   # LightBurn layer 2: outline, cut last


def grille(cx, cy, w=SPEAKER_W, h=SPEAKER_H, d=HOLE_D, pitch=PITCH):
    """Hole centres of a hex grid whose holes lie fully inside the ellipse w x h."""
    a, b = w / 2 - d / 2, h / 2 - d / 2
    dy = pitch * math.sqrt(3) / 2
    holes = []
    rows = int(b // dy)
    for j in range(-rows, rows + 1):
        y = j * dy
        off = pitch / 2 if j % 2 else 0.0
        cols = int(a // pitch) + 1
        for i in range(-cols, cols + 1):
            x = i * pitch + off
            if (x / a) ** 2 + (y / b) ** 2 <= 1.0:
                holes.append((cx + x, cy + y))
    return holes


def write_svg(path, w, h, r, holes, d):
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}mm" height="{h}mm" '
           f'viewBox="0 0 {w} {h}">']
    for x, y in holes:
        out.append(f'<circle cx="{x:.3f}" cy="{y:.3f}" r="{d / 2:.3f}" fill="none" '
                   f'stroke="{CUT_INNER}" stroke-width="0.1"/>')
    out.append(f'<rect x="0" y="0" width="{w}" height="{h}" rx="{r}" ry="{r}" fill="none" '
               f'stroke="{CUT_OUTER}" stroke-width="0.1"/>')
    out.append('</svg>')
    path.write_text("\n".join(out) + "\n", encoding="utf-8")


def preview(path, w, h, r, holes, d, s=12):
    """Red acrylic on a dark background, with the speaker opening as a dashed outline."""
    m = 20
    img = Image.new("RGB", (int(w * s) + 2 * m, int(h * s) + 2 * m), (30, 30, 30))
    g = ImageDraw.Draw(img)
    g.rounded_rectangle([m, m, m + w * s, m + h * s], radius=r * s, fill=(150, 20, 25))
    for x, y in holes:
        g.ellipse([m + (x - d / 2) * s, m + (y - d / 2) * s,
                   m + (x + d / 2) * s, m + (y + d / 2) * s], fill=(30, 30, 30))
    cx, cy = m + w / 2 * s, m + h / 2 * s
    for k in range(0, 360, 6):
        t0, t1 = math.radians(k), math.radians(k + 3)
        g.line([(cx + SPEAKER_W / 2 * s * math.cos(t0), cy + SPEAKER_H / 2 * s * math.sin(t0)),
                (cx + SPEAKER_W / 2 * s * math.cos(t1), cy + SPEAKER_H / 2 * s * math.sin(t1))],
               fill=(255, 220, 120), width=2)
    img.save(path)


def main():
    holes = grille(COUPON_W / 2, COUPON_H / 2)
    write_svg(HERE / "grille-test.svg", COUPON_W, COUPON_H, COUPON_R, holes, HOLE_D)
    preview(HERE / "grille-test.png", COUPON_W, COUPON_H, COUPON_R, holes, HOLE_D)
    print(f"{len(holes)} holes of {HOLE_D} mm, pitch {PITCH} mm, web {WEB} mm")


if __name__ == "__main__":
    main()
