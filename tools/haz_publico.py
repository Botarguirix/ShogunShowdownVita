"""Junta en build/publico lo que se puede compartir: motor, traductor, convertidor y arte propio. Nada del juego.
Uso: python tools/haz_publico.py"""
import os, re, sys, zipfile
R = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
LLEVA = ('src', 'tools', 'sce_sys', 'recursos'); SUELTOS = ('CONVERTIR.bat', 'CMakeLists.txt', 'README.md', '.gitignore', 'docs/HERRAMIENTAS.md', 'docs/ROADMAP.md', 'docs/VIABILIDAD.md')
TIPOS = {'.cpp', '.h', '.c', '.cs', '.py', '.sh', '.ps1', '.bat', '.png', '.xml', '.txt', '.md', '.ttf', '.pal', ''}
PRIVADO = re.compile(rb'Users[\\/]+(?!<)[A-Za-z]|/home/[a-z]|192\.168\.|[\w.]+@(?!users\.noreply)[\w]+\.(com|es|net)')
l = [f for f in SUELTOS]
for c in LLEVA:
    for d, s, fs in os.walk(os.path.join(R, c)):
        s[:] = [x for x in s if x != '__pycache__']
        l += [os.path.relpath(os.path.join(d, f), R) for f in fs]
mal = []
for f in l:
    b = open(os.path.join(R, f), 'rb').read()
    if os.path.splitext(f)[1] not in TIPOS or (len(b) > 450000): mal.append(f + ': tipo o tamano raro')
    # Los avisos de las fuentes llevan el correo publico de sus autores.
    m = None if f.endswith(('.png', '.ttf', '.pal')) or 'licencias' in f else PRIVADO.search(b)
    if m: mal.append('%s: dato privado cerca de %r' % (f, m.group()))
if mal: sys.exit('NO se crea:\n' + '\n'.join(mal))
v = re.search(r'VITA_VERSION "([\d.]+)"', open(os.path.join(R, 'CMakeLists.txt'), encoding='utf8').read()).group(1)
os.makedirs(os.path.join(R, 'build', 'publico'), exist_ok=True)
z = os.path.join(R, 'build', 'publico', 'ShogunShowdownVita-%s-convertidor.zip' % v)
with zipfile.ZipFile(z, 'w', zipfile.ZIP_DEFLATED) as o:
    for f in sorted(l): o.write(os.path.join(R, f), 'ShogunShowdownVita/' + f.replace('\\', '/'))
print(z, len(l), 'archivos', os.path.getsize(z), 'bytes')
