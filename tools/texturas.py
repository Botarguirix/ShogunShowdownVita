"""Guarda las imagenes del juego con paleta (16 o 256 colores), sin perder nada: ocupan de 4 a 8 veces menos en la Vita.
Las que tienen mas colores van enteras (32 bits). Lo usa prepara_datos.py. Uso suelto: python texturas.py <carpeta _Data> <texturas.bin>
Formato: 'SHTX', numero; por imagen: crc del nombre del archivo, lugar (8), ancho, alto, bits (4, 8 o 32), donde empieza, largo comprimido.
Cada trozo (zlib): paleta RGBA de 16 o 256 colores y los indices por filas; con 32 bits, los pixeles."""
import importlib.util, os, struct, sys, zlib
aqui = os.path.dirname(os.path.abspath(__file__))


def objetos(ruta):
    """(clase, inicio) de los objetos de un archivo de datos de Unity, version 22."""
    b = open(ruta, 'rb').read()
    if len(b) < 48 or struct.unpack_from('>I', b, 8)[0] != 22: return b, []
    base, = struct.unpack_from('>Q', b, 32); p = b.index(b'\0', 48) + 1 + 4 + 1
    n, = struct.unpack_from('<i', b, p); p += 4; tipos = []
    for _ in range(n):
        c, = struct.unpack_from('<i', b, p); tipos.append(c); p += 4 + 3 + (16 if c == 114 else 0) + 16
    n, = struct.unpack_from('<i', b, p); p += 4; r = []
    for _ in range(n):
        p = (p + 3) & ~3; _, ini, _, t = struct.unpack_from('<qqIi', b, p); p += 24; r.append((tipos[t], base + ini))
    return b, r


def imagenes(ruta):
    """(nombre, ancho, alto, formato, archivo, lugar, bytes) de cada Texture2D con los pixeles en otro archivo."""
    b, l = objetos(ruta)
    for c, p in l:
        if c != 28: continue
        n, = struct.unpack_from('<i', b, p); nom = b[p + 4:p + 4 + n].decode('utf8', 'replace'); q = p + ((4 + n + 3) & ~3)
        q += 4 + 2; q += -(q - p) % 4
        an, al, _, _, f, _ = struct.unpack_from('<6i', b, q); q += 24 + 4 + 12 + 24 + 8
        n, = struct.unpack_from('<i', b, q); q += 4 + n; q += -(q - p) % 4
        n, = struct.unpack_from('<i', b, q); q += 4
        if n: continue
        d, t, k = struct.unpack_from('<qIi', b, q); yield nom, an, al, f, b[q + 16:q + 16 + k].decode(), d, t


def rgba(b, f):
    if f == 4: return b
    if f == 5: o = bytearray(len(b)); o[0::4], o[1::4], o[2::4], o[3::4] = b[1::4], b[2::4], b[3::4], b[0::4]; return bytes(o)
    if f == 1: o = bytearray(b'\xff' * (len(b) * 4)); o[3::4] = b; return bytes(o)   # letras: solo transparencia
    n = len(b) // 3; o = bytearray(b'\xff' * (n * 4)); o[0::4], o[1::4], o[2::4] = b[0::3], b[1::3], b[2::3]; return bytes(o)


def escribe(datos, sal, cuenta=None):
    tabla, trozos, vistos, res = [], [], set(), [0, 0, 0, 0, 0]
    for a in sorted(os.listdir(datos)):
        r = os.path.join(datos, a)
        if not os.path.isfile(r) or '.' in a and not a.endswith('.assets') or not (a.startswith(('level', 'globalgamemanagers')) or a.endswith('.assets')): continue
        for nom, an, al, f, arch, d, t in imagenes(r):
            bpp = {1: 1, 3: 3, 4: 4, 5: 4}.get(f)
            if not bpp or t < an * al * bpp or not arch or (arch, d) in vistos: continue
            vistos.add((arch, d))
            with open(os.path.join(datos, arch), 'rb') as g: g.seek(d); px = memoryview(rgba(g.read(an * al * bpp), f)).cast('I')
            col = sorted(set(px)); res[0] += 1; res[1] += an * al * 4
            if cuenta is not None and len(col) > 256: cuenta.append((an * al * 4, nom, an, al, len(col)))
            if len(col) > 256 or nom == 'GamepadGlyphs':
                z = zlib.compress(px, 9); tabla.append((zlib.crc32(arch.encode()), d, an, al, 32, len(z))); trozos.append(z); res[2] += an * al * 4; res[4] += len(z); continue
            bits = 4 if len(col) <= 16 and an % 2 == 0 else 8; k = {v: i for i, v in enumerate(col)}
            i = bytes(map(k.__getitem__, px))
            if bits == 4: i = bytes(a | b << 4 for a, b in zip(i[0::2], i[1::2]))
            z = zlib.compress(struct.pack('<%dI' % (1 << bits), *(col + [0] * ((1 << bits) - len(col)))) + i, 9)
            tabla.append((zlib.crc32(arch.encode()), d, an, al, bits, len(z))); trozos.append(z); res[3] += len(i) + (4 << bits); res[4] += len(z)
    p = 8 + 32 * len(tabla)
    with open(sal, 'wb') as g:
        g.write(b'SHTX' + struct.pack('<I', len(tabla)))
        for c, d, an, al, bits, n in tabla: g.write(struct.pack('<IIqiiiI', c, p, d, an, al, bits, n)); p += n
        for z in trozos: g.write(z)
    return res


if __name__ == '__main__':
    c = []; r = escribe(sys.argv[1], sys.argv[2], c)
    print('%d imagenes, %.1f MiB; con paleta %.1f MiB (en archivo %.1f); se quedan como estaban %.1f MiB' % (r[0], r[1] / 2**20, r[3] / 2**20, r[4] / 2**20, r[2] / 2**20))
    for x in sorted(c, reverse=True)[:25]: print(x)
