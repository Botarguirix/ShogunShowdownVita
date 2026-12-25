"""Compara dos juegos de partidas de tools/juega_partidas.sh: fotos punto a punto y sonido.
Uso: python tools/compara_partidas.py <nombre1> <nombre2>   (acaba con error si falta algo o si una foto difiere en mas de 8 de 255)"""
import filecmp, glob, os, sys
import numpy as np
from PIL import Image
a, b = (os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'work', 'partidas', x) for x in sys.argv[1:3])
fotos = sorted(glob.glob(a + '/*.bmp')); distintas = peor = mal = 0
if not fotos: sys.exit('no hay fotos en ' + a)
for f in fotos:
    g = os.path.join(b, os.path.basename(f))
    if not os.path.exists(g): mal += 1; print('falta', g); continue
    if filecmp.cmp(f, g, False): continue
    d = np.abs(np.asarray(Image.open(f)).astype(int) - np.asarray(Image.open(g)).astype(int))
    distintas += 1; peor = max(peor, d.max()); print(os.path.basename(f), 'max', d.max(), 'puntos distintos', int((d.max(2) > 0).sum()), 'de mas de 8:', int((d.max(2) > 8).sum()))
print(len(fotos), 'fotos,', distintas, 'distintas, peor diferencia', peor, 'de 255')
for f in sorted(glob.glob(a + '/*.wav')):
    x, y = (np.frombuffer(open(p, 'rb').read()[44:], np.int16).astype(int) for p in (f, os.path.join(b, os.path.basename(f)))); n = min(len(x), len(y))
    print(os.path.basename(f), 'mismo largo' if len(x) == len(y) else 'DISTINTO LARGO', 'diferencia maxima', np.abs(x[:n] - y[:n]).max(), 'de 32767')
sys.exit(1 if mal or peor > 8 else 0)
