"""Cuenta los componentes con script y lista sombreadores, materiales y ajustes de imagen (solo lectura).
Uso: python -I componentes_unity.py <carpeta *_Data>"""
import collections, importlib.util, os, re, struct, sys
aqui = os.path.dirname(os.path.abspath(__file__))
s = importlib.util.spec_from_file_location('m', os.path.join(aqui, 'medir_unity.py')); m = importlib.util.module_from_spec(s); s.loader.exec_module(m)
d = sys.argv[1]
def abrir_ids(ruta):
    b, _, objs = m.abrir(ruta)
    # segunda pasada: la tabla de objetos tiene registros de 24 bytes alineados a 4
    r = m.Lector(b, 48, '<'); r.cz(); r.u('i'); r.u('B')
    for _ in range(r.u('i')):
        c = r.u('i'); r.p += 3 + (16 if c == 114 else 0) + 16
    ids = []
    for _ in range(r.u('i')):
        r.al(); ids.append(r.u('q')); r.p += 16
    return b, [(i,) + o for i, o in zip(ids, objs)]
nombres = {}
b, objs = abrir_ids(os.path.join(d, 'globalgamemanagers.assets'))
for i, k, off, t in objs:
    if k == 115:
        r = m.Lector(b, off); r.cad(off); r.u('i'); r.p += 16
        c = r.cad(off); ns = r.cad(off); a = r.cad(off); nombres[i] = (a, ns, c)
for f in ('level1', 'level2', 'level3', 'level4', 'resources.assets', 'sharedassets2.assets', 'globalgamemanagers.assets'):
    b, objs = abrir_ids(os.path.join(d, f)); c = collections.Counter(); otros = []
    for i, k, off, t in objs:
        if k == 114:
            n = nombres.get(struct.unpack_from('<q', b, off + 20)[0])
            c[n[2] if n and n[0] == 'Assembly-CSharp.dll' else ('*' + n[2] if n else '?')] += 1
        elif k == 21:
            otros.append(m.Lector(b, off).cad(off))
        elif k == 48:
            z = re.search(rb'[A-Za-z][A-Za-z0-9 _.-]*/[A-Za-z0-9 _./()-]{3,60}', b[off:off + t]); otros.append('SH:' + (z.group().decode() if z else '?'))
    print('==', f, sum(c.values())); print('  (* = Unity)', ', '.join('%s=%d' % x for x in c.most_common(45))); print('  materiales/sombreadores:', sorted(set(otros)))
g = open(os.path.join(d, 'globalgamemanagers'), 'rb').read()
print('cadenas de version:', sorted(set(x.decode() for x in re.findall(rb'(?<![\w.])\d{1,2}\.\d{1,2}(?:\.\d{1,3}){0,2}(?![\w.])', g)))[:20])
