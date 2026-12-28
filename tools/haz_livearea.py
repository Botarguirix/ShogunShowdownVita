"""Prepara el icono, la LiveArea y la imagen de carga desde recursos/arte (artes que dio el usuario).
Uso: python tools/haz_livearea.py [--arte <carpeta con imagenes propias> --salida <carpeta>]
Con --arte se usa lo que haya en esa carpeta (icono, portada, fondo, logo, carga .png) y lo demas sale de recursos/arte.
Las propias pueden ser de cualquier tamano: se recortan sin deformar. No toca los archivos del repositorio."""
import os, sys, zlib
from PIL import Image
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
ARG = dict(zip(sys.argv[1::2], sys.argv[2::2]))
ARTE, PROPIO, RAIZ = os.path.join(R, 'recursos', 'arte'), ARG.get('--arte'), ARG.get('--salida', R)
if PROPIO and '--salida' not in ARG: sys.exit('--arte necesita --salida, para no cambiar las imagenes del repositorio')
SAL, LIVE = os.path.join(RAIZ, 'sce_sys'), os.path.join(RAIZ, 'sce_sys', 'livearea', 'contents')
CARGA = os.path.join(RAIZ, 'recursos', 'carga.pal')
for d in (LIVE, os.path.dirname(CARGA)): os.makedirs(d, exist_ok=True)


def propia(n): return bool(PROPIO) and os.path.isfile(os.path.join(PROPIO, n))


def abre(n): return Image.open(os.path.join(PROPIO if propia(n) else ARTE, n)).convert('RGBA')


def paleta(im):  # la consola solo acepta PNG de 8 bits con los 256 colores completos y sin transparencia
    q = im.convert('RGB').quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    p = q.getpalette()[:768]; q.putpalette(p + [0] * (768 - len(p)))
    return q


def guarda(im, ruta, tam):
    assert im.size == tam, (ruta, im.size)
    paleta(im).save(ruta, optimize=True)
    z = Image.open(ruta); assert z.mode == 'P' and len(z.getpalette()) == 768 and 'transparency' not in z.info, ruta
    print(os.path.basename(ruta), z.size, os.path.getsize(ruta))


def recorta(im, tam):  # sin deformar: recorta lo que sobra por igual y ajusta el tamano
    w, h = im.size; k = min(w / tam[0], h / tam[1]); a, b = tam[0] * k, tam[1] * k
    return im.resize(tam, Image.Resampling.LANCZOS, ((w - a) / 2, (h - b) / 2, (w + a) / 2, (h + b) / 2))


# Icono: la consola lo recorta en circulo y escribe el nombre encima de la parte baja (desde y≈85),
# asi que el logo va entre y 38 y 79, con 8 de margen a los lados (icono.png lo traia mas abajo y ancho).
def logo(tam):  # el logo del repositorio trae un adorno a la derecha que se deja fuera; el propio va entero
    l = abre('logo.png'); l = l if propia('logo.png') else l.crop((0, 0, 780, 285))
    k = min(tam[0] / l.width, tam[1] / l.height)
    return l.resize((round(l.width * k), round(l.height * k)), Image.Resampling.LANCZOS)


if propia('icono.png'):
    i = recorta(abre('icono.png'), (128, 128))
else:
    i = recorta(abre('fondo.png'), (960, 544)).crop((208, 0, 752, 544)).resize((128, 128), Image.Resampling.LANCZOS)
    l = logo((112, 41)); i.alpha_composite(l, ((128 - l.width) // 2, 38 + (41 - l.height) // 2))
guarda(i, os.path.join(SAL, 'icon0.png'), (128, 128))
guarda(recorta(abre('portada.png'), (960, 544)), os.path.join(SAL, 'pic0.png'), (960, 544))
f = recorta(abre('fondo.png'), (840, 500)); guarda(f, os.path.join(LIVE, 'bg.png'), (840, 500))
# Boton: el logo arriba, porque la consola tapa la franja de abajo (y 121-153) con «Iniciar».
b = f.crop((280, 139, 560, 297))  # el mismo trozo que tapa, para que no se note el recuadro
l = logo((256, 94)); b.alpha_composite(l, ((280 - l.width) // 2, 14 + (94 - l.height) // 2)); guarda(b, os.path.join(LIVE, 'startup.png'), (280, 158))
# Imagen de carga: paleta y puntos, comprimidos con zlib (la lee src/vita/primera_vez.cpp sin necesitar nada mas).
q = paleta(recorta(abre('carga.png'), (960, 544)))
d = zlib.compress(bytes(q.getpalette()[:768]) + q.tobytes(), 9); open(CARGA, 'wb').write(d); print('carga.pal', len(d))
import shutil
if RAIZ != R: shutil.copy(os.path.join(R, 'sce_sys', 'livearea', 'contents', 'template.xml'), LIVE)
