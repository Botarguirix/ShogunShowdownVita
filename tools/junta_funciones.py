"""Junta las listas que deja APRENDE= en recursos/funciones.txt: que funciones conviene preparar por adelantado, por orden de uso.
Solo lleva numeros de fila de las librerias. Uso: python tools/junta_funciones.py <salida> <lista>..."""
import re, sys
libs, orden = {}, {}
for ruta in sys.argv[2:]:
    ids, k = [], 0
    for l in open(ruta, encoding='utf8'):
        l = l.rstrip('\n')
        if l == 'N': ids = []
        elif l.startswith('A '):
            n, h = l[2:].split(); ids.append(n)
            if libs.setdefault(n, h) != h: sys.exit('%s: la libreria %s no es la misma en todas las listas' % (ruta, n))
        elif l.startswith('F'):
            c = re.sub(r'(c| )(\d+)\.', lambda m: '%s{%s}.' % (m[1], ids[int(m[2])]), l)
            orden[c] = min(orden.get(c, 1 << 30), k); k += 1
nombres = sorted(libs); pos = {n: str(i) for i, n in enumerate(nombres)}
with open(sys.argv[1], 'w', encoding='utf8', newline='\n') as f:
    f.write('N\n' + ''.join('A %s %s\n' % (n, libs[n]) for n in nombres))
    for c in sorted(orden, key=lambda x: (orden[x], x)): f.write(re.sub(r'\{([^}]*)\}', lambda m: pos[m[1]], c) + '\n')
print(len(orden), 'funciones de', len(nombres), 'librerias')
