"""Traduce las lineas "PILA ..." de shogun_pc.exe (con PILA=1) a nombres de funcion. Uso: ... | python tools/pila.py"""
import bisect, os, subprocess, sys
sys.stdout.reconfigure(encoding="utf8", errors="replace")
exe = os.path.join(os.path.dirname(__file__), '..', 'build', 'pc', 'shogun_pc.exe')
S = None
for l in sys.stdin.buffer:
    l = l.decode('utf8', 'replace').rstrip()
    if not l.startswith('PILA '):
        print(l)
        continue
    if not S:
        S = sorted((int(x[0], 16), x[2]) for x in (y.split(None, 2) for y in subprocess.run(['C:/msys64/ucrt64/bin/nm', '-C', exe], capture_output=True, text=True).stdout.splitlines()) if len(x) == 3 and len(x[0]) == 16)
    print('PILA', ' < '.join(S[bisect.bisect(S, (int(a, 16), '~')) - 1][1].split('(')[0] for a in l.split()[1:]))
