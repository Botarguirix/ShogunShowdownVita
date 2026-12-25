"""Mide (solo lectura) los archivos de datos de un juego Unity 2021.3: objetos, texturas y audio.

Uso: python -I medir_unity.py <carpeta *_Data>
No extrae ni guarda contenido del juego: solo imprime cifras.
"""
import collections
import os
import struct
import sys

CLASES = {1: 'GameObject', 4: 'Transform', 20: 'Camera', 21: 'Material', 28: 'Texture2D', 43: 'Mesh', 48: 'Shader',
          49: 'TextAsset', 74: 'AnimationClip', 82: 'AudioSource', 83: 'AudioClip', 89: 'Cubemap', 91: 'AnimatorController',
          95: 'Animator', 114: 'MonoBehaviour', 115: 'MonoScript', 128: 'Font', 198: 'ParticleSystem',
          199: 'ParticleSystemRenderer', 212: 'SpriteRenderer', 213: 'Sprite', 221: 'AnimatorOverrideController',
          222: 'CanvasRenderer', 223: 'Canvas', 224: 'RectTransform', 331: 'SpriteMask', 687078895: 'SpriteAtlas',
          50: 'Rigidbody2D', 61: 'BoxCollider2D', 84: 'RenderTexture', 241: 'AudioMixerController', 104: 'RenderSettings'}
FORMATOS = {1: 'Alpha8', 3: 'RGB24', 4: 'RGBA32', 5: 'ARGB32', 10: 'DXT1', 12: 'DXT5', 24: 'BC6H', 25: 'BC7', 26: 'BC4',
            27: 'BC5', 63: 'R8', 17: 'RGBAHalf', 28: 'DXT1Crunched', 29: 'DXT5Crunched'}


class Lector:
    def __init__(self, b, p=0, fin='<'):
        self.b, self.p, self.e = b, p, fin

    def u(self, f):
        v = struct.unpack_from(self.e + f, self.b, self.p)[0]
        self.p += struct.calcsize(self.e + f)
        return v

    def al(self, base=0):
        self.p = base + ((self.p - base + 3) & ~3)

    def cz(self):
        q = self.b.index(b'\0', self.p)
        s = self.b[self.p:q].decode('utf8', 'replace')
        self.p = q + 1
        return s

    def cad(self, base):
        n = self.u('i')
        if not 0 <= n < 4096:
            raise ValueError('cadena')
        s = self.b[self.p:self.p + n].decode('utf8', 'replace')
        self.p += n
        self.al(base)
        return s


def abrir(ruta):
    b = open(ruta, 'rb').read()
    r = Lector(b, 0, '>')
    r.p = 8
    ver = r.u('I')
    if ver < 22:
        raise ValueError('version %d' % ver)
    r.p = 16
    fin = '>' if b[r.p] else '<'
    r.p = 20
    r.u('I'); r.u('q')
    datos = r.u('q')
    r.u('q')
    r.e = fin
    unity = r.cz()
    r.u('i')
    arbol = r.u('B')
    tipos = []
    for _ in range(r.u('i')):
        c = r.u('i'); r.u('B'); r.u('h')
        if c == 114:
            r.p += 16
        r.p += 16
        if arbol:
            raise ValueError('con typetree')
        tipos.append(c)
    objs = []
    for _ in range(r.u('i')):
        r.al()
        r.u('q')
        off = r.u('q'); tam = r.u('I'); t = r.u('i')
        objs.append((tipos[t], datos + off, tam))
    return b, unity, objs


def main(carpeta):
    total = collections.Counter(); bytes_c = collections.Counter()
    tex = []; aud = []; fallos = collections.Counter()
    for n in sorted(os.listdir(carpeta)):
        if n.endswith(('.resS', '.resource', '.json', '.config', '.info')) or not os.path.isfile(os.path.join(carpeta, n)):
            continue
        try:
            b, unity, objs = abrir(os.path.join(carpeta, n))
        except Exception as e:
            print('  (omitido %s: %s)' % (n, e))
            continue
        c = collections.Counter(o[0] for o in objs)
        print('%-26s %s %6d objetos  %s' % (n, unity, len(objs), ', '.join('%s=%d' % (CLASES.get(k, k), v) for k, v in c.most_common(9))))
        for k, off, tam in objs:
            total[k] += 1; bytes_c[k] += tam
            try:
                r = Lector(b, off)
                if k == 28:
                    nom = r.cad(off); r.u('i'); r.u('B'); r.u('B'); r.al(off)
                    w, h, tb, _, f, mips = (r.u('i') for _ in range(6))
                    if not (0 < w <= 16384 and 0 < h <= 16384):
                        raise ValueError
                    tex.append((n, nom, w, h, f, mips, tb))
                elif k == 83:
                    nom = r.cad(off); carga = r.u('i'); ch = r.u('i'); hz = r.u('i'); r.u('i'); dur = r.u('f')
                    if not (1 <= ch <= 8 and 4000 <= hz <= 192000):
                        raise ValueError
                    r.u('B'); r.al(off); r.u('i'); r.u('B'); r.u('B'); r.u('B'); r.al(off)
                    r.cad(off); r.u('q'); tb = r.u('q'); cod = r.u('i')
                    aud.append((n, nom, carga, ch, hz, dur, tb, cod))
            except Exception:
                fallos[CLASES.get(k, k)] += 1
    print('\nTOTAL objetos', sum(total.values()))
    for k, v in total.most_common(40):
        print('  %-24s %6d  %10d bytes' % (CLASES.get(k, k), v, bytes_c[k]))
    if fallos:
        print('NO LEIDOS:', dict(fallos))
    print('\nTEXTURAS', len(tex))
    g = collections.defaultdict(lambda: [0, 0, 0])
    for n, nom, w, h, f, m, tb in tex:
        x = g[(n, FORMATOS.get(f, f))]; x[0] += 1; x[1] += tb; x[2] += w * h
    for k, x in sorted(g.items(), key=lambda i: -i[1][1]):
        print('  %-26s %-12s n=%5d  original %7.1f MiB | RGBA %7.1f | DXT5/8bit %6.1f MiB' % (k[0], k[1], x[0], x[1] / 2**20, x[2] * 4 / 2**20, x[2] / 2**20))
    s = sum(w * h for _, _, w, h, *_ in tex)
    print('  TOTAL RGBA %.1f MiB, a 8 bits/pixel %.1f MiB' % (s * 4 / 2**20, s / 2**20))
    print('  Mayores:')
    for t in sorted(tex, key=lambda t: -t[2] * t[3])[:30]:
        print('   ', t[0], repr(t[1]), '%dx%d' % t[2:4], FORMATOS.get(t[4], t[4]), 'mips', t[5])
    print('\nAUDIO', len(aud), 'clips; %.1f min; %.1f MiB' % (sum(a[5] for a in aud) / 60, sum(a[6] for a in aud) / 2**20))
    print('  carga(0=descomprimido,1=en memoria,2=streaming)/canales/Hz/codec(0=PCM,1=Vorbis,2=ADPCM,3=MP3):')
    ga = collections.defaultdict(lambda: [0, 0.0, 0])
    for a in aud:
        x = ga[(a[2], a[3], a[4], a[7])]; x[0] += 1; x[1] += a[5]; x[2] += a[6]
    for k, x in sorted(ga.items(), key=lambda i: -i[1][1]):
        print('   ', k, 'n=%d  %.1f min  %.1f MiB' % (x[0], x[1] / 60, x[2] / 2**20))
    print('  PCM si se descomprimiera todo: %.1f MiB' % (sum(a[5] * a[3] * a[4] * 2 for a in aud) / 2**20))


if __name__ == '__main__':
    main(sys.argv[1])
