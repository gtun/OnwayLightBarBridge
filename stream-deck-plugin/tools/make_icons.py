# Draws the plugin's icons with Pillow (supersampled for smooth edges).
import math, os, sys
from PIL import Image, ImageDraw

ROOT = sys.argv[1]
WHITE = (255, 255, 255, 255)
AMBER = (255, 196, 90, 255)
BG = (34, 34, 38, 255)

def canvas(size, bg=None):
    s = size * 8
    img = Image.new("RGBA", (s, s), bg or (0, 0, 0, 0))
    return img, ImageDraw.Draw(img), s

def finish(img, size, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.resize((size, size), Image.LANCZOS).save(path)

def sun(d, s, color, cx=None, cy=None, scale=1.0):
    cx = s / 2 if cx is None else cx
    cy = s / 2 if cy is None else cy
    r = s * 0.17 * scale
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=color)
    w = max(2, int(s * 0.075 * scale))
    for i in range(8):
        a = i * math.pi / 4
        r1, r2 = s * 0.27 * scale, s * 0.40 * scale
        d.line([cx + r1 * math.cos(a), cy + r1 * math.sin(a), cx + r2 * math.cos(a), cy + r2 * math.sin(a)], fill=color, width=w)
        for (x, y) in [(cx + r2 * math.cos(a), cy + r2 * math.sin(a)), (cx + r1 * math.cos(a), cy + r1 * math.sin(a))]:
            d.ellipse([x - w / 2, y - w / 2, x + w / 2, y + w / 2], fill=color)

def thermo(d, s, color):
    w = s * 0.075
    cx = s * 0.5
    top, bottom = s * 0.12, s * 0.62
    tube = s * 0.11
    d.rounded_rectangle([cx - tube, top, cx + tube, bottom + tube], radius=tube, outline=color, width=int(w))
    r = s * 0.2
    by = s * 0.72
    d.ellipse([cx - r, by - r, cx + r, by + r], fill=color)
    d.rectangle([cx - tube * 0.45, s * 0.35, cx + tube * 0.45, by], fill=color)

def power(d, s, color):
    w = int(s * 0.09)
    c = s / 2
    r = s * 0.3
    d.arc([c - r, c - r + s * 0.04, c + r, c + r + s * 0.04], start=-60, end=240, fill=color, width=w)
    d.line([c, s * 0.12, c, s * 0.5], fill=color, width=w)
    for y in (s * 0.12, s * 0.5):
        d.ellipse([c - w / 2, y - w / 2, c + w / 2, y + w / 2], fill=color)

def lightbar(d, s, color, glow):
    # a curved bar with light falling below it
    d.rounded_rectangle([s * 0.14, s * 0.26, s * 0.86, s * 0.36], radius=s * 0.05, fill=color)
    d.polygon([(s * 0.2, s * 0.38), (s * 0.8, s * 0.38), (s * 0.92, s * 0.82), (s * 0.08, s * 0.82)], fill=glow)

def make(name, draw_fn, sizes, path, bg=None, color=WHITE, rounded=False):
    for size, suffix in sizes:
        img, d, s = canvas(size, None)
        if bg:
            if rounded:
                d.rounded_rectangle([0, 0, s - 1, s - 1], radius=s * 0.18, fill=bg)
            else:
                d.rectangle([0, 0, s, s], fill=bg)
        draw_fn(d, s, color)
        finish(img, size, f"{ROOT}/{path}{suffix}.png")

def padded(fn, pad):
    def inner(d, s, color):
        sub = Image.new("RGBA", (s, s), (0, 0, 0, 0))
        sd = ImageDraw.Draw(sub)
        fn(sd, s, color)
        inner_size = int(s * (1 - 2 * pad))
        sub = sub.resize((inner_size, inner_size), Image.LANCZOS)
        d._image.alpha_composite(sub, (int(s * pad), int(s * pad)))
    return inner

ICON = [(20, ""), (40, "@2x")]
KEY = [(72, ""), (144, "@2x")]

for name, fn in [("brightness", sun), ("temperature", thermo), ("power", power)]:
    make(name, fn, ICON, f"imgs/actions/{name}/icon")
    make(name, padded(fn, 0.18), KEY, f"imgs/actions/{name}/key", bg=BG, color=AMBER if name != "power" else WHITE)
    make(name, fn, KEY, f"imgs/actions/{name}/dial", color=AMBER if name != "power" else WHITE)

make("category", lambda d, s, c: lightbar(d, s, c, (255, 255, 255, 120)), [(28, ""), (56, "@2x")], "imgs/plugin/category-icon")

for size, suffix in [(288, ""), (512, "@2x")]:
    img, d, s = canvas(size, BG)
    lightbar(d, s, AMBER, (255, 196, 90, 70))
    finish(img.convert("RGB"), size, f"{ROOT}/imgs/plugin/marketplace{suffix}.png")
print("icons done")
