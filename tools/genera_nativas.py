"""Prepara la tabla que une los nombres de las funciones internas (src/rt, n_<Tipo>_<Metodo>) con la maquina de src/vm.

Uso: genera_nativas.py <salida.cpp> [archivos.cpp...]   (sin archivos: todo src/rt y src/mods)
Cada funcion recibe sus datos en casillas de 8 bytes seguidas; aqui se escribe el paso de casillas a parametros de C++.
"""
import glob
import os
import re
import sys


def tipo(p):
    p = re.sub(r'\s*=.*', '', p.strip())
    p = p.replace('*', ' * ')
    t = p.split()
    if '*' in t:
        return t[0] + ' *' if t[0] != 'const' else 'const ' + t[1] + ' *'
    return t[0] if len(t) < 3 else ' '.join(t[:-1])


def main():
    sal, fs = sys.argv[1], sys.argv[2:] or sorted(glob.glob('src/rt/*.cpp') + glob.glob('src/mods/*.cpp'))
    F, vis = [], set()
    for f in fs:
        s = open(f, encoding='utf8').read()
        for a, b in re.findall(r'^using (\w+) = (\w+);', s, re.M):
            s = re.sub(r'\b%s\b' % a, b, s)
        for r, n, ps in re.findall(r'^((?:[\w]+[\s\*]+)+?)(n_\w+)\s*\(([^()]*)\)\s*\{', s, re.M):
            r = tipo(r + ' x') if '*' not in r else tipo(r)
            t = [tipo(p) for p in ps.split(',')] if ps.strip() else []
            if (n, tuple(t)) not in vis:
                vis.add((n, tuple(t)))
                F.append((r, n, t))
    L = ['// Generado por tools/genera_nativas.py', '#include "rt/motor_int.h"', '#include "vm/vm.h"',
         'template <class T> static inline T lee(uint64_t *&p) { T v; if (sizeof(T) < 4) { v = T(); int32_t i; memcpy(&i, p, 4); if constexpr (sizeof(T) < 4 && std::is_integral<T>::value) v = (T)i; else memcpy(&v, p, sizeof v); } else memcpy(&v, p, sizeof v); p += (sizeof(T) + 7) / 8; return v; }',
         'template <class T> static inline void da(uint64_t *p, T v) { if constexpr (std::is_integral<T>::value && sizeof(T) < 4) { int32_t i = v; memcpy(p, &i, 4); } else memcpy(p, &v, sizeof v); }']
    for r, n, t in F:
        L.append('%s %s(%s);' % (r, n, ', '.join(t)))
    T = []
    for i, (r, n, t) in enumerate(F):
        c = '%s(%s)' % (n, ', '.join('a%d' % j for j in range(len(t))))
        L.append('static void w%d(uint64_t *F) { %s%s%s }' % (i, 'uint64_t *p = F; (void)p; ' if t else '(void)F; ', ' '.join('%s a%d = lee<%s>(p);' % (x, j, x) for j, x in enumerate(t)),
                                                         ' %s;' % c if r == 'void' else ' da<%s>(F, %s);' % (r, c)))
        T.append('{"%s", %d, w%d},' % (n, len(t), i))
    L.append('const vm::NatFila vm::nativas[] = {%s {nullptr, 0, nullptr}};' % '\n'.join(T))
    s = '\n'.join(L) + '\n'
    os.makedirs(os.path.dirname(sal) or '.', exist_ok=True)
    if not os.path.isfile(sal) or open(sal, encoding='utf8').read() != s:
        open(sal, 'w', encoding='utf8', newline='\n').write(s)
    print('%d funciones internas' % len(F))


if __name__ == '__main__':
    main()
