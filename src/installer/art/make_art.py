#!/usr/bin/env python3
"""make_art.py - generate the TI Revive installer artwork (own design, no Access/Kemper material).

The mark is "TIR": T, I and R drawn with one stroke width on a 64-unit grid, the I in the site's red (the lit I),
the R a little apart from it (chosen by the maintainer 2026-12-08 from the logo proposals). Colours are the
website's dark theme (site/src/style.css).

WiX UI bitmaps (TI Revive.msi):
  dialog.bmp 493x312  Welcome/Finish pages: WiX draws its text on the white right part (x >= 164),
                      so the art lives in the left 164 px panel.
  banner.bmp 493x58   inner pages: WiX draws the title black on the left, so the art sits on the right.
Burn bundle (TIReviveSetup.wxs, own window: bundle/theme.xml):
  tirevive.ico        icon of setup.exe and its "Installed apps" entry (16-256 px, each size drawn on its own).
  logo.png 64x64      top left of the setup window (bundle/theme.xml).
Font (the small line on the welcome panel): Noto Sans (SIL Open Font License).
Run: python3 src/installer/art/make_art.py [dialog banner icon logo]
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
# TIREVIVE_FONT_DIR: folder with NotoSans-Regular.ttf where it is not installed (Windows)
FONT_DIR = os.environ.get("TIREVIVE_FONT_DIR", "/usr/share/fonts/truetype/noto")
FONT_REG = os.path.join(FONT_DIR, "NotoSans-Regular.ttf")

BG = (13, 14, 16)        # --bg
TEXT = (235, 232, 225)   # --text
SOFT = (142, 139, 132)   # --soft
RED = (229, 64, 46)      # the red of the site's favicon and preview image
LINE = (223, 221, 214)   # --line, light theme
WHITE = (255, 255, 255)
SS = 8                   # supersampling: shapes are drawn this much larger, then scaled down

# the mark on its 64-unit grid: cap height 24 (y 20-44), stroke 5, T 21 wide, gap T-I 3.5, gap I-R 5.5, R 19 wide
GAP_IR = 5.5
MARK_W = 21 + 3.5 + 5 + GAP_IR + 19


def draw_tir(d, ox, oy, u, text=TEXT, lit=RED, ground=BG):
    """Draw TIR with its top-left letter corner at (ox, oy); u = pixels per grid unit (already supersampled)."""
    def rect(x, y, w, h, fill):
        d.rectangle([ox + x * u, oy + y * u, ox + (x + w) * u, oy + (y + h) * u], fill=fill)  # touching parts overlap: no seams
    rect(0, 0, 21, 5, text)          # T
    rect(8, 0, 5, 24, text)
    i = 24.5
    rect(i, 0, 5, 24, lit)           # the lit I
    r = i + 5 + GAP_IR
    rect(r, 0, 5, 24, text)          # R: stem, bowl (half ring, centre r+12 / 7, radii 7 and 2), leg
    rect(r + 5, 0, 7, 5, text)
    rect(r + 5, 9, 7, 5, text)
    cx, cy = ox + (r + 12) * u, oy + 7 * u
    d.pieslice([cx - 7 * u, cy - 7 * u, cx + 7 * u, cy + 7 * u], -90, 90, fill=text)
    d.pieslice([cx - 2 * u, cy - 2 * u, cx + 2 * u, cy + 2 * u], -90, 90, fill=ground)
    d.polygon([(ox + (r + 8) * u, oy + 13.5 * u), (ox + (r + 13.2) * u, oy + 13.5 * u),
               (ox + (r + 19) * u, oy + 24 * u), (ox + (r + 13.8) * u, oy + 24 * u)], fill=text)


def tir_image(width_px, ground=BG):
    """The mark alone on `ground`, `width_px` wide, height from the grid (24 of MARK_W units)."""
    u = width_px * SS / MARK_W
    big = Image.new("RGB", (width_px * SS, round(24 * u)), ground)
    draw_tir(ImageDraw.Draw(big), 0, 0, u, ground=ground)
    return big.resize((width_px, round(24 * u / SS)), Image.LANCZOS)


def tile(size):
    """The icon: TIR on a dark rounded tile (64-unit grid, corner radius 14), transparent corners."""
    s = size * SS
    u = s / 64
    big = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    d.rounded_rectangle([0, 0, s - 1, s - 1], radius=14 * u, fill=BG + (255,))
    draw_tir(d, (64 - MARK_W) / 2 * u, 20 * u, u, ground=BG + (255,))
    return big.resize((size, size), Image.LANCZOS)


def dialog():
    w, h, panel = 493, 312, 164
    img = Image.new("RGB", (w, h), WHITE)
    img.paste(Image.new("RGB", (panel, h), BG), (0, 0))
    mark = tir_image(112)
    img.paste(mark, (22, 40))
    d = ImageDraw.Draw(img)
    small = ImageFont.truetype(FONT_REG, 10)
    for k, line in enumerate(("TI Revive: the Access", "Virus TI on Windows 11,", "without the old drivers")):
        d.text((22, 254 + 14 * k), line, font=small, fill=SOFT)
    img.save(os.path.join(HERE, "dialog.bmp"))


def banner():
    w, h, art_w = 493, 58, 104
    img = Image.new("RGB", (w, h), WHITE)
    img.paste(Image.new("RGB", (art_w, h), BG), (w - art_w, 0))
    mark = tir_image(72)
    img.paste(mark, (w - art_w + (art_w - mark.width) // 2, (h - mark.height) // 2))
    ImageDraw.Draw(img).line([(0, h - 1), (w - art_w - 1, h - 1)], fill=LINE, width=1)
    img.save(os.path.join(HERE, "banner.bmp"))


def icon():
    sizes = (256, 64, 48, 32, 24, 16)
    imgs = [tile(s) for s in sizes]
    imgs[0].save(os.path.join(HERE, "tirevive.ico"), sizes=[(s, s) for s in sizes], append_images=imgs[1:])


def logo():
    tile(64).save(os.path.join(HERE, "logo.png"))


if __name__ == "__main__":
    jobs = {"dialog": (dialog, "dialog.bmp"), "banner": (banner, "banner.bmp"), "icon": (icon, "tirevive.ico"),
            "logo": (logo, "logo.png")}
    for name in sys.argv[1:] or list(jobs):
        fn, out = jobs[name]
        fn()
        print("wrote", os.path.join(HERE, out))
