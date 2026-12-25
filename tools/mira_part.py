"""Lee particulas, estelas, mascaras y grupos de orden de Unity 2021.3 y comprueba que cuadran al byte (solo lectura).
Uso: mira_part.py <carpeta _Data> [-v]"""
import collections, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mira_anim import R, escena

def cur(r):
    n = r.n(); k = [r.fs(4) + [r.i()] + r.fs(2) for _ in range(n)]; r.i(); r.i(); r.i(); return [(x[0], x[1]) for x in k]
def mmc(r):
    m = r.u('H'); r.al(); a, b = r.f(), r.f(); c, d = cur(r), cur(r)
    return {0: a, 1: (a, c), 2: (a, c, d), 3: (b, a)}[m]
def grad(r):
    k = [r.fs(4) for _ in range(8)]; ct = [r.u('H') for _ in range(8)]; at = [r.u('H') for _ in range(8)]; m = r.i(); nc, na = r.o(), r.o(); r.al()
    return [m, [(round(ct[i] / 65535, 3), [round(x, 2) for x in k[i][:3]]) for i in range(nc)], [(round(at[i] / 65535, 3), round(k[i][3], 2)) for i in range(na)]]
def mmg(r):
    m = r.u('H'); r.al(); a, b = r.fs(4), r.fs(4); g, h = grad(r), grad(r); return {0: ('c', b), 1: ('g', g), 2: ('cc', a, b), 3: ('gg', g, h), 4: ('al', g)}[m]
def B(r, n): return r.bs(n)
def on(r): return r.bs(1)[0]
def multi(r, v=True): x = [r.f()] if v else []; return x + [r.i(), r.f(), mmc(r)]

def part(r):
    p = {}; r.ref(); p['largo'] = r.f(); p['vel'] = r.f(); p['parar'] = r.i(); p['cull'] = r.i(); p['anillo'] = r.i(); r.fs(2); p['velemis'] = r.i(); p['bucle'], p['prew'], p['solo'], p['real'], p['auto'] = B(r, 5)
    p['espera'] = mmc(r); p['mundo'] = r.i(); r.ref(); p['escala'] = r.i(); r.i()
    on(r); p['vida'] = mmc(r); p['rapidez'] = mmc(r); p['color'] = mmg(r); p['tam'] = [mmc(r) for _ in range(3)]; p['giro'] = [mmc(r) for _ in range(3)]; p['azgiro'] = r.f(); p['max'] = r.i(); r.fs(3); p['3d'] = B(r, 2); p['grav'] = mmc(r)
    f = {'on': on(r), 'tipo': r.i(), 'ang': r.f(), 'largo': r.f()}; r.fs(3); f['gro'] = r.f(); f['don'] = r.f(); f['pos'], f['rot'], f['esc'] = r.fs(3), r.fs(3), r.fs(3); r.i(); r.i(); r.f(); multi(r, False); [r.ref() for _ in range(5)]; f['al'] = B(r, 3); r.ref(); r.i(); r.f(); r.i(); B(r, 3); f['azar'] = r.fs(3); f['radio'] = multi(r); f['arco'] = multi(r); p['forma'] = f
    p['emis'] = [on(r), mmc(r), mmc(r), r.i(), r.l(lambda: (r.f(), mmc(r), r.i(), r.f(), r.f()))]
    p['Tam'] = [on(r), mmc(r), mmc(r), mmc(r), on(r)]
    p['Giro'] = [on(r), mmc(r), mmc(r), mmc(r), on(r)]
    p['Color'] = [on(r), mmg(r)]
    p['UV'] = [on(r), r.i(), r.i(), r.f(), mmc(r), mmc(r), r.fs(2), r.i(), r.i(), r.i(), r.i(), r.f(), r.i(), r.i(), r.l(r.ref), r.fs(2)]
    p['Vel'] = [on(r)] + [mmc(r) for _ in range(11)] + [on(r)]
    p['Her'] = [on(r), r.i(), mmc(r)]; p['VidaVel'] = [on(r), mmc(r), r.fs(2)]
    p['Fza'] = [on(r), mmc(r), mmc(r), mmc(r), B(r, 2)]
    p['Ext'] = [on(r), mmc(r), r.i(), r.I(), r.l(r.ref)]
    p['Lim'] = [on(r)] + [mmc(r) for _ in range(4)] + [B(r, 4), r.f(), mmc(r)]
    p['Ruido'] = [on(r), mmc(r), mmc(r), mmc(r), on(r), r.f(), on(r), r.i(), r.f(), r.f(), r.i(), mmc(r), mmc(r), mmc(r), mmc(r), on(r), mmc(r), mmc(r), mmc(r)]
    p['TamVel'] = [on(r), mmc(r), mmc(r), mmc(r), r.fs(2), on(r)]; p['GiroVel'] = [on(r), mmc(r), mmc(r), mmc(r), on(r), r.fs(2)]; p['ColVel'] = [on(r), mmg(r), r.fs(2)]
    p['Choque'] = [on(r), r.i(), r.i(), r.f(), B(r, 3), r.l(r.ref), mmc(r), mmc(r), mmc(r), r.f(), r.f(), r.f(), r.I(), r.i(), r.i(), r.f(), B(r, 3)]
    p['Gat'] = [on(r), r.i(), r.i(), r.i(), r.i(), r.i(), r.f(), r.l(r.ref)]
    p['Sub'] = [on(r), r.l(lambda: (r.ref(), r.i(), r.i(), r.f()))]
    p['Luz'] = [on(r), r.f(), r.ref(), B(r, 4), mmc(r), mmc(r), r.i()]
    p['Est'] = [on(r), r.i(), r.f(), mmc(r), r.f(), r.i(), r.i(), r.f(), B(r, 8), mmg(r), mmc(r), mmg(r)]
    p['Dat'] = [on(r)] + [(r.i(), r.i(), mmg(r), [mmc(r) for _ in range(4)]) for _ in range(2)]
    return p
def base(r):
    d = {'go': r.ref(), 'enc': r.o()}; r.p += 9; r.al(); r.p += 44; d['mat'] = r.l(r.ref); r.p += 40; d['capaId'], d['capa'], d['orden'] = r.i(), r.u('h'), r.u('h'); return d
def rend(r):
    d = base(r); d['modo'] = r.u('H'); d['dist'] = r.u('H'); d['sort'] = r.u('H'); r.al(); d['min'], d['max'] = r.f(), r.f(); d['cv'], d['v'], d['l'], d['fudge'] = r.fs(4); d['norm'], d['sb'], d['rough'] = r.f(), r.f(), 0; d['alin'] = r.i(); d['piv'] = r.fs(3); d['flip'] = r.fs(3); r.p = r.fin; return d
def estela(r):
    d = base(r); d['t'] = r.f(); d['ancho'] = r.f(); d['cw'] = cur(r); d['col'] = grad(r); d['q'] = [r.i() for _ in range(4)]; d['sb'] = r.f(); d['gl'] = r.bs(1); d['min'] = r.f(); d['auto'], d['emite'] = r.bs(2); return d
def masc(r):
    d = base(r); d['img'] = r.ref(); d['corte'] = r.f(); d['f'], d['b'] = r.i(), r.i(); d['fc'], d['bc'], d['fo'], d['bo'] = [r.u('h') for _ in range(4)]; d['rango'] = r.bs(1); d['pt'] = r.i(); return d
def grupo(r):
    d = {'go': r.ref(), 'enc': r.bs(1), 'capaId': r.i(), 'capa': r.u('h'), 'orden': r.u('h')}; return d

if __name__ == '__main__':
    D = sys.argv[1]; n = collections.Counter(); U = collections.Counter()
    for e in ('level1', 'level2', 'level4', 'resources.assets', 'sharedassets2.assets', 'sharedassets4.assets'):
        b, o, ex = escena.abre(os.path.join(D, e))
        mats = {i: escena.cadena(b, d, d)[0] for i, (c, d, t) in o.items() if c == 21}
        noms = {}
        def nom(g): d = o[g][1]; k = struct.unpack_from('<i', b, d)[0]; return escena.cadena(b, d, d + 8 + 12 * k)[0]
        for i, (c, d, t) in sorted(o.items()):
            f = {198: part, 199: rend, 96: estela, 331: masc, 210: grupo}.get(c)
            if not f: continue
            r = R(b, d, t)
            try: x = f(r); ok = r.p - 3 <= r.fin <= r.p
            except Exception as z: x, ok = repr(z), False
            n[c, ok] += 1
            if not ok and n[c, ok] < 3: print('MAL', e, i, c, r.p - r.base, t, str(x)[:300])
            if ok:
                if c == 198:
                    for q in ('Tam', 'Giro', 'Color', 'UV', 'Vel', 'Her', 'VidaVel', 'Fza', 'Ext', 'Lim', 'Ruido', 'TamVel', 'GiroVel', 'ColVel', 'Choque', 'Gat', 'Sub', 'Luz', 'Est', 'Dat'): U[q] += x[q][0]
                    U['forma', x['forma']['tipo'] if x['forma']['on'] else -1] += 1; U['mundo', x['mundo']] += 1; U['prew', x['prew']] += 1; U['escala', x['escala']] += 1; U['azar', tuple(x['forma']['azar'])] += 1
                elif c in (199, 96, 331, 210): x['mats'] = [mats.get(m[1], m) if m[0] == 0 else (ex[m[0] - 1].split('/')[-1], m[1]) for m in x.get('mat', [])]; U[c, str(x['mats']), x.get('modo'), x.get('alin')] += 1
                if '-v' in sys.argv: print(e, i, c, nom(struct.unpack_from('<q', b, d + 4)[0]), x)
    print(n); [print(k, v) for k, v in U.most_common()]
