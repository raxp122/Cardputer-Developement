#!/usr/bin/env python3
"""Generates main/fonts/assets.c: anti-aliased fonts (4 bits per pixel, Latin-1) and the app
icons (drawn here with simple shapes, 4x oversampled). The output is committed: the CI does not
need the TTF files. Run again after changing fonts or icons:

    python3 tools/gen_assets.py

Fonts: DejaVu Sans (Bitstream Vera license, free to embed).
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "main", "fonts", "assets.c")
FONT_DIRS = ["/usr/share/fonts/truetype/dejavu", "/usr/share/fonts/TTF", "/usr/share/fonts/dejavu"]

FONTS = [
    # name, file, pixel size
    ("font_s", "DejaVuSans.ttf", 10),
    ("font_m", "DejaVuSans.ttf", 12),
    ("font_b", "DejaVuSans-Bold.ttf", 12),
    ("font_l", "DejaVuSans-Bold.ttf", 17),
    ("font_xl", "DejaVuSans-Bold.ttf", 30),
]
FIRST, LAST = 0x20, 0xFF


def find_font(name):
    for d in FONT_DIRS:
        p = os.path.join(d, name)
        if os.path.exists(p):
            return p
    sys.exit(f"font {name} not found (install fonts-dejavu)")


def pack4(img):
    """L image -> 4 bpp bytes, two pixels per byte (high nibble first), rows not padded."""
    w, h = img.size
    px = img.load()
    vals = [min(15, (px[x, y] + 8) >> 4) for y in range(h) for x in range(w)]
    if len(vals) % 2:
        vals.append(0)
    return bytes((vals[i] << 4) | vals[i + 1] for i in range(0, len(vals), 2))


def gen_font(name, file, size):
    f = ImageFont.truetype(find_font(file), size)
    ascent, descent = f.getmetrics()
    glyphs, data = [], bytearray()
    for cp in range(FIRST, LAST + 1):
        ch = chr(cp)
        adv = int(round(f.getlength(ch))) if (cp < 0x7F or cp >= 0xA0) else 0
        bbox = f.getbbox(ch) if adv else (0, 0, 0, 0)
        x0, y0, x1, y1 = bbox
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        if cp == 0x20 or cp == 0xA0 or not adv:
            w = h = 0
        off = len(data)
        if w and h:
            img = Image.new("L", (w, h), 0)
            ImageDraw.Draw(img).text((-x0, -y0), ch, font=f, fill=255)
            data += pack4(img)
        glyphs.append((off, w, h, x0, y0, adv))
    out = [f"static const uint8_t {name}_bmp[] = {{"]
    for i in range(0, len(data), 24):
        out.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 24]) + ",")
    out.append("};")
    out.append(f"static const glyph_t {name}_glyphs[] = {{")
    for i, (off, w, h, x0, y0, adv) in enumerate(glyphs):
        out.append(f"    {{{off}, {w}, {h}, {x0}, {y0}, {adv}}},  // 0x{FIRST + i:02x}")
    out.append("};")
    out.append(f"const font_t {name} = {{{ascent + descent}, {ascent}, {FIRST}, {LAST - FIRST + 1}, "
               f"{name}_glyphs, {name}_bmp}};")
    return "\n".join(out), len(data)


# ---------------- icons (white shapes on transparent, tinted when drawn) ----------------
S = 4  # oversampling


def canvas(n):
    img = Image.new("L", (n * S, n * S), 0)
    return img, ImageDraw.Draw(img)


def finish(img, n):
    return img.resize((n, n), Image.LANCZOS)


def icon_apps(n):
    img, d = canvas(n)
    u = n * S
    g, m = u * 0.10, u * 0.14
    c = (u - 2 * m - g) / 2
    for i in range(2):
        for j in range(2):
            x, y = m + i * (c + g), m + j * (c + g)
            d.rounded_rectangle([x, y, x + c, y + c], radius=c * 0.28, fill=255)
    return finish(img, n)


def icon_wifi(n):
    img, d = canvas(n)
    u = n * S
    cx, cy = u / 2, u * 0.80
    w = u * 0.085
    for r in (u * 0.62, u * 0.42, u * 0.22):
        d.arc([cx - r, cy - r, cx + r, cy + r], 225, 315, fill=255, width=int(w))
    r = u * 0.075
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=255)
    return finish(img, n)


def icon_update(n):
    img, d = canvas(n)
    u = n * S
    w = int(u * 0.09)
    # tray
    d.line([(u * 0.16, u * 0.62), (u * 0.16, u * 0.84), (u * 0.84, u * 0.84), (u * 0.84, u * 0.62)],
           fill=255, width=w, joint="curve")
    # arrow down
    d.line([(u / 2, u * 0.12), (u / 2, u * 0.62)], fill=255, width=w)
    d.polygon([(u * 0.28, u * 0.44), (u * 0.72, u * 0.44), (u / 2, u * 0.70)], fill=255)
    return finish(img, n)


def icon_gear(n):
    img, d = canvas(n)
    u = n * S
    cx = cy = u / 2
    ro, ri, teeth = u * 0.44, u * 0.33, 8
    pts = []
    for k in range(teeth * 4):
        a = 2 * math.pi * k / (teeth * 4)
        r = ro if (k % 4) in (0, 1) else ri
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    d.polygon(pts, fill=255)
    h = u * 0.14
    d.ellipse([cx - h, cy - h, cx + h, cy + h], fill=0)
    return finish(img, n)


def icon_info(n):
    img, d = canvas(n)
    u = n * S
    w = int(u * 0.08)
    m = u * 0.08
    d.ellipse([m, m, u - m, u - m], outline=255, width=w)
    r = u * 0.065
    d.ellipse([u / 2 - r, u * 0.27 - r, u / 2 + r, u * 0.27 + r], fill=255)
    d.rounded_rectangle([u / 2 - u * 0.055, u * 0.40, u / 2 + u * 0.055, u * 0.74], radius=u * 0.03, fill=255)
    return finish(img, n)


def icon_keys(n):
    img, d = canvas(n)
    u = n * S
    w = int(u * 0.07)
    d.rounded_rectangle([u * 0.06, u * 0.22, u * 0.94, u * 0.78], radius=u * 0.1, outline=255, width=w)
    k = u * 0.1
    for row, y in enumerate((u * 0.34, u * 0.48)):
        for i in range(5):
            x = u * 0.17 + i * u * 0.145 + (row * u * 0.07)
            if x + k > u * 0.86:
                continue
            d.rectangle([x, y, x + k, y + k * 0.9], fill=255)
    d.rectangle([u * 0.28, u * 0.62, u * 0.72, u * 0.62 + k * 0.8], fill=255)
    return finish(img, n)


def icon_folder(n):
    img, d = canvas(n)
    u = n * S
    d.rounded_rectangle([u * 0.08, u * 0.22, u * 0.48, u * 0.40], radius=u * 0.05, fill=255)
    d.rounded_rectangle([u * 0.08, u * 0.30, u * 0.92, u * 0.80], radius=u * 0.07, fill=255)
    return finish(img, n)


def icon_lock(n):
    img, d = canvas(n)
    u = n * S
    w = int(u * 0.13)
    d.arc([u * 0.28, u * 0.08, u * 0.72, u * 0.62], 180, 360, fill=255, width=w)
    d.line([(u * 0.28 + w / 2, u * 0.35), (u * 0.28 + w / 2, u * 0.5)], fill=255, width=w)
    d.line([(u * 0.72 - w / 2, u * 0.35), (u * 0.72 - w / 2, u * 0.5)], fill=255, width=w)
    d.rounded_rectangle([u * 0.16, u * 0.45, u * 0.84, u * 0.94], radius=u * 0.08, fill=255)
    return finish(img, n)


def icon_grove(n):
    """a 4-pin connector with its cable"""
    img, d = canvas(n)
    u = n * S
    w = int(u * 0.07)
    d.rounded_rectangle([u * 0.14, u * 0.10, u * 0.86, u * 0.46], radius=u * 0.06, outline=255, width=w)
    for i in range(4):
        x = u * (0.25 + i * 0.167)
        d.rectangle([x - u * 0.035, u * 0.20, x + u * 0.035, u * 0.34], fill=255)
        d.line([(x, u * 0.46), (x, u * 0.62 + (i % 2) * u * 0.04), (u / 2 + (x - u / 2) * 0.3, u * 0.90)],
               fill=255, width=w, joint="curve")
    return finish(img, n)


def icon_store(n):
    """a bag with a plus: the app catalogue"""
    img, d = canvas(n)
    u = n * S
    w = int(u * 0.09)
    d.arc([u * 0.32, u * 0.08, u * 0.68, u * 0.50], 180, 360, fill=255, width=w)
    d.rounded_rectangle([u * 0.14, u * 0.30, u * 0.86, u * 0.92], radius=u * 0.10, fill=255)
    k = u * 0.07
    d.rectangle([u / 2 - k, u * 0.44, u / 2 + k, u * 0.80], fill=0)
    d.rectangle([u * 0.32, u * 0.62 - k, u * 0.68, u * 0.62 + k], fill=0)
    return finish(img, n)


def icon_search(n):
    """a magnifying glass: search the apps"""
    img, d = canvas(n)
    u = n * S
    w = u * 0.11
    d.ellipse([u * 0.12, u * 0.12, u * 0.66, u * 0.66], outline=255, width=int(w))
    d.line([u * 0.58, u * 0.58, u * 0.86, u * 0.86], fill=255, width=int(w * 1.4))
    r = w * 0.7
    d.ellipse([u * 0.86 - r, u * 0.86 - r, u * 0.86 + r, u * 0.86 + r], fill=255)
    return finish(img, n)


ICONS = [
    # name, function, size
    ("icon_apps", icon_apps, 36),
    ("icon_wifi", icon_wifi, 36),
    ("icon_update", icon_update, 36),
    ("icon_gear", icon_gear, 36),
    ("icon_info", icon_info, 36),
    ("icon_keys", icon_keys, 36),
    ("icon_folder", icon_folder, 36),
    ("icon_grove", icon_grove, 36),
    ("icon_search", icon_search, 36),
    ("icon_apps_s", icon_apps, 22),
    ("icon_wifi_s", icon_wifi, 22),
    ("icon_update_s", icon_update, 22),
    ("icon_gear_s", icon_gear, 22),
    ("icon_info_s", icon_info, 22),
    ("icon_keys_s", icon_keys, 22),
    ("icon_folder_s", icon_folder, 22),
    ("icon_grove_s", icon_grove, 22),
    ("icon_store_s", icon_store, 22),
    ("icon_search_s", icon_search, 22),
    ("icon_lock_xs", icon_lock, 9),
]


def gen_icon(name, fn, n):
    img = fn(n)
    data = pack4(img)
    out = [f"static const uint8_t {name}_a4[] = {{"]
    for i in range(0, len(data), 24):
        out.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 24]) + ",")
    out.append("};")
    out.append(f"const icon_t {name} = {{{n}, {n}, {name}_a4}};")
    return "\n".join(out), img


def main():
    parts = ["// Generated by tools/gen_assets.py: do not edit.", '#include "gfx.h"', ""]
    total = 0
    for name, file, size in FONTS:
        src, n = gen_font(name, file, size)
        parts += [src, ""]
        total += n
    preview = Image.new("L", (sum(n + 4 for _, _, n in ICONS), 40), 0)
    x = 0
    for name, fn, n in ICONS:
        src, img = gen_icon(name, fn, n)
        parts += [src, ""]
        preview.paste(img, (x, 0))
        x += n + 4
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w") as fh:
        fh.write("\n".join(parts))
    os.makedirs(os.path.join(ROOT, "tools", "sim", "out"), exist_ok=True)
    preview.save(os.path.join(ROOT, "tools", "sim", "out", "icons.png"))
    print(f"wrote {OUT} ({total} bytes of glyphs)")


if __name__ == "__main__":
    main()
