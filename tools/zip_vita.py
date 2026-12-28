"""Zip PERSONAL con todo para jugar en otra Vita: el VPK de jugar, los datos ya preparados y las instrucciones. No se publica.
Uso: python tools/zip_vita.py <shogun.vpk> <carpeta ShogunShowdown_Data preparada>"""
import hashlib, os, re, subprocess, sys, zipfile
R = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
vpk, datos = sys.argv[1], sys.argv[2]
v = re.search(r'VITA_VERSION "([\d.]+)"', open(os.path.join(R, 'CMakeLists.txt'), encoding='utf8').read()).group(1)
libs = re.findall(r'\{"([\w.\-]+)", \d+\}', re.search(r'std::string revisaLogica.*?\n    for', open(os.path.join(R, 'src/prepara/prepara.cpp'), encoding='utf8').read(), re.S).group(0))
l = []
for d, _, fs in os.walk(datos):
    for f in fs:
        p = os.path.join(d, f); r = os.path.relpath(p, datos).replace('\\', '/')
        if r.endswith('.assets.resS') or r.startswith('Managed/') and r[8:-4] not in libs: continue  # ya preparado o no se usa
        l.append((p, 'ux0/data/shogunshowdown/ShogunShowdown_Data/' + r))
tiene = {n.split('ShogunShowdown_Data/')[1] for _, n in l}
falta = [n for n in ['cabeceras.bin', 'texturas.bin', 'level0', 'level5', 'resources.assets', 'sharedassets0.resource', 'globalgamemanagers'] + ['Managed/%s.dll' % x for x in libs] if n not in tiene]
if falta or 'pruebas' in vpk: sys.exit('NO se crea. Falta: %s' % (falta or 'usar el VPK de jugar'))
h = hashlib.sha256(open(vpk, 'rb').read()).hexdigest()
leeme = f'''Shogun Showdown para PS Vita, port {v} - USO PERSONAL: lleva datos del juego, no lo compartas.

Hace falta: HENkaku/Enso, VitaShell, libshacccg.suprx en ur0:data/ y unos 130 MB libres.
1. Instala shogun.vpk con VitaShell.
2. Copia la carpeta ux0/data/shogunshowdown a ux0:data/shogunshowdown.
3. Abre el juego. La primera vez tarda mas: prepara los graficos.

Mapa: SELECT. Menu MODS: SELECT + START. Informacion: tocar la pantalla.
SHA-256 de shogun.vpk: {h}
'''
sal = os.path.join(R, 'build', 'zip_vita', f'ShogunShowdownVita-{v}-otra-vita.zip'); os.makedirs(os.path.dirname(sal), exist_ok=True)
if subprocess.run(['git', 'check-ignore', '-q', sal], cwd=R).returncode: sys.exit('NO se crea: git no ignora esa carpeta')
with zipfile.ZipFile(sal, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    z.write(vpk, 'shogun.vpk'); z.writestr('LEEME.txt', leeme)
    for p, n in sorted(l): z.write(p, n)
with zipfile.ZipFile(sal) as z:  # se relee entero contra los originales
    assert all(z.read(n) == open(p, 'rb').read() for p, n in l) and z.read('shogun.vpk') == open(vpk, 'rb').read()
print(sal, len(l) + 2, 'archivos,', os.path.getsize(sal) >> 20, 'MiB, comprobado; VPK', h)
