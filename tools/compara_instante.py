"""Busca que cuadro de la version de PC coincide con una captura de Vita3K y dice cuanto difieren."""
import os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, ImageChops
datos, cap, a, b = sys.argv[1], Image.open(sys.argv[2]).convert('RGB'), int(sys.argv[3]), int(sys.argv[4])
tmp = tempfile.mkdtemp()
def uno(n):
    f = os.path.join(tmp, '%d.bmp' % n)
    subprocess.run([os.path.abspath('build/pc/shogun_pc.exe'), datos, 'level1', f, str(n)], stdout=subprocess.DEVNULL, check=True)
    d = ImageChops.difference(Image.open(f).convert('RGB'), cap)
    os.remove(f)
    r, g, b_ = d.split()
    h = ImageChops.lighter(ImageChops.lighter(r, g), b_).histogram()
    return sum(h[3:]), max(i for i in range(256) if h[i]), n
with ThreadPoolExecutor(10) as e:
    r = sorted(e.map(uno, range(a, b)))
for x in r[:3]: print('cuadro %d (t=%.2f s): %d pixeles distintos de %d, diferencia maxima %d' % (x[2], x[2] / 60, x[0], cap.width * cap.height, x[1]))
