"""Prepara, desde la copia legal del usuario, dos archivos: cabeceras.bin (cabeceras de sonido que lleva UnityPlayer.dll)
y texturas.bin (las imagenes con paleta, ver texturas.py).
Uso: python prepara_datos.py <carpeta del juego en Steam> <carpeta _Data de destino>"""
import os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import texturas


def cabeceras(dll):
    d = open(dll, 'rb').read()
    pe = struct.unpack_from('<I', d, 60)[0]
    ns, = struct.unpack_from('<H', d, pe + 6); op, = struct.unpack_from('<H', d, pe + 20); base, = struct.unpack_from('<Q', d, pe + 48)
    sec = [struct.unpack_from('<8sIIII', d, pe + 24 + op + 40 * i) for i in range(ns)]

    def pos(v):
        for _, _, va, n, o in sec:
            if va <= v - base < va + n:
                return v - base - va + o

    r = {}
    for _, _, va, n, o in sec:
        for p in range(o & ~7, min(o + n, len(d)) - 32, 4):   # {direccion, largo, crc, comun, corte, trozo}
            v, largo, crc = struct.unpack_from('<QII', d, p)
            if not 1000 < largo < 9000 or not crc:
                continue
            q = pos(v)
            w, corte, medio = struct.unpack_from('<QII', d, p + 16)
            if q and w and 0 < medio < 256 and corte < largo:   # cabecera repartida: comun + trozo propio + comun
                c = pos(w)
                for h in (d[c:c + corte] + d[q:q + medio] + d[c + corte:c + largo - medio],
                          d[c:c + corte] + d[q:q + medio] + d[c + corte + medio:c + largo]) if c else ():
                    if zlib.crc32(h) == crc:
                        r[crc] = h
            if q and d[q:q + 7] == b'\x05vorbis' and zlib.crc32(d[q:q + largo]) == crc:
                r[crc] = d[q:q + largo]
    return r


if __name__ == '__main__':
    c = cabeceras(os.path.join(sys.argv[1], 'UnityPlayer.dll'))
    with open(os.path.join(sys.argv[2], 'cabeceras.bin'), 'wb') as f:
        for k, v in sorted(c.items()):
            f.write(struct.pack('<II', k, len(v)) + v)
    print(len(c), 'cabeceras de sonido')
    texturas.escribe(os.path.join(sys.argv[1], 'ShogunShowdown_Data'), os.path.join(sys.argv[2], 'texturas.bin'))
