"""Que guiones hay en unas escenas y que metodos se llaman desde sus datos (botones, eventos).

Uso como modulo: guiones(datos, ['level0']) y eventos(datos, ['level0']).
"""
import os
import re
import struct


class L:
    def __init__(self, b, p=0):
        self.b, self.p = b, p

    def u(self, f):
        v = struct.unpack_from('<' + f, self.b, self.p)[0]
        self.p += struct.calcsize('<' + f)
        return v

    def al(self):
        self.p = (self.p + 3) & ~3

    def z(self):
        e = self.b.index(0, self.p)
        s = self.b[self.p:e].decode()
        self.p = e + 1
        return s


def abre(ruta):
    """(bytes, {id: (clase, desplazamiento, tam)}, externos)"""
    b = open(ruta, 'rb').read()
    assert struct.unpack_from('>I', b, 8)[0] == 22
    base = struct.unpack_from('>Q', b, 32)[0]
    r = L(b, 48)
    r.z(); r.u('i'); assert not r.u('B')
    ts = []
    for _ in range(r.u('i')):
        c = r.u('i')
        r.p += 3 + (16 if c == 114 else 0) + 16
        ts.append(c)
    o = {}
    for _ in range(r.u('i')):
        r.al()
        i, d, t, k = r.u('q'), r.u('q'), r.u('I'), r.u('i')
        o[i] = (ts[k], base + d, t)
    for _ in range(r.u('i')):
        r.u('i'); r.al(); r.u('q')
    ex = []
    for _ in range(r.u('i')):
        r.z(); r.p += 20
        ex.append(r.z())
    return b, o, ex


def cadena(b, base, p):
    n = struct.unpack_from('<i', b, p)[0]
    s = b[p + 4:p + 4 + n].decode('utf8')
    p += 4 + n
    return s, p + (-(p - base) & 3)


def guiones(datos, escenas):
    r = {}
    arch = {}
    for e in escenas:
        b, o, ex = abre(os.path.join(datos, e))
        for i, (c, d, t) in o.items():
            if c != 114:
                continue
            f, q = struct.unpack_from('<iq', b, d + 16)
            n = os.path.basename(ex[f - 1]) if f else e
            if n not in arch:
                arch[n] = abre(os.path.join(datos, n))
            sb, so, _ = arch[n]
            if q not in so:
                continue
            p = so[q][1]
            _, x = cadena(sb, p, p)
            cl, x = cadena(sb, p, x + 20)
            ns, x = cadena(sb, p, x)
            asm, x = cadena(sb, p, x)
            k = ((ns + '.' if ns else '') + cl, asm[:-4] if asm.endswith('.dll') else asm)
            r[k] = r.get(k, 0) + 1
    return r


def eventos(datos, escenas):
    """Llamadas guardadas en UnityEvent: {(tipo, ensamblado, metodo)}"""
    r = set()
    for e in escenas:
        b = open(os.path.join(datos, e), 'rb').read()
        for m in re.finditer(rb'([A-Za-z_][\w.+]*), ([A-Z][\w.\-]+)', b):
            n = struct.unpack_from('<i', b, m.start() - 4)[0] if m.start() > 4 else 0
            if n < m.end() - m.start() or n > 300:
                continue
            p = m.start() + n
            p += -p & 3
            k = struct.unpack_from('<i', b, p)[0]
            s = b[p + 4:p + 4 + k] if 0 < k < 100 else b''
            if re.fullmatch(rb'[A-Za-z_]\w*', s):
                r.add((m.group(1).decode().replace('+', '/'), m.group(2).decode(), s.decode()))
        for m in re.finditer(rb'\0\0\0\0([\x03-\x40])\0\0\0(?=([A-Z]\w+))', b):   # llamadas guardadas sin el nombre del tipo
            s = m.group(2)[:m.group(1)[0]]
            if len(s) == m.group(1)[0] and s.startswith(b'On'):
                r.add(('', '', s.decode()))
    return r


if __name__ == '__main__':
    import sys
    for k, v in sorted(guiones(sys.argv[1], sys.argv[2:]).items()):
        print(v, *k)
    for x in sorted(eventos(sys.argv[1], sys.argv[2:])):
        print('evento', *x)
