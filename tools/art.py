# Logo e icona originali, ispirati a Fightin' Spirit / Perpetual Craze (nessuna grafica del gioco)
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
import math, sys
T = 'third/Anton-Regular.ttf'; B = 'third/BarlowSemiCondensed-SemiBold.ttf'
S = 4  # supersampling

def grad(w, h, stops):
    g = Image.new('RGB', (w, h)); d = ImageDraw.Draw(g)
    for y in range(h):
        t = y / max(1, h - 1)
        for i in range(len(stops) - 1):
            a, ca = stops[i]; b, cb = stops[i + 1]
            if a <= t <= b:
                k = (t - a) / (b - a); c = tuple(int(ca[j] + (cb[j] - ca[j]) * k) for j in range(3)); break
        d.line([(0, y), (w, y)], fill=c)
    return g

def text_mask(txt, font, size, w, h, x, y, skew=0.0):
    m = Image.new('L', (w, h), 0); ImageDraw.Draw(m).text((x, y), txt, font=ImageFont.truetype(font, size), fill=255)
    if skew: m = m.transform(m.size, Image.AFFINE, (1, skew, -skew * h / 2, 0, 1, 0), Image.BICUBIC)
    return m

def dilate(m, r): return m.filter(ImageFilter.MaxFilter(2 * r + 1))

def layer(base, col_img, mask):
    base.paste(col_img, (0, 0), mask)

def lightning(w, h, x0, y0, x1, y1, seed=3, width=6):
    import random; random.seed(seed)
    m = Image.new('L', (w, h), 0); d = ImageDraw.Draw(m)
    pts = [(x0, y0)]; n = 9
    for i in range(1, n):
        t = i / n; pts.append((x0 + (x1 - x0) * t + random.uniform(-1, 1) * w * 0.035, y0 + (y1 - y0) * t))
    pts.append((x1, y1)); d.line(pts, fill=255, width=width, joint='curve')
    return m

FIRE = [(0, (255, 244, 170)), (0.35, (255, 196, 60)), (0.65, (240, 96, 24)), (1, (150, 20, 10))]
STEEL = [(0, (255, 255, 255)), (0.45, (170, 205, 255)), (0.75, (70, 130, 240)), (1, (30, 60, 150))]
BRONZE = (214, 158, 82)


import random
STONE = [(0, (250, 236, 200)), (0.5, (222, 196, 150)), (1, (160, 120, 78))]
def stone(w, h, m, seed=5):
    """pietra sabbiosa con grana e crepe (come PERPETUAL)"""
    random.seed(seed)
    base = grad(w, h, STONE)
    noise = Image.effect_noise((w // 4, h // 4), 40).resize((w, h), Image.BICUBIC)
    base = ImageChops.add(base, Image.merge('RGB', [noise.point(lambda v: (v - 128) // 3 + 128)] * 3), 1, -128)
    cr = Image.new('L', (w, h), 0); d = ImageDraw.Draw(cr)
    bb = m.getbbox()
    for _ in range(int((bb[2] - bb[0]) / (40 * S))):
        x, y = random.uniform(bb[0], bb[2]), random.uniform(bb[1], bb[3]); pts = [(x, y)]
        for k in range(random.randint(3, 6)): x += random.uniform(-14, 14) * S; y += random.uniform(-10, 10) * S; pts.append((x, y))
        d.line(pts, fill=255, width=2 * S)
    base.paste((90, 60, 30), (0, 0), ImageChops.multiply(cr, m))
    return base

def extrude_down(img, m, steps, col_top, col_bot, dx=1, dy=1):
    for k in range(steps, 0, -1):
        t = k / steps; c = tuple(int(col_top[j] + (col_bot[j] - col_top[j]) * t) for j in range(3))
        img.paste(c + (255,), (0, 0), ImageChops.offset(m, int(k * dx), int(k * dy)))

def skyline(w, h, y_top, y_bot, seed=9):
    """sagoma della citta' di notte con finestre accese e il mare (come Perpetual Craze)"""
    random.seed(seed)
    im = Image.new('RGBA', (w, h), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    x = 0
    while x < w:
        bw = random.randint(18, 46) * S; bh = random.randint(int((y_bot - y_top) * 0.35), y_bot - y_top)
        top = y_bot - bh; c = random.choice([(26, 52, 34), (32, 62, 40), (22, 44, 40), (38, 70, 46)])
        d.rectangle([x, top, x + bw, y_bot], fill=c + (255,))
        for wy in range(top + 4 * S, y_bot - 3 * S, 6 * S):
            for wx in range(x + 3 * S, x + bw - 3 * S, 5 * S):
                if random.random() < 0.33: d.rectangle([wx, wy, wx + 2 * S, wy + 2 * S], fill=random.choice([(255, 220, 90), (255, 240, 170), (200, 255, 120)]) + (255,))
        x += bw + random.randint(0, 6) * S
    sea = grad(w, h - y_bot, [(0, (110, 200, 240)), (1, (20, 70, 140))])
    im.paste(sea, (0, y_bot))
    for _ in range(int(w / (6 * S))):
        sx, sy = random.uniform(0, w), random.uniform(y_bot + 2 * S, h)
        d.line([(sx, sy), (sx + random.uniform(4, 14) * S, sy)], fill=(220, 245, 255, 200), width=S)
    # dissolvenza verso l'alto e ai lati
    a = Image.new('L', (w, h), 0); da = ImageDraw.Draw(a)
    for y in range(h):
        t = 0 if y < y_top - 20 * S else min(1, (y - (y_top - 20 * S)) / (30 * S))
        da.line([(0, y), (w, y)], fill=int(255 * t))
    side = Image.new('L', (w, h), 0); ds = ImageDraw.Draw(side)
    for x in range(w):
        e = min(x, w - 1 - x) / (60 * S); ds.line([(x, 0), (x, h)], fill=int(255 * min(1, e)))
    im.putalpha(ImageChops.multiply(ImageChops.multiply(im.getchannel('A'), a), side))
    return im

def logo(path, W=760, H=230):
    w, h = W * S, H * S
    img = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    img.alpha_composite(skyline(w, h, 95 * S, 196 * S))
    m1 = text_mask("FIGHTIN'", T, 112 * S, w, h, 38 * S, -8 * S, skew=-0.18)
    m2 = text_mask("SPIRIT", T, 126 * S, w, h, 390 * S, 34 * S, skew=-0.10)
    bolt = lightning(w, h, 392 * S, 0, 344 * S, 200 * S, seed=7, width=7 * S)
    img.paste((120, 170, 255, 255), (0, 0), bolt.filter(ImageFilter.GaussianBlur(14 * S)).point(lambda v: v * 0.9))
    img.paste((235, 245, 255, 255), (0, 0), bolt)
    # FIGHTIN': fuoco con estrusione bronzo (le fiamme di CRAZE e il rosso del titolo del gioco)
    ext = Image.new('L', (w, h), 0)
    for k in range(1, 9): ext = ImageChops.lighter(ext, ImageChops.offset(m1, k * S // 2 + k, k * S // 2 + k))
    img.paste(BRONZE + (255,), (0, 0), dilate(ext, 2 * S))
    img.paste((40, 6, 2, 255), (0, 0), dilate(m1, 3 * S))
    img.paste(grad(w, h, FIRE), (0, 0), m1)
    hl = ImageChops.multiply(m1, ImageChops.offset(m1, 0, 3 * S).point(lambda v: 255 - v))
    img.paste((255, 255, 240, 255), (0, 0), hl.point(lambda v: v * 0.6))
    # SPIRIT: pietra crepata con estrusione blu verso il basso (PERPETUAL)
    img.paste((10, 16, 40, 255), (0, 0), dilate(ImageChops.offset(m2, 16 * S, 22 * S), 3 * S))
    extrude_down(img, m2, 22 * S, (90, 160, 255), (20, 50, 150), dx=0.7, dy=1.0)
    img.paste((40, 26, 12, 255), (0, 0), dilate(m2, 2 * S))
    img.paste(stone(w, h, m2), (0, 0), m2)
    sub = text_mask("CD32 REMASTER  -  PERPETUAL CRAZE TRIBUTE", B, 22 * S, w, h, 46 * S, 200 * S)
    img.paste((0, 0, 0, 220), (S * 2, S * 2), sub); img.paste(BRONZE + (255,), (0, 0), sub)
    img = img.resize((W, H), Image.LANCZOS)
    img.save(path)

def icon(path_png, path_ico):
    N = 256 * S; img = Image.new('RGBA', (N, N), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    d.ellipse([4 * S, 4 * S, N - 4 * S, N - 4 * S], fill=BRONZE + (255,))
    d.ellipse([14 * S, 14 * S, N - 14 * S, N - 14 * S], fill=(70, 140, 255, 255))
    inner = Image.new('L', (N, N), 0); ImageDraw.Draw(inner).ellipse([18 * S, 18 * S, N - 18 * S, N - 18 * S], fill=255)
    sky = grad(N, N, [(0, (40, 70, 140)), (0.5, (12, 18, 48)), (1, (6, 8, 22))])
    img.paste(sky, (0, 0), inner)
    city = skyline(N, N, 150 * S, 205 * S, seed=4)
    city.putalpha(ImageChops.multiply(city.getchannel('A'), inner)); img.alpha_composite(city)
    bolt = ImageChops.multiply(lightning(N, N, 160 * S, 20 * S, 120 * S, 236 * S, seed=11, width=8 * S), inner)
    img.paste((120, 170, 255, 255), (0, 0), bolt.filter(ImageFilter.GaussianBlur(10 * S)))
    img.paste((240, 248, 255, 255), (0, 0), bolt)
    mf = text_mask("F", T, 180 * S, N, N, 40 * S, 10 * S, skew=-0.16)
    ms = text_mask("S", T, 180 * S, N, N, 128 * S, 10 * S, skew=-0.10)
    ext = Image.new('L', (N, N), 0)
    for k in range(1, 7): ext = ImageChops.lighter(ext, ImageChops.offset(mf, k * S, k * S))
    img.paste((120, 80, 36, 255), (0, 0), dilate(ext, S))
    img.paste((30, 4, 2, 255), (0, 0), dilate(mf, 4 * S))
    img.paste(grad(N, N, FIRE), (0, 0), mf)
    extrude_down(img, ms, 14 * S, (90, 160, 255), (20, 50, 150), dx=0.6, dy=1.0)
    img.paste((40, 26, 12, 255), (0, 0), dilate(ms, 3 * S))
    img.paste(stone(N, N, ms, seed=2), (0, 0), ms)
    img = img.resize((256, 256), Image.LANCZOS)
    img.save(path_png)
    img.save(path_ico, sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])

logo('art/logo.png'); icon('art/icon.png', 'win/icon.ico')
