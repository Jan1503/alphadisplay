"""Front panel for the Alphadisplay: red acrylic with a hole grille over the speaker.

Writes, into this folder:
  alphadisplay-front.svg        for LightBurn (own laser), nominal sizes
  alphadisplay-front.dxf        for a cutting service, mm, true circles
  alphadisplay-front.png        preview
  alphadisplay-front-paper.pdf  1:1 template on A4 landscape, to lay on the old panel
  grille-test.svg / .png        a small test piece with only the grille

All coordinates are mm, seen from the front, origin top left, y down.
All sizes are nominal: set the kerf offset in LightBurn or leave it to the service.

    python case/front_panel.py
"""
import math
from pathlib import Path

import ezdxf
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).parent

# --- Panel -------------------------------------------------------------------------------------
# Measured from a 300 dpi scan of the 2009 panel (PLEXIGLAS GS 502, 3 mm), square corners.
PANEL_W = 259.8
PANEL_H = 182.4

# Screw holes of the old panel. They were drilled by hand and already sit in the wooden frame,
# so they are copied one by one and not put on a grid. (x, y) from the top left corner.
OLD_SCREWS = [
    (44.1, 6.8), (86.8, 6.4), (130.3, 6.1), (172.1, 5.9), (215.8, 5.9),             # top
    (44.9, 177.5), (86.8, 177.5), (130.3, 177.1), (173.5, 177.5), (217.0, 177.6),   # bottom
    (6.1, 46.2), (6.5, 91.5), (6.7, 137.3),                                        # left
    (252.7, 46.6), (254.2, 91.8), (253.8, 136.7),                                  # right
]
# Kept: top and bottom the two outer ones and the middle one, the sides only the outer ones.
KEEP = [0, 2, 4, 5, 7, 9, 10, 12, 13, 15]
SCREWS = [OLD_SCREWS[i] for i in KEEP]
SCREW_D = 3.5         # through hole for 3 mm countersunk screws
COUNTERSINK_D = 6.5   # countersink at the front, made by hand (preview and template only)

# Old round speaker hole, for the template only
OLD_SPEAKER = (64.5, 156.5)
OLD_SPEAKER_D = 22.0

# --- Speaker grille ----------------------------------------------------------------------------
SPEAKER_X = 63.0              # speaker centre, measured: 63 mm from the left edge
SPEAKER_Y = PANEL_H - 25.0    # and 25 mm from the bottom edge
SPEAKER_W = 45.0              # oval opening the grille covers
SPEAKER_H = 25.0

HOLE_D = 3.0      # grille hole diameter
WEB = 1.5         # material left between two holes
PITCH = HOLE_D + WEB

# --- Test piece --------------------------------------------------------------------------------
COUPON_W = 60.0
COUPON_H = 40.0
COUPON_R = 3.0

CUT_INNER = "#ff0000"   # LightBurn layer: holes
CUT_OUTER = "#0000ff"   # LightBurn layer: outline, cut last


def grille(cx, cy, w=SPEAKER_W, h=SPEAKER_H, d=HOLE_D, pitch=PITCH):
    """Hole centres of a hex grid whose holes lie fully inside the ellipse w x h.

    One hole sits exactly on the centre (cx, cy)."""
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


def panel_holes():
    """(x, y, d) of every hole to cut in the panel."""
    holes = [(x, y, SCREW_D) for x, y in SCREWS]
    holes += [(x, y, HOLE_D) for x, y in grille(SPEAKER_X, SPEAKER_Y)]
    return holes


# --- Output ------------------------------------------------------------------------------------

def write_svg(path, w, h, r, holes):
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}mm" height="{h}mm" '
           f'viewBox="0 0 {w} {h}">']
    for x, y, d in holes:
        out.append(f'<circle cx="{x:.3f}" cy="{y:.3f}" r="{d / 2:.3f}" fill="none" '
                   f'stroke="{CUT_INNER}" stroke-width="0.1"/>')
    out.append(f'<rect x="0" y="0" width="{w}" height="{h}" rx="{r}" ry="{r}" fill="none" '
               f'stroke="{CUT_OUTER}" stroke-width="0.1"/>')
    out.append('</svg>')
    path.write_text("\n".join(out) + "\n", encoding="utf-8")


def write_dxf(path, w, h, holes):
    """DXF in mm, y up, with real CIRCLE entities and a closed outline."""
    doc = ezdxf.new("R2010", setup=False)
    doc.units = ezdxf.units.MM
    doc.header["$INSUNITS"] = 4
    msp = doc.modelspace()
    msp.add_lwpolyline([(0, 0), (w, 0), (w, h), (0, h)], close=True)
    for x, y, d in holes:
        msp.add_circle((round(x, 3), round(h - y, 3)), d / 2)
    doc.saveas(path)


def _ellipse_dashed(g, cx, cy, rx, ry, colour, width):
    for k in range(0, 360, 6):
        t0, t1 = math.radians(k), math.radians(k + 3)
        g.line([(cx + rx * math.cos(t0), cy + ry * math.sin(t0)),
                (cx + rx * math.cos(t1), cy + ry * math.sin(t1))], fill=colour, width=width)


def preview(path, w, h, r, holes, s=5, countersinks=(), speaker=None):
    """Red acrylic on a dark background, with the speaker opening as a dashed outline."""
    m = 20
    img = Image.new("RGB", (round(w * s) + 2 * m, round(h * s) + 2 * m), (30, 30, 30))
    g = ImageDraw.Draw(img)
    g.rounded_rectangle([m, m, m + w * s, m + h * s], radius=r * s, fill=(150, 20, 25))
    for x, y in countersinks:
        rr = COUNTERSINK_D / 2 * s
        g.ellipse([m + x * s - rr, m + y * s - rr, m + x * s + rr, m + y * s + rr],
                  fill=(110, 12, 16))
    for x, y, d in holes:
        g.ellipse([m + (x - d / 2) * s, m + (y - d / 2) * s,
                   m + (x + d / 2) * s, m + (y + d / 2) * s], fill=(30, 30, 30))
    if speaker:
        cx, cy = speaker
        _ellipse_dashed(g, m + cx * s, m + cy * s, SPEAKER_W / 2 * s, SPEAKER_H / 2 * s,
                        (255, 220, 120), 2)
    img.save(path)


def paper(path, dpi=300):
    """1:1 template on A4 landscape. Black: new panel. Grey: the old holes, to check the fit."""
    pw, ph = 297.0, 210.0
    px = dpi / 25.4
    img = Image.new("RGB", (round(pw * px), round(ph * px)), "white")
    g = ImageDraw.Draw(img)
    ox, oy = (pw - PANEL_W) / 2, (ph - PANEL_H) / 2 + 3

    def P(x, y):
        return (ox + x) * px, (oy + y) * px

    def circle(x, y, d, colour, width):
        x0, y0 = P(x - d / 2, y - d / 2)
        x1, y1 = P(x + d / 2, y + d / 2)
        g.ellipse([x0, y0, x1, y1], outline=colour, width=width)

    def cross(x, y, size, colour, width):
        g.line([P(x - size, y), P(x + size, y)], fill=colour, width=width)
        g.line([P(x, y - size), P(x, y + size)], fill=colour, width=width)

    grey = (170, 170, 170)
    # Old panel: all its holes and the round speaker hole
    for x, y in OLD_SCREWS:
        cross(x, y, 4, grey, 2)
    circle(*OLD_SPEAKER, OLD_SPEAKER_D, grey, 2)
    # New panel
    g.rectangle([*P(0, 0), *P(PANEL_W, PANEL_H)], outline="black", width=3)
    for x, y in SCREWS:
        circle(x, y, SCREW_D, "black", 3)
        circle(x, y, COUNTERSINK_D, (90, 90, 90), 1)
        cross(x, y, 1.0, "black", 1)
    for x, y in grille(SPEAKER_X, SPEAKER_Y):
        circle(x, y, HOLE_D, "black", 2)
    cross(SPEAKER_X, SPEAKER_Y, 2.5, (200, 0, 0), 2)
    cx, cy = P(SPEAKER_X, SPEAKER_Y)
    _ellipse_dashed(g, cx, cy, SPEAKER_W / 2 * px, SPEAKER_H / 2 * px, (200, 0, 0), 2)

    # Scale check: a 100 mm bar
    font = ImageFont.truetype("arial.ttf", round(3 * px))
    bx, by = 20 * px, (ph - 6) * px
    g.line([bx, by, bx + 100 * px, by], fill="black", width=3)
    for t in (0, 50, 100):
        g.line([bx + t * px, by - 2 * px, bx + t * px, by + 0.5 * px], fill="black", width=3)
    g.text((bx + 104 * px, by - 2 * px), "100 mm: print at 100 % (actual size), then check this bar",
           fill="black", font=font)
    g.text((20 * px, 7 * px),
           f"Alphadisplay front panel {PANEL_W} x {PANEL_H} mm, seen from the front.  "
           "Black: new panel.  Grey: old holes.  Red: speaker centre and opening.",
           fill="black", font=font)
    img.save(path, resolution=dpi)


def main():
    holes = panel_holes()
    write_svg(HERE / "alphadisplay-front.svg", PANEL_W, PANEL_H, 0, holes)
    write_dxf(HERE / "alphadisplay-front.dxf", PANEL_W, PANEL_H, holes)
    preview(HERE / "alphadisplay-front.png", PANEL_W, PANEL_H, 0, holes,
            countersinks=SCREWS, speaker=(SPEAKER_X, SPEAKER_Y))
    paper(HERE / "alphadisplay-front-paper.pdf")

    test = [(x, y, HOLE_D) for x, y in grille(COUPON_W / 2, COUPON_H / 2)]
    write_svg(HERE / "grille-test.svg", COUPON_W, COUPON_H, COUPON_R, test)
    preview(HERE / "grille-test.png", COUPON_W, COUPON_H, COUPON_R, test, s=12,
            speaker=(COUPON_W / 2, COUPON_H / 2))

    n = len(holes) - len(SCREWS)
    print(f"panel {PANEL_W} x {PANEL_H} mm, {len(SCREWS)} screw holes, {n} grille holes")


if __name__ == "__main__":
    main()
