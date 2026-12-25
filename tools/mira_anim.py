"""Lee animaciones y maquinas de estados de Unity 2021.3 sin arbol de tipos y comprueba que cuadran al byte (solo lectura).
Uso: mira_anim.py <carpeta _Data> [nombre]"""
import collections, os, struct, sys, zlib
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'traductor'))
import escena

class R(escena.L):
    def __init__(s, b, d, t): super().__init__(b, d); s.base, s.fin = d, d + t
    def i(s): return s.u('i')
    def I(s): return s.u('I')
    def f(s): return s.u('f')
    def al(s): s.p = s.base + (s.p - s.base + 3 & ~3)
    def o(s): return s.u('B')
    def n(s):
        n = s.i(); assert 0 <= n < 1 << 20, 'cuenta'; return n
    def l(s, f): return [f() for _ in range(s.n())]
    def cad(s):
        n = s.n(); v = s.b[s.p:s.p + n].decode(); s.p += n; s.al(); return v
    def ref(s): return (s.i(), s.u('q'))
    def fs(s, n): return [s.f() for _ in range(n)]
    def bs(s, n): v = [s.o() for _ in range(n)]; s.al(); return v

def curva(r, n):
    k = [(r.f(), r.fs(n), r.fs(n), r.fs(n), r.i(), r.fs(n), r.fs(n)) for _ in range(r.n())]; r.i(); r.i(); r.i(); return k

def mano(r): r.fs(10); r.l(r.f); r.fs(4)
def clip(r):
    c = {'nombre': r.cad()}; c['modos'] = r.bs(3)
    for q in (4,): 
        for _ in range(r.n()): curva(r, 4); r.cad()
    assert r.n() == 0, 'comprimida'
    c['clasicas'] = 0
    for q in (3, 3, 3):
        for _ in range(r.n()): curva(r, 3); r.cad(); c['clasicas'] += 1
    for _ in range(r.n()): curva(r, 1); r.cad(); r.cad(); r.i(); r.ref(); c['clasicas'] += 1
    for _ in range(r.n()): r.l(lambda: (r.f(), r.ref())); r.cad(); r.cad(); r.i(); r.ref(); c['clasicas'] += 1
    c['hz'] = r.f(); r.i(); r.fs(6); r.i()
    r.fs(10 + 3 + 4)
    for _ in range(r.n()): r.fs(10 + 2 + 3 + 1)
    mano(r); mano(r); r.l(r.f); r.l(lambda: r.fs(3))
    r.fs(40); r.fs(3)
    c['corr'] = r.l(r.I); c['ncorr'] = r.I()
    c['nden'] = r.i(); c['cden'] = r.I(); c['hzden'] = r.f(); c['t0den'] = r.f(); c['den'] = r.l(r.f)
    c['cte'] = r.l(r.f)
    c['ini'], c['fin'] = r.f(), r.f(); r.fs(4); r.l(r.i); r.l(lambda: r.fs(2)); r.l(r.f)
    c['b'] = r.bs(11)
    def bi():
        v = [r.I(), r.I(), r.ref(), r.i(), r.o(), r.o()]; r.al(); return v
    c['uni'] = r.l(bi); c['pptr'] = r.l(r.ref); c['raiz'] = r.bs(2)
    c['ev'] = r.l(lambda: (r.f(), r.cad(), r.cad(), r.ref(), r.f(), r.i(), r.i()))
    return c

def control(r):
    c = {'nombre': r.cad()}; r.i()
    def capa():
        v = [r.I(), r.I(), r.fs(3), r.l(lambda: (r.I(), r.f())), r.I(), r.i(), r.f(), r.o(), r.o()]; r.al(); return v
    c['capas'] = r.l(capa)
    con = lambda: (r.I(), r.I(), r.f(), r.f())
    def tr():
        v = dict(con=r.l(con), dest=r.I(), full=r.I(), id=r.I(), us=r.I(), dur=r.f(), des=r.f(), sal=r.f(), tsal=r.o(), fija=r.o()); r.al(); v['int'] = r.i(); v['ord'] = r.o(); v['mis'] = r.o(); r.al(); return v
    def nodo():
        v = dict(tipo=r.I(), ev=r.I(), ev2=r.I(), hijos=r.l(r.I), um=r.l(r.f))
        r.l(lambda: r.fs(2)); r.l(r.f); r.l(lambda: r.fs(2)); r.l(r.f); r.l(lambda: r.l(r.I)); r.l(r.I); r.o(); r.al()
        v['clip'] = r.I(); v['dur'] = r.f(); r.f(); r.o(); r.al(); return v
    def est():
        v = dict(tr=r.l(tr), idx=r.l(r.i), arb=r.l(lambda: r.l(nodo)), nom=r.I(), cam=r.I(), full=r.I(), tag=r.I(), pv=r.I(), pm=r.I(), pc=r.I(), pt=r.I(), vel=r.f(), des=r.f()); v['ik'], v['def'], v['buc'], v['esp'] = r.bs(4); return v
    def maq():
        def sel():
            v = [r.l(lambda: (r.I(), r.l(con))), r.I(), r.o()]; r.al(); return v
        return dict(est=r.l(est), any=r.l(tr), sel=r.l(sel), ini=r.I(), nm=r.I())
    c['maq'] = r.l(maq)
    c['par'] = r.l(lambda: (r.I(), r.I(), r.I()))
    c['val'] = [r.l(lambda: r.fs(3)), r.l(lambda: r.fs(4)), r.l(lambda: r.fs(3)), r.l(r.f), r.l(r.i), r.l(r.o)]; r.al()
    c['tos'] = dict(r.l(lambda: (r.I(), r.cad()))); c['clips'] = r.l(r.ref)
    c['smbr'] = r.l(lambda: (r.I(), r.i(), r.I(), r.I())); c['smbi'] = r.l(r.I); c['smb'] = r.l(r.ref); c['multi'] = r.o(); r.al()
    return c

def todos(D):
    for e in ('sharedassets0.assets', 'sharedassets1.assets', 'resources.assets', 'sharedassets2.assets'):
        b, o, ex = escena.abre(os.path.join(D, e))
        for i, (c, d, t) in sorted(o.items()):
            if c in (74, 91):
                r = R(b, d, t)
                try: x = (clip if c == 74 else control)(r); ok = r.p == r.fin
                except Exception as z: x, ok = {'nombre': '?' + str(z)}, False
                yield e, i, c, x, ok, r

if __name__ == '__main__':
    D = sys.argv[1]; q = sys.argv[2] if len(sys.argv) > 2 else None
    n = collections.Counter(); uni = collections.Counter(); mal = 0; ev = collections.Counter(); est = collections.Counter(); con = collections.Counter(); K = collections.Counter()
    for e, i, c, x, ok, r in todos(D):
        n[c, ok] += 1
        if not ok:
            mal += 1
            if mal < 6: print('MAL', e, i, c, x['nombre'], r.p - r.base, r.fin - r.base)
            continue
        if q and x['nombre'] == q: print(e, i, x)
        if c == 74:
            for p, a, s, t, ct, pp in x['uni']: uni[t, ct, pp, a] += 1
            ev.update(z[1] for z in x['ev']); K['clasicas', x['clasicas'] > 0] += 1; K['densas', x['cden'] > 0] += 1; K['bucle', x['b'][1]] += 1; K['hz', x['hz']] += 1; K['ini', x['ini'] != 0] += 1
        else:
            K['capas', len(x['capas'])] += 1
            for m in x['maq']:
                K['sel', len(m['sel'])] += 1
                for s in m['est']:
                    est[len(s['arb']), tuple(len(a) for a in s['arb']), s['def'], s['vel'], x['tos'].get(s['pv'], ''), x['tos'].get(s['pt'], ''), s['des']] += 1
                for s in [m] + m['est']:
                    for t in s.get('tr', s.get('any', [])):
                        con['int', t['int'], t['ord'], t['mis'] if s is m else '-'] += 1; con['desf', t['des'] != 0] += 1; con['fija', t['fija'], t['dur'] > 0] += 1
                        for z in t['con']: con['modo', z[0]] += 1
                        if t['dest'] >= 30000: con['selector'] += 1
            K['smb', len(x['smb'])] += 1
    print(n); print(K); print(est); print(con); print(ev)
    nom = {zlib.crc32(s.encode()): s for s in 'm_IsActive m_Enabled m_Sprite m_Color.r m_Color.g m_Color.b m_Color.a m_Alpha m_AnchoredPosition.x m_AnchoredPosition.y m_SizeDelta.x m_SizeDelta.y m_FlipX m_FlipY m_SortingOrder m_Size.x m_Size.y m_FillAmount m_LocalScale.x material._Color.a m_Intensity m_fontColor.r m_fontColor.g m_fontColor.b m_fontColor.a m_Volume m_Interactable m_AnchorMin.x m_AnchorMin.y m_AnchorMax.x m_AnchorMax.y m_Pivot.x m_Pivot.y m_LocalPosition.z'.split()}
    for k, v in uni.most_common(): print(k, nom.get(k[3], ''), v)
