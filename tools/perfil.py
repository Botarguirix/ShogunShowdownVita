"""Resume un PERFIL de shogun_pc.exe. Uso: perfil.py archivo [n] : propio (la funcion en si) y total (con lo que llama)."""
import bisect, collections, os, subprocess, sys
exe = os.path.join(os.path.dirname(__file__), '..', 'build', 'pc', 'shogun_pc.exe'); n = int(sys.argv[2]) if len(sys.argv) > 2 else 30
S = sorted((int(x[0], 16), x[2]) for x in (y.split(None, 2) for y in subprocess.run(['C:/msys64/ucrt64/bin/nm', '-C', exe], capture_output=True, text=True).stdout.splitlines()) if len(x) == 3 and len(x[0]) == 16 and x[1] in 'tT')
nom = lambda a: S[bisect.bisect(S, (a, '~')) - 1][1].split('(')[0]
p, t, k = collections.Counter(), collections.Counter(), 0
for l in open(sys.argv[1]):
    v = [nom(int(x, 16)) for x in l.split()]
    if not v: k += 1; continue
    k += 1; p[v[0]] += 1
    for x in set(v): t[x] += 1
print('%d muestras' % k)
for (a, x), (b, y) in zip(p.most_common(n), t.most_common(n)): print('%5.1f%% %-62s %5.1f%% %s' % (100 * x / k, a[:62], 100 * y / k, b[:70]))
