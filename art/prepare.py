"""Prepare a tile-free panorama and indexed, embedded pixel data."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter
import random
import math

root = Path(__file__).resolve().parents[1]
out = root / "build"
out.mkdir(exist_ok=True)
random.seed(328)
rand = random.randint
source = Image.open(root / "art/blue-hour.png").convert("RGB")


def scaled(width, height):
    return source.resize((width, height), Image.Resampling.LANCZOS).filter(
        ImageFilter.UnsharpMask(radius=1, percent=85, threshold=4))


def blend(a, b, t):
    t = min(1, max(t, 0))
    return tuple(round(i + (j - i) * t) for i, j in zip(a, b))


W = 1536
img = scaled(414, 270)
panel = Image.new("RGB", (W, 240))
edge = W - img.width
panel.paste(img, (edge, 0))
for y in range(240):
    strip = [img.getpixel((i, y)) for i in range(16)]
    mid = tuple(sorted(row)[7] for row in zip(*strip))
    for x in range(edge):
        a = img.getpixel((rand(0, 28), y))
        panel.putpixel((x, y), blend(mid, a, .12))

d = ImageDraw.Draw(panel)
for i in range(860):
    x, y = rand(0, edge - 1), rand(1, 92)
    col = blend(panel.getpixel((x, y)), (200, 220, 255), random.uniform(.12, .95))
    d.point((x, y), col)
    if i % 33 == 0:
        for dx, dy in [(1, 0), (0, 1), (-1, 0), (0, -1)]:
            d.point((x + dx, y + dy), blend(panel.getpixel((x, y)), (37, 58, 127), .68))

# Narrow slivers of cloud and two receding ridges beyond the bay.
for i in range(27):
    cx, cy = rand(0, edge - 8), rand(46, 98)
    slope = random.uniform(-.15, .12)
    for j in range(45):
        r = int(random.gauss(0, 17))
        x = cx + r
        y = int(cy + slope * r + random.gauss(0, 1.6))
        if 0 <= x < edge and 0 < y < 100:
            c = blend(panel.getpixel((x, y)), (252, 169, 218), random.uniform(.1, .36))
            d.line((x, y, min(edge - 1, x + rand(1, 7)), y), c)
for i in range(2):
    for x in range(edge):
        t = edge - x
        h = (8 + 4 * math.sin(t * .044 + i) + 3 * math.sin(t * .093)
             + 1.5 * math.cos(t * .21) + random.random())
        h = int(4 + (h - i * 6) * min(t / 32, 1))
        if h > 0:
            d.line((x, 115 - h, x, 115), (65, 80, 163) if i == 0 else (32, 53, 129))
for i in range(5400):
    x, y = rand(0, edge - 1), rand(117, 239)
    c = blend(panel.getpixel((x, y)), random.choice([(10, 12, 51), (45, 105, 218)]),
              random.uniform(.04, .34))
    d.line((x, y, min(edge - 1, x + rand(1, 10)), y), c)
for i in range(68):
    x = rand(0, edge - 3)
    for j in range(rand(1, 5)):
        a = x + rand(-3, 3)
        d.point((a, rand(114, 116)), random.choice(["#f8b187", "#ffd6ac", "#ffffff"]))
        for k in range(5):
            b = rand(118, 144)
            if 0 <= a < edge:
                d.line((a, b, a + rand(0, 2), b), blend(panel.getpixel((a, b)), (244, 154, 171), .32))

portrait = scaled(360, 240).crop((108, 0, 348, 240))
panel.paste(img, (edge, 0))
atlas = Image.new("RGB", (240, 240 + W))
atlas.paste(panel.transpose(Image.Transpose.TRANSPOSE), (0, 0))
atlas.paste(portrait, (0, W))
indexed = atlas.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
palette = indexed.getpalette()
with (out / "panorama.h").open("w") as f:
    f.write("static const unsigned int palette[256] = {\n")
    for i in range(0, len(palette), 3):
        f.write("0x%02x%02x%02x," % tuple(palette[i:i+3]))
    f.write("\n};\nstatic const unsigned char atlas[][240] = {\n")
    for y in range(atlas.height):
        f.write("{" + ",".join(str(indexed.getpixel((x, y))) for x in range(240)) + "},\n")
    f.write("};\n")

icon = source.crop((916, 497, 1460, 1041)).resize((256, 256))
icon = ImageEnhance.Brightness(icon).enhance(1.25).convert("RGBA")
mask = Image.new("L", (256, 256), 0)
ImageDraw.Draw(mask).rounded_rectangle((0, 0, 255, 255), radius=54, fill=255)
icon.putalpha(mask)
icon.save(out / "umi.ico", sizes=[(i, i) for i in (16, 24, 32, 48, 64, 128, 256)])
icon.save(out / "umi.icns")
