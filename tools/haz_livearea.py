"""Dibuja el icono y la LiveArea del port. Arte propio: no usa nada del juego. Uso: python tools/haz_livearea.py"""
import os
from PIL import Image, ImageDraw, ImageFont

SAL = os.path.join(os.path.dirname(__file__), '..', 'sce_sys')
FONDO, SOL, NOCHE, HUESO = (92, 22, 34), (214, 60, 48), (18, 12, 20), (238, 226, 204)


def tejado(d, cx, y, w, e):
    """Tejado curvo de tres pisos en silueta."""
    for i in range(3):
        a, h, yy = w * (0.55 + 0.225 * i), 16 * e, y + 34 * e * i
        d.polygon([(cx - a / 2 - 8 * e, yy + h - 7 * e), (cx - a / 2 + 10 * e, yy + h - 4 * e), (cx - a / 4, yy), (cx + a / 4, yy),
                   (cx + a / 2 - 10 * e, yy + h - 4 * e), (cx + a / 2 + 8 * e, yy + h - 7 * e), (cx + a / 2 - 6 * e, yy + h), (cx - a / 2 + 6 * e, yy + h)], fill=NOCHE)
        d.rectangle([cx - a / 3, yy + h, cx + a / 3, yy + 34 * e], fill=NOCHE)


def espada(d, x0, y0, x1, y1, e):
    dx, dy = x1 - x0, y1 - y0
    n = (dx * dx + dy * dy) ** .5
    px, py = -dy / n, dx / n
    d.line([x0, y0, x1, y1], fill=HUESO, width=max(2, int(4 * e)))
    gx, gy = x0 + dx * .24, y0 + dy * .24
    d.line([x0, y0, gx, gy], fill=(40, 26, 40), width=max(3, int(7 * e)))
    d.line([gx - px * 9 * e, gy - py * 9 * e, gx + px * 9 * e, gy + py * 9 * e], fill=(216, 160, 60), width=max(2, int(5 * e)))


def escena(w, h, cx, cy, r, e, espadas=True):
    im = Image.new('RGB', (w * 2, h * 2), FONDO); d = ImageDraw.Draw(im)
    cx, cy, r, e = cx * 2, cy * 2, r * 2, e * 2
    for y in range(h * 2):
        t = y / (h * 2)
        d.line([0, y, w * 2, y], fill=tuple(int(a * (1 - t) + b * t) for a, b in zip((52, 14, 32), (140, 36, 40))))
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=SOL)
    tejado(d, cx, cy + r * .02, r * 1.5, e)
    base = int(cy + r * .02 + 102 * e)
    d.rectangle([0, base, w * 2, h * 2], fill=NOCHE)
    if espadas:
        espada(d, cx - r * .95, cy + r * .75, cx + r * .75, cy - r * .85, e * 1.3)
        espada(d, cx + r * .95, cy + r * .75, cx - r * .75, cy - r * .85, e * 1.3)
    return im.resize((w, h), Image.LANCZOS)


def texto(im, x, y, t, n, color=HUESO):
    d = ImageDraw.Draw(im)
    d.text((x, y), t, font=ImageFont.truetype('impact.ttf', n), fill=color, anchor='mm', stroke_width=max(1, n // 18), stroke_fill=NOCHE)


def guarda(im, nombre):
    q = im.convert('RGB').quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
    p = q.getpalette()[:768]; q.putpalette(p + [0] * (768 - len(p)))
    f = os.path.join(SAL, nombre); os.makedirs(os.path.dirname(f), exist_ok=True); q.save(f, optimize=True)
    c = Image.open(f); assert c.mode == 'P' and len(c.getpalette()) == 768 and 'transparency' not in c.info, nombre


guarda(escena(128, 128, 64, 58, 48, .5), 'icon0.png')
i = escena(960, 544, 480, 210, 170, 1.7); texto(i, 480, 462, 'SHOGUN SHOWDOWN', 64); texto(i, 480, 514, 'port no oficial para PS Vita', 22); guarda(i, 'pic0.png')
i = escena(840, 500, 420, 200, 190, 1.5, False); texto(i, 420, 52, 'SHOGUN SHOWDOWN', 60); guarda(i, 'livearea/contents/bg.png')
i = escena(280, 158, 140, 66, 56, .55); texto(i, 140, 138, 'JUGAR', 26); guarda(i, 'livearea/contents/startup.png')
with open(os.path.join(SAL, 'livearea/contents/template.xml'), 'w', encoding='utf8', newline='\n') as f:
    f.write('<?xml version="1.0" encoding="utf-8"?>\n<livearea style="a1" format-ver="01.00" content-rev="1">\n  <livearea-background>\n    <image>bg.png</image>\n  </livearea-background>\n  <gate>\n    <startup-image>startup.png</startup-image>\n  </gate>\n</livearea>\n')
