"""Dice donde esta en UnityPlayer.dll una funcion interna de Unity y la desensambla (solo para entender como se comporta).
Uso: icall_unity.py <UnityPlayer.dll> UnityEngine.GameObject::GetComponentInChildren [bytes] | icall_unity.py <dll> 0x1801234 [bytes]"""
import struct, subprocess, sys
dll, que = sys.argv[1:3]; n = int(sys.argv[3], 0) if len(sys.argv) > 3 else 0x300
b = open(dll, 'rb').read(); pe = struct.unpack_from('<I', b, 60)[0]
ns, opt = struct.unpack_from('<H', b, pe + 6)[0], struct.unpack_from('<H', b, pe + 20)[0]; base = struct.unpack_from('<Q', b, pe + 24 + 24)[0]
S = [struct.unpack_from('<8sIIII', b, pe + 24 + opt + 40 * i) for i in range(ns)]
rva = lambda o: next(o - s[4] + s[2] for s in S if s[4] <= o < s[4] + s[3]); off = lambda r: next(r - s[2] + s[4] for s in S if s[2] <= r < s[2] + s[1])
def ver(v):
    subprocess.run(['C:/msys64/ucrt64/bin/objdump', '-d', '-M', 'intel', '--no-show-raw-insn', '--start-address=%#x' % v, '--stop-address=%#x' % (v + n), dll])
if que.startswith('0x'): ver(int(que, 16)); sys.exit()
i = b.find(b'\0' + que.encode() + b'\0'); assert i > 0, 'no esta'
j = b.find(struct.pack('<Q', base + rva(i + 1)))   # tabla de nombres; justo delante va la de funciones, en el mismo orden
tx = S[0]; Q = lambda o: struct.unpack_from('<Q', b, o)[0]; texto = lambda q: tx[2] <= q - base < tx[2] + tx[1]
def nombre(q):
    try: return not texto(q) and b'::' in b[off(q - base):off(q - base) + 200].split(b'\0')[0]
    except StopIteration: return False
k = j
while nombre(Q(k - 8)): k -= 8
c = j
while nombre(Q(c)): c += 8
f = Q(j - (c - k)); print('funcion %#x' % f); ver(f)
