"""Prepara el icono, la LiveArea y la imagen de carga desde recursos/arte (artes que dio el usuario).
Uso: python tools/haz_livearea.py"""
import os, zlib
from PIL import Image
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
ARTE, SAL, LIVE = os.path.join(R, 'recursos', 'arte'), os.path.join(R, 'sce_sys'), os.path.join(R, 'sce_sys', 'livearea', 'contents')


def abre(n): return Image.open(os.path.join(ARTE, n)).convert('RGBA')


def paleta(im):  # la consola solo acepta PNG de 8 bits con los 256 colores completos y sin transparencia
    q = im.convert('RGB').quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    p = q.getpalette()[:768]; q.putpalette(p + [0] * (768 - len(p)))
    return q


def guarda(im, ruta, tam):
    assert im.size == tam, (ruta, im.size)
    paleta(im).save(ruta, optimize=True)
    z = Image.open(ruta); assert z.mode == 'P' and len(z.getpalette()) == 768 and 'transparency' not in z.info, ruta
    print(os.path.relpath(ruta, R), z.size, os.path.getsize(ruta))


def recorta(im, tam):  # sin deformar: recorta lo que sobra por igual y ajusta el tamano
    w, h = im.size; k = min(w / tam[0], h / tam[1]); a, b = tam[0] * k, tam[1] * k
    return im.resize(tam, Image.Resampling.LANCZOS, ((w - a) / 2, (h - b) / 2, (w + a) / 2, (h + b) / 2))


# Icono: la consola lo recorta en circulo y escribe el nombre encima de la parte baja (desde y≈85),
# asi que el logo va entre y 38 y 79, con 8 de margen a los lados (icono.png lo traia mas abajo y ancho).
i = abre('fondo.png').crop((208, 0, 752, 544)).resize((128, 128), Image.Resampling.LANCZOS)
i.alpha_composite(abre('logo.png').crop((0, 0, 780, 285)).resize((112, 41), Image.Resampling.LANCZOS), (8, 38))
guarda(i, os.path.join(SAL, 'icon0.png'), (128, 128))
guarda(abre('portada.png'), os.path.join(SAL, 'pic0.png'), (960, 544))
f = recorta(abre('fondo.png'), (840, 500)); guarda(f, os.path.join(LIVE, 'bg.png'), (840, 500))
# Boton: el logo arriba, porque la consola tapa la franja de abajo (y 121-153) con «Iniciar».
b = f.crop((280, 139, 560, 297))  # el mismo trozo que tapa, para que no se note el recuadro
l = abre('logo.png').crop((0, 0, 780, 285)); l = l.resize((256, round(285 * 256 / 780)), Image.Resampling.LANCZOS)
b.alpha_composite(l, (12, 14)); guarda(b, os.path.join(LIVE, 'startup.png'), (280, 158))
# Imagen de carga: paleta y puntos, comprimidos con zlib (la lee src/vita/primera_vez.cpp sin necesitar nada mas).
q = paleta(abre('carga.png')); assert q.size == (960, 544)
d = zlib.compress(bytes(q.getpalette()[:768]) + q.tobytes(), 9); open(os.path.join(R, 'recursos', 'carga.pal'), 'wb').write(d); print('recursos/carga.pal', len(d))
