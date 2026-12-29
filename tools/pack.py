"""Cuts the rendered sheets, draws the icons and letters, and writes assets/art.bin.   python tools/pack.py"""
import io, math, struct, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageEnhance
HERE = Path(__file__).resolve().parent; PROJ = HERE.parent; ART = PROJ / "build/art"
parts = []


def part(kind, name, v, data): parts.append(kind.encode() + name.encode().ljust(15, b"\0") + struct.pack("<4iI", *(list(v) + [0] * 4)[:4], len(data)) + data)
def png(name, im): b = io.BytesIO(); im.save(b, "PNG", optimize=True); part("P", name, im.size, b.getvalue())
def jpg(name, im): b = io.BytesIO(); im.convert("RGB").save(b, "JPEG", quality=93, subsampling=0); part("P", name, im.size, b.getvalue())


def fit(im, w, h): return im.convert("RGBa").resize((w, h), Image.LANCZOS).convert("RGBA")      # shrink with the edges right
def art(n): return Image.open(ART / (n + ".png")).convert("RGBA")
def deep(im, c=1.35, k=1.10): a = im.getchannel("A"); im = ImageEnhance.Color(im.convert("RGB")).enhance(c); im = ImageEnhance.Contrast(im).enhance(k); im.putalpha(a); return im
def cut(n, unit, w, h, cw, ch):                           # a sheet of 4 x 2: unit = its pixels for one unit of the scene; the middle w x h units of each cell become cw x ch
    im = art(n); X, Y = im.width / 4, im.height / 2; out = Image.new("RGBA", (4 * cw, 2 * ch))
    for r in range(2):
        for c in range(4): x, y = (c + .5) * X, (r + .5) * Y; out.paste(deep(fit(im.crop((round(x - w * unit / 2), round(y - h * unit / 2), round(x + w * unit / 2), round(y + h * unit / 2))), cw, ch)), (c * cw, r * ch))
    return out


def glow(n, power):                                       # soft light, only the see-through part is used
    im = Image.new("RGBA", (n, n)); p = im.load(); c = (n - 1) / 2
    for y in range(n):
        for x in range(n): t = max(0, 1 - math.hypot(x - c, y - c) / (n / 2)); p[x, y] = (255, 255, 255, round(255 * t ** power))
    return im


def icons(s):                                             # what each action looks like: left, right, up, down, shoot, pause
    k = 8; n = s * k; sheet = Image.new("L", (n * 6, n)); d = ImageDraw.Draw(sheet)
    for i, a in enumerate((0, 180, 270, 90)):
        t = Image.new("L", (n, n)); q = ImageDraw.Draw(t); q.polygon([(n * .16, n * .5), (n * .52, n * .16), (n * .52, n * .84)], 255); q.rectangle((n * .5, n * .37, n * .84, n * .63), 255); sheet.paste(t.rotate(a), (i * n, 0))
    x = 4 * n; d.ellipse((x + n * .29, n * .44, x + n * .71, n * .86), 255)
    for a in (-38, 0, 38): c, e = math.sin(math.radians(a)), -math.cos(math.radians(a)); d.line((x + n * (.5 + .31 * c), n * (.65 + .31 * e), x + n * (.5 + .52 * c), n * (.65 + .52 * e)), 255, int(n * .10))
    x = 5 * n; d.rounded_rectangle((x + n * .22, n * .16, x + n * .42, n * .84), n * .05, 255); d.rounded_rectangle((x + n * .58, n * .16, x + n * .78, n * .84), n * .05, 255)
    a = sheet.resize((s * 6, s), Image.LANCZOS); im = Image.new("RGBA", a.size, "white"); im.putalpha(a); return im


def shapes(s, fs):                                        # masks in a row
    k = 8; n = s * k; sheet = Image.new("L", (n * len(fs), n)); d = ImageDraw.Draw(sheet)
    for i, f in enumerate(fs): f(d, i * n, n)
    a = sheet.resize((s * len(fs), s), Image.LANCZOS); im = Image.new("RGBA", a.size, "white"); im.putalpha(a); return im
def star(d, x, n): d.polygon([(x + n * (.5 + (.48 if k % 2 == 0 else .21) * math.sin(k * math.pi / 5)), n * (.53 - (.48 if k % 2 == 0 else .21) * math.cos(k * math.pi / 5))) for k in range(10)], 255)
def split(d, x, n): d.ellipse((x + n * .08, n * .40, x + n * .46, n * .78), 255); d.ellipse((x + n * .54, n * .40, x + n * .92, n * .78), 255); d.polygon([(x + n * .5, n * .12), (x + n * .60, n * .34), (x + n * .40, n * .34)], 255)
def blast(d, x, n): d.polygon([(x + n * (.5 + (.48 if k % 2 == 0 else .25) * math.sin(k * math.pi / 8)), n * (.5 - (.48 if k % 2 == 0 else .25) * math.cos(k * math.pi / 8))) for k in range(16)], 255)
def longaim(d, x, n):
    for a, b in ((.12, .14), (.27, .36), (.42, .58), (.57, .80), (.70, .58), (.83, .36), (.94, .16)): d.ellipse((x + n * (a - .065), n * (b - .065), x + n * (a + .065), n * (b + .065)), 255)
def fire(d, x, n): d.polygon([(x + n * a, n * b) for a, b in ((.52, .04), (.60, .24), (.76, .38), (.84, .60), (.76, .82), (.58, .95), (.40, .95), (.23, .82), (.16, .60), (.24, .42), (.34, .50), (.36, .26))], 255); d.polygon([(x + n * a, n * b) for a, b in ((.52, .50), (.62, .68), (.60, .82), (.50, .88), (.40, .82), (.38, .68))], 0)
def lock(d, x, n): d.arc((x + n * .28, n * .08, x + n * .72, n * .62), 180, 360, 255, int(n * .10)); d.rectangle((x + n * .28, n * .34, x + n * .375, n * .5), 255); d.rectangle((x + n * .625, n * .34, x + n * .72, n * .5), 255); d.rounded_rectangle((x + n * .16, n * .46, x + n * .84, n * .92), n * .08, 255)


def font(name, file, size):
    f = ImageFont.truetype(str(HERE / "fonts" / file), size); out = b""
    for c in map(chr, range(32, 127)):
        x0, y0, x1, y1 = f.getbbox(c); w, h = max(0, x1 - x0), max(0, y1 - y0); data = b""
        if w and h: im = Image.new("L", (w, h)); ImageDraw.Draw(im).text((-x0, -y0), c, 255, f); data = im.tobytes()
        adv = round(f.getlength("0")) if c.isdigit() else round(f.getlength(c))
        if c.isdigit(): x0 += (adv - round(f.getlength(c))) // 2      # digits all as wide as 0, so that a running score stands still
        out += struct.pack("<5h", w if data else 0, h if data else 0, x0, y0, adv) + data
    part("F", name, (size,), out)


def scene(n):
    im = art(n).convert("RGB")
    if n == "plain": im = ImageEnhance.Brightness(im.filter(ImageFilter.GaussianBlur(7))).enhance(.52)      # quiet, for pages with words
    if n.startswith("world"):                             # behind the pegs: darker and softer, so that nothing there looks like a peg
        m = Image.new("L", im.size, 0); q = ImageDraw.Draw(m); q.rectangle((256, 26, 1024, 800), 255); soft = ImageEnhance.Brightness(im.filter(ImageFilter.GaussianBlur(3.2))).enhance((.95, .50, .46, .42, .46)[int(n[-1])]); im = Image.composite(soft, ImageEnhance.Brightness(im).enhance(.92), m.filter(ImageFilter.GaussianBlur(3)))
        m = Image.new("L", im.size, 0); q = ImageDraw.Draw(m)
        for x, y, w, h in ((24, 110, 192, 112), (24, 236, 192, 112), (24, 362, 192, 414), (1064, 124, 192, 316), (1064, 454, 192, 116)): q.rounded_rectangle((x + 10, y + 10, x + w - 10, y + h - 10), 14, 255)
        im = Image.composite(ImageEnhance.Brightness(im).enhance(.38), im, m.filter(ImageFilter.GaussianBlur(4)))
    return im


def main():
    for n in ["title", "plain"] + ["world%d" % k for k in range(5)]: jpg(n, scene(n))
    png("pegs", cut("pegs", 1280 / 6, 1, 1, 40, 40)); png("pegsbig", cut("pegs", 1280 / 6, 1, 1, 72, 72)); png("bricks", cut("bricks", 200, 1.6, .8, 64, 32))
    png("ball", fit(art("ball"), 26, 26)); png("ballbig", fit(art("ball"), 40, 40)); png("crate", deep(fit(art("crate"), 200, 100), 1.15, 1.05)); png("cannon", fit(art("cannon"), 180, 180))
    for n in ("fire", "fire_on"): png(n, deep(fit(art(n), 180, 180), 1.2))
    for n, p in ((16, 1.6), (40, 1.8), (96, 1.9), (240, 2.2)): png("glow%d" % n, glow(n, p))
    png("dot", shapes(10, [lambda d, x, n: d.ellipse((x + n * .1, n * .1, x + n * .9, n * .9), 255)])); png("icons", icons(40)); png("icons26", icons(26)); png("powers", shapes(48, [split, blast, longaim, fire])); png("star", shapes(26, [star, lock])); png("starbig", shapes(84, [star]))
    m = Image.open(HERE / "brand/greasy-wtf-mask.png"); m = m.getchannel("A") if "A" in m.getbands() else m.convert("L"); w = 100; m = m.resize((w, round(m.height * w / m.width)), Image.LANCZOS); g = Image.new("RGBA", m.size, "white"); g.putalpha(m); png("mark", g)
    B, A = "BarlowSemiCondensed-SemiBold.ttf", "ArchivoBlack-Regular.ttf"
    for n, f, s in (("small", B, 24), ("text", B, 30), ("big", B, 46), ("head", A, 48), ("huge", A, 84)): font(n, f, s)
    (PROJ / "assets").mkdir(exist_ok=True); (PROJ / "assets/art.bin").write_bytes(b"PZP1" + b"".join(parts)); print("art.bin %.1f MB" % (sum(map(len, parts)) / 1e6))
    # the picture in the MPC's menu: three pegs and the ball
    t = Image.new("RGBA", (280, 280)); p = cut("pegs", 1280 / 6, .78, .78, 132, 132)
    for i, on, x, y in ((0, 0, 2, 142), (1, 1, 146, 142), (3, 1, 2, 8)): t.alpha_composite(p.crop((i * 132, on * 132, i * 132 + 132, on * 132 + 132)), (x, y))
    t.alpha_composite(fit(art("ball"), 112, 112), (156, 16)); t.resize((70, 70), Image.LANCZOS).save(PROJ / "assets/button.png")


main()
