"""Junta en una sola imagen las fotos de una prueba. Uso: python tools/mosaico.py <nombre> <cuadro,cuadro,...>
Lee work/capturas/<nombre>_<cuadro>.bmp y deja work/capturas/<nombre>.png"""
import os, sys
from PIL import Image
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
b, n, c = sys.argv[1], sys.argv[2].split(','), 3
o = Image.new('RGB', (480 * c, 272 * ((len(n) + c - 1) // c)))
for k, i in enumerate(n): o.paste(Image.open(f'work/capturas/{b}_{i}.bmp').resize((480, 272)), (k % c * 480, k // c * 272))
o.save(f'work/capturas/{b}.png')
