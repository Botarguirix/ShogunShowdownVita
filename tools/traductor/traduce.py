"""Traduce a C++ los metodos .NET alcanzables desde unas clases del juego.

Uso: traduce.py <carpeta Managed> <salida> --rt <carpeta runtime> [--clases A,B,...] [--todo] [--partes N]
La salida es codigo derivado del juego: solo va a build/ o work/, nunca al repositorio.
"""
import argparse
import collections
import copy
import hashlib
import os
import re
import struct
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cil  # noqa: E402
import escena  # noqa: E402
from cil import sustituye, texto  # noqa: E402

CT = {'void': 'void', 'bool': 'uint8_t', 'char': 'uint16_t', 'i1': 'int8_t', 'u1': 'uint8_t', 'i2': 'int16_t', 'u2': 'uint16_t',
      'i4': 'int32_t', 'u4': 'uint32_t', 'i8': 'int64_t', 'u8': 'uint64_t', 'r4': 'float', 'r8': 'double', 'i': 'iptr', 'u': 'iptr'}
KS = {'bool': 'i4', 'char': 'i4', 'i1': 'i4', 'u1': 'i4', 'i2': 'i4', 'u2': 'i4', 'i4': 'i4', 'u4': 'i4', 'i8': 'i8', 'u8': 'i8',
      'r4': 'r4', 'r8': 'r8', 'i': 'p', 'u': 'p', 'string': 'o', 'object': 'o'}
CK = {'i4': 'int32_t', 'i8': 'int64_t', 'r4': 'float', 'r8': 'double', 'p': 'iptr', 'o': 'Obj *'}
OBJ, CAD = ('v', 'object'), ('v', 'string')
FIJOS = {'System.Delegate': [('void *', 'f', 0), ('Obj *', 'obj', 1), ('Obj *', 'lista', 1), ('int32_t', 'est', 0)],
         'System.MulticastDelegate': [], 'System.Type': [('Clase *', 'c', 0)], 'System.Array': [('int32_t', 'n', 0), ('int32_t', 'dims', 0)]}
# Partes de la biblioteca que no se traducen: si algo las llama, avisa en marcha con su nombre.
CORTES = ('System.Reflection.', 'System.Globalization.', 'System.Security.', 'System.Resources.', 'System.Diagnostics.', 'System.IO.',
          'System.Runtime.Remoting.', 'System.Runtime.Serialization.', 'System.Runtime.InteropServices.', 'System.RuntimeType', 'System.Type',
          'System.Delegate', 'System.MulticastDelegate', 'System.Threading.', 'System.Environment', 'System.AppDomain', 'System.Console',
          'System.Number', 'System.TimeZoneInfo', 'System.DateTimeFormat', 'System.DateTimeParse', 'System.Text.Encoding', 'System.Text.UTF',
          'System.Net.', 'Mono.', 'Microsoft.', 'System.Runtime.CompilerServices.RuntimeHelpers', 'System.Activator', 'System.Enum',
          'System.ParseNumbers', 'System.Runtime.CompilerServices.Async', 'System.Buffers.', 'System.Resources', 'System.Text.Normalization',
          'System.Runtime.ExceptionServices.', 'System.Runtime.CompilerServices.ConditionalWeakTable', 'System.Attribute', 'System.GC')
LISTAS = {'GetComponents', 'GetComponentsInChildren', 'GetComponentsInParent', 'FindObjectsOfType', 'FindObjectsByType', 'LoadAll', 'ConvertObjects'}
MENSAJES = ['Awake', 'OnEnable', 'Start', 'FixedUpdate', 'Update', 'LateUpdate', 'OnDisable', 'OnDestroy',
            'OnBeforeTransformParentChanged', 'OnTransformParentChanged', 'OnTransformChildrenChanged', 'OnRectTransformDimensionsChange', 'OnCanvasHierarchyChanged',
            'OnCanvasGroupChanged', 'OnDidApplyAnimationProperties']
EXCEPCIONES = ['System.NullReferenceException', 'System.IndexOutOfRangeException', 'System.InvalidCastException', 'System.DivideByZeroException',
               'System.OverflowException', 'System.NotSupportedException', 'System.ArgumentException', 'System.ArgumentOutOfRangeException',
               'System.ArgumentNullException', 'System.InvalidOperationException']


def san(s):
    return re.sub(r'\W', '_', s)


def h6(s):
    return hashlib.md5(s.encode()).hexdigest()[:6]


class NoSoportado(Exception):
    pass


class Traductor:
    def __init__(self, carpeta, rt):
        self.u = carpeta if isinstance(carpeta, cil.Universo) else cil.Universo(carpeta)
        self.nativas, self.nat_usadas = {}, set()   # nombre: numeros de parametros que admite
        for r, _, fs in os.walk(rt):
            for f in fs:
                if f.endswith('.cpp'):
                    for n, p in re.findall(r'^[\w\s\*]*?\b(n_\w+)\s*\(([^()]*)\)', open(os.path.join(r, f), encoding='utf8').read(), re.M):
                        self.nativas.setdefault(n, set()).add(len(p.split(',')) if p.strip() else 0)
        self.nom_t, self.usados = {}, {}
        self.met, self.cola = {}, collections.deque()  # clave -> (nombre, texto)
        self.inst, self.clases, self.pend_vt = {}, {}, []
        self.vllam = collections.defaultdict(dict)   # clave de tipo -> metodos virtuales llamados
        self.insts_de = collections.defaultdict(list)
        self.structs, self.orden_vt = {}, []
        self.estat = {}
        self.lits, self.lit_l = {}, []
        self.datos, self.dat_l = {}, []
        self.faltan = collections.Counter()   # sin implementacion nativa
        self.cortadas = collections.Counter()
        self.errores = {}
        self.puentes = []
        self.des = {}
        self._c = {}
        self.con_captura = set()
        self.sust, self.nombrados, self.exporta, self.json = {}, {}, [], {}
        self.orig = {}   # metodos sustituidos a los que su propio sustituto llama
        for lib in ('VitaPuente', 'VitaJuego'):
            p = self.u.carga(lib)
            for d in p.tipos[1:] if p else []:
                if d.nombre.startswith('S_'):
                    for m in d.metodos:
                        self.sust[(d.nombre[2:], m.nombre)] = (cil.simple(d), m)

    def original(self, t, m, quien):
        """Dentro de un sustituto, llamar al metodo sustituido es llamar al del juego, no a si mismo."""
        su = self.sust.get((san(self.d(t).completo), m.nombre)) if t[0] == 'c' else None
        if not su or su[1] is not quien:
            return m
        if m not in self.orig:
            self.orig[m] = copy.copy(m)
            self.orig[m].nombre += '__original'
        return self.orig[m]

    # ---- nombres y tipos ----
    def T(self, completo, asm=None, args=()):
        t = self.u.tipo(completo, asm)
        if not t:
            raise KeyError(completo)
        r = cil.simple(t)
        return ('c', t, tuple(args)) if args else r

    def d(self, t):
        return cil.def_de(self.u, t)

    def nt(self, t):
        n = self.nom_t.get(t)
        if not n:
            s = texto(t)
            n = san(s).strip('_') if t[0] != 'sz' else san(texto(t[1])).strip('_') + '_arr'
            if t[0] == 'v':
                n = 'System_' + cil.NOMBRE_PRIM[t[1]]
            if len(n) > 90:
                n = n[:80] + h6(s)
            if n in self.usados and self.usados[n] != t:
                n += '_' + h6(s + (t[1].asm.nombre if t[0] == 'c' else ''))
            self.usados[n] = t
            self.nom_t[t] = n
        return n

    def base_enum(self, d):
        for c in d.campos:
            if not c.estatico:
                return d.asm.tipo_campo(c)

    def esval(self, t):
        k = t[0]
        if k == 'v':
            return t[1] not in ('string', 'object')
        return k == 'c' and t[1].es_valor or k in ('ptr', 'ref', 'fn')

    def esenum(self, t):
        return t[0] == 'c' and t[1].es_enum

    def ct(self, t):
        """Tipo C++ para campos, locales y parametros."""
        k = t[0]
        if k == 'v':
            return CT.get(t[1], 'Obj *')
        if k in ('ptr', 'ref', 'fn'):
            return 'iptr'
        if k == 'c' and t[1].es_valor:
            if t[1].es_enum:
                return self.ct(self.base_enum(t[1]))
            self.struct(t)
            return 'V_' + self.nt(t)
        if k in ('var', 'mvar'):
            raise NoSoportado('tipo generico sin resolver ' + texto(t))
        return 'Obj *'

    def ks(self, t):
        k = t[0]
        if k == 'v':
            if t[1] not in KS:
                raise NoSoportado('tipo ' + t[1])
            return KS[t[1]]
        if k in ('ptr', 'ref', 'fn'):
            return 'p'
        if k == 'c' and t[1].es_valor:
            return self.ks(self.base_enum(t[1])) if t[1].es_enum else 'V_' + self.nt_struct(t)
        return 'o'

    def nt_struct(self, t):
        self.struct(t)
        return self.nt(t)

    def padre(self, t):
        if t[0] in ('sz', 'md'):
            return self.T('System.Array', 'mscorlib')
        d = self.d(t)
        return sustituye(d.padre, t[2] if t[0] == 'c' else (), ()) if d.padre else None

    def args(self, t):
        return t[2] if t[0] == 'c' else ()

    def campos(self, t):
        """Campos de instancia propios: [(Campo, tipo, nombre)]"""
        d = self.d(t)
        r, vis = [], set()
        for c in d.campos:
            if not c.estatico:
                n = 'f_' + san(c.nombre)
                if n in vis:
                    n += '_%d' % c.fila
                vis.add(n)
                r.append((c, sustituye(d.asm.tipo_campo(c), self.args(t), ()), n))
        return r

    def struct(self, t):
        """Asegura la definicion del struct (valor o clase); los de valor quedan en orden de dependencia."""
        if t in self.structs:
            return
        self.structs[t] = None
        try:
            self.struct2(t)
        except NoSoportado as e:   # se conserva el hueco: los campos dificiles quedan opacos
            del self.structs[t]
            raise NoSoportado('campo de %s: %s' % (texto(t), e))

    def struct2(self, t):
        d = self.d(t)
        val = d.es_valor
        n = self.nt(t)
        L, refs = [], []
        if d.completo in FIJOS:
            for ct, nom, ref in FIJOS[d.completo]:
                L.append('%s%s;' % (ct if ct.endswith('*') else ct + ' ', nom))
                if ref:
                    refs.append(nom)
            cs = []
        else:
            cs = self.campos(t)
        prim = t[0] == 'v' and val
        expl = d.flags & 0x18 == 0x10 and cs
        for c, ft, fn in cs:
            ct = CT[t[1]] if prim else self.ct(ft)
            s = '%s%s;' % (ct if ct.endswith('*') else ct + ' ', fn)
            if expl:
                o = d.asm.offsets.get(c.fila, 0)
                s = 'struct { %s%s };' % ('char _p%d[%d]; ' % (c.fila, o) if o else '', s)
            L.append(s)
            if not prim:
                refs += self.refs_de(ft, fn)
        if expl:
            L = ['union { ' + ' '.join(L) + ' };']
        if val and not cs:
            L = ['uint8_t _d[%d];' % max(1, d.tam)]
        p = self.padre(t)
        if val:
            txt = 'struct V_%s { %s };' % (n, ' '.join(L))
        else:
            if p:
                self.struct(p)
            txt = 'struct O_%s : %s { %s };' % (n, 'O_' + self.nt(p) if p else 'Obj', ' '.join(L))
        self.structs[t] = (txt, refs, val)
        self.orden_vt.append(t)

    def refs_de(self, ft, fn):
        if not self.esval(ft):
            return [fn]
        if ft[0] == 'c' and not ft[1].es_enum:
            self.struct(ft)
            return ['%s.%s' % (fn, x) for x in self.structs[ft][1]] if self.structs[ft] else []
        return []

    def refs_todas(self, t):
        self.struct(t)
        r = []
        while t:
            r += self.structs[t][1] if self.structs[t][2] else ['O_%s::%s' % (self.nt(t), x) for x in self.structs[t][1]]   # la hija puede repetir un nombre de la madre
            t = self.padre(t) if not self.structs[t][2] else None
            if t:
                self.struct(t)
        return r

    # ---- jerarquia ----
    def memo(self, cual, k, f):
        z = (cual, k)
        if z not in self._c:
            self._c[z] = f()
        return self._c[z]

    def itfs(self, t):
        def f():
            r = []
            if t[0] == 'sz':
                for n in ('IList`1', 'ICollection`1', 'IEnumerable`1', 'IReadOnlyList`1', 'IReadOnlyCollection`1'):
                    r.append(self.T('System.Collections.Generic.' + n, 'mscorlib', (t[1],)))
            x = t
            while x:
                d = self.d(x)
                for i in d.interfaces:
                    i = sustituye(i, self.args(x), ())
                    for j in [i] + self.itfs(i):
                        if j not in r:
                            r.append(j)
                x = self.padre(x)
            return r
        return self.memo('itfs', t, f)

    def clave_sig(self, m, ta):
        m.tipo.asm.firma(m)
        return m.nombre, m.ngen, tuple(sustituye(p, ta, ()) for p in m.pars), sustituye(m.ret, ta, ())

    def vtabla(self, t):
        """[(clave de firma, (tipo, metodo))]"""
        def f():
            p = self.padre(t)
            r = list(self.vtabla(p)) if p else []
            if t[0] in ('sz', 'md'):
                return r
            d, ta = self.d(t), self.args(t)
            for m in d.metodos:
                if not m.virtual or m.estatico:
                    continue
                k = self.clave_sig(m, ta)
                if not m.nuevo:
                    for i in range(len(r) - 1, -1, -1):
                        if r[i][0] == k:
                            r[i] = (k, (t, m))
                            break
                    else:
                        r.append((k, (t, m)))
                else:
                    r.append((k, (t, m)))
            for (bt, bm, _), (dt, dm, _) in d.impls:
                if not self.d(dt).es_interfaz:
                    k = self.clave_sig(dm, self.args(sustituye(dt, ta, ())))
                    for i in range(len(r)):
                        if r[i][0] == k:
                            r[i] = (r[i][0], (t, bm))
            return r
        return self.memo('vt', t, f)

    def ranura(self, t, m):
        def f():
            if self.d(t).es_interfaz:
                return self.d(t).metodos.index(m)
            k = self.clave_sig(m, self.args(t))
            v = self.vtabla(t)
            for i in range(len(v) - 1, -1, -1):
                if v[i][0] == k:
                    return i
            raise NoSoportado('ranura de %s' % m)
        return self.memo('ran', (t, m), f)

    def impl_itf(self, t, it, im):
        """Metodo de t que implementa im de la interfaz it."""
        def f():
            k = self.clave_sig(im, self.args(it))
            x = t
            if t[0] == 'sz' and it[2] and it[1].ns == 'System.Collections.Generic':
                arr = self.d(t)
                pref = {'ICollection`1': 'ICollection_', 'IReadOnlyList`1': 'IReadOnlyList_', 'IReadOnlyCollection`1': 'IReadOnlyCollection_', 'IEnumerable`1': 'IEnumerable_'}.get(it[1].nombre, '')
                for m in arr.metodos:
                    if m.nombre == 'InternalArray__' + pref + im.nombre:
                        arr.asm.firma(m)
                        return self.T('System.Array', 'mscorlib'), m, (t[1],) if m.ngen else ()
            while x:
                d, ta = self.d(x), self.args(x)
                for (bt, bm, _), (dt, dm, _) in d.impls:
                    if dm is im and sustituye(dt, ta, ()) == it:
                        return x, bm, ()
                x = self.padre(x)
            x = t
            while x:
                d, ta = self.d(x), self.args(x)
                for m in d.metodos:
                    if m.nombre == im.nombre and m.virtual and m.publico and self.clave_sig(m, ta) == k:
                        return x, m, ()
                x = self.padre(x)
            if not im.abstracto and im.rva and not im.estatico:   # respuesta por defecto de la propia interfaz
                return it, im, ()
            return None
        return self.memo('ii', (t, it, im), f)

    # ---- alcance ----
    def abierto(self, t):
        """typeof(Lista<>) y similares: solo existen como nombre."""
        if t[0] in ('var', 'mvar'):
            return True
        if t[0] in ('sz', 'md', 'ptr', 'ref'):
            return self.abierto(t[1])
        return t[0] == 'c' and (t[1].ngen > len(t[2]) or any(self.abierto(a) for a in t[2]))

    def cl(self, t):
        """Nombre del descriptor de clase; lo encola para emitir."""
        if t not in self.clases:
            self.clases[t] = True
            if self.abierto(t):
                return 'K_' + self.nt(t)
            d = self.d(t)
            if t[0] in ('sz', 'md'):
                self.cl(t[1])
            elif t[0] in ('ptr', 'ref', 'fn'):
                pass
            else:
                self.ct(t) if self.esval(t) and not self.esenum(t) and t[0] != 'v' else None
                if not d.es_interfaz and t != ('v', 'void'):
                    self.struct(t)
                for a in self.args(t):
                    self.cl(a)
            p = self.padre(t) if d and t[0] not in ('ptr', 'ref', 'fn') else None
            if p:
                self.cl(p)
        return 'K_' + self.nt(t)

    def claves_super(self, t):
        r, x = [], t
        while x:
            r.append(x)
            x = self.padre(x)
        for i in self.itfs(t):
            r.append(self.clave_itf(i))
        return r

    def clave_itf(self, i):
        return ('itf', i[1]) if i[0] == 'c' and i[2] and i[1].es_interfaz else i

    def instancia(self, t):
        if t in self.inst:
            return
        self.inst[t] = True
        self.cl(t)
        for s in self.claves_super(t):
            self.insts_de[s].append(t)
            for (vt, m) in list(self.vllam[s]):
                self.marca_impl(t, vt, m)

    def marca_impl(self, t, vt, m):
        if self.d(vt).es_interfaz:
            for i in self.itfs(t):
                if i[0] == 'c' and vt[0] == 'c' and i[1] is vt[1]:
                    r = self.impl_itf(t, i, m)
                    if r:
                        self.usa(*r)
        else:
            i = self.ranura(vt, m)
            _, (it, im) = self.vtabla(t)[i]
            if not im.abstracto:
                self.usa(it, im, ())

    def vllama(self, t, m):
        k = self.clave_itf(t)
        if (t, m) not in self.vllam[k]:
            self.vllam[k][(t, m)] = True
            for i in list(self.insts_de[k]):
                self.marca_impl(i, t, m)

    def nativa(self, t, m, ma):
        d = self.d(t)
        b = 'n_' + san(d.completo) + '_' + san(m.nombre)
        d.asm.firma(m)
        s = b + ''.join('_' + ('_' if i == 0 else '') + san(texto(p).split('.')[-1].split('/')[-1]) for i, p in enumerate(m.pars))
        n = len(m.pars) + (0 if m.estatico else 1) + len(self.args(t)) + len(ma)
        return s if n in self.nativas.get(s, ()) else b if n in self.nativas.get(b, ()) else None

    def firma_c(self, t, m, ma, nombre):
        ta = self.args(t)
        ps = [] if m.estatico else ['iptr a0' if self.d(t).es_valor else 'Obj *a0']
        o = len(ps)
        for i, p in enumerate(m.pars):
            c = self.ct(sustituye(p, ta, ma))
            ps.append('%s%sa%d' % (c, '' if c.endswith('*') else ' ', i + o))
        r = self.ct(sustituye(m.ret, ta, ma))
        return r, '%s%s%s(%s)' % (r, '' if r.endswith('*') else ' ', nombre, ', '.join(ps))

    def usa(self, t, m, ma):
        """Registra un metodo concreto y devuelve su nombre en C++."""
        k = (t, m, ma)
        if k in self.met:
            return self.met[k][0]
        m.tipo.asm.firma(m)
        s = texto(t) + str(m) + ','.join(map(texto, ma)) + texto(m.ret) + str(m.fila)
        n = 'm_%s_%s_%s' % (self.nt(t)[:70], san(m.nombre)[:40], h6(s))
        self.met[k] = [n, None, None]
        self.cola.append(k)
        return n

    def cctor(self, t):
        for m in self.d(t).metodos:
            if m.nombre == '.cctor':
                return m

    def estatico(self, t):
        """Struct de campos estaticos de un tipo."""
        if t not in self.estat:
            self.estat[t] = None
            d, L, refs = self.d(t), [], []
            for c in d.campos:
                if c.estatico and not c.literal:
                    ft = sustituye(d.asm.tipo_campo(c), self.args(t), ())
                    ct = self.ct(ft)
                    fn = 'f_%s_%d' % (san(c.nombre), c.fila)
                    L.append('%s%s;' % (ct if ct.endswith('*') else ct + ' ', fn))
                    refs += self.refs_de(ft, fn)
            self.estat[t] = (L, refs)
            c = self.cctor(t)
            if c:
                self.usa(t, c, ())
            self.cl(t)
        return 'E_' + self.nt(t)

    def literal(self, tok, asm):
        s = asm.cadena_us(tok & 0xffffff)
        if s not in self.lits:
            self.lits[s] = len(self.lit_l)
            self.lit_l.append(s)
        return 'LIT(%d)' % self.lits[s]

    def dato(self, c):
        if c not in self.datos:
            a = c.tipo.asm
            t = a.tipo_campo(c)
            n = {'i8': 8, 'u8': 8, 'i4': 4, 'u4': 4, 'i2': 2, 'char': 2, 'u1': 1}.get(t[1]) if t[0] == 'v' else t[1].tam
            o = a.off(a.rvas[c.fila])
            self.datos[c] = len(self.dat_l)
            self.dat_l.append(a.b[o:o + n])
        return self.datos[c]

    # ---- bucle ----
    def corre(self):
        while self.cola:
            k = self.cola.popleft()
            self.met[k][1:] = self.traduce(k)

    def traduce(self, k):
        t, m, ma = k
        n = self.met[k][0]
        r, cab = self.firma_c(t, m, ma, n)
        d = self.d(t)
        nom = '%s::%s' % (texto(t), m.nombre)
        pas = ', '.join('a%d' % i for i in range(len(m.pars) + (not m.estatico)))
        if len(ma) == 1 and m.nombre in LISTAS and d.ns.startswith('UnityEngine'):
            self.instancia(('sz', ma[0]))   # el motor devuelve una lista de ese tipo
        intr = INTRINSECAS.get('%s::%s' % (d.completo, m.nombre))
        if intr:
            b = intr(self, t, m, ma)
            if b is not None:
                return cab, '{ %s }' % b
        su = self.sust.get((san(d.completo), m.nombre)) if m.nombre != '.cctor' else None
        if su and not ma:
            return cab, '{ %s%s(%s); }' % ('' if r == 'void' else 'return ', self.usa(su[0], su[1], ()), pas)
        nat = self.nativa(t, m, ma)
        if nat:
            self.nat_usadas.add(nat)
            ex = [self.cl(x) for x in self.args(t) + ma]
            proto = self.firma_c(t, m, ma, nat)[1]
            if ex:
                proto = proto[:-1] + (', ' if pas else '') + ', '.join('Clase *' for _ in ex) + ')'
            return cab, '{ %s; %s%s(%s); }' % (proto, '' if r == 'void' else 'return ', nat, ', '.join(([pas] if pas else []) + ['&' + x for x in ex]))
        if m.impl & 3 == 3 and d.padre and self.es_delegado(t):
            return cab, self.delegado(t, m, r)
        corte = d.completo.startswith(CORTES) and not d.es_interfaz
        if corte or m.interno or m.impl & 0x1000 or m.flags & 0x2000:
            (self.cortadas if corte else self.faltan)[nom] += 1
            return cab, '{ %ssin_hacer("%s"); }' % ('' if r == 'void' else 'return *(%s*)' % r, nom.replace('"', "'"))
        try:
            c = Cuerpo(self, t, m, ma, r)
            b = c.texto()
            if c.reg:
                self.con_captura.add(n)   # setjmp: las variables no pueden vivir en registros
            return cab, b
        except (NoSoportado, KeyError, ValueError) as e:
            self.errores[nom] = '%s: %s' % (type(e).__name__, e)
            return cab, '{ %ssin_hacer("%s [%s]"); }' % ('' if r == 'void' else 'return *(%s*)' % r, nom.replace('"', "'"), san(str(e)))

    def es_delegado(self, t):
        p = self.padre(t)
        return bool(p and p[0] == 'c' and p[1].completo == 'System.MulticastDelegate')

    def delegado(self, t, m, r):
        n = len(m.pars)
        if m.nombre == '.ctor':
            raise AssertionError('delegado')
        if m.nombre != 'Invoke':
            return '{ %ssin_hacer("delegado asincrono"); }' % ('' if r == 'void' else 'return *(%s*)' % r)
        ts = [self.ct(sustituye(p, self.args(t), ())) for p in m.pars]
        al = ', '.join('a%d' % (i + 1) for i in range(n))
        return ('{ Deleg *d = (Deleg *)nn(a0); if (d->lista) { Arr *l = (Arr *)d->lista; for (int i = 0; i < l->n - 1; i++) { Obj *x = l->o()[i]; %s(x%s); } '
                'd = (Deleg *)l->o()[l->n - 1]; } if (d->est) return ((%s (*)(%s))d->f)(%s); return ((%s (*)(%s))d->f)(%s); }') % (
            self.met[(t, m, ())][0], ', ' + al if n else '', r, ', '.join(ts), al, r, ', '.join(['Obj *'] + ts), ', '.join(['d->obj'] + ([al] if n else [])))

    # ---- datos de guiones ----
    def deserializa(self, t):
        """Nombre de la funcion que rellena un objeto con los datos guardados por Unity."""
        if t not in self.des:
            n = 'des_' + self.nt(t)
            self.des[t] = [n, '']
            L, cad, x = [], [], t
            while x and self.d(x).completo not in ('UnityEngine.MonoBehaviour', 'UnityEngine.ScriptableObject', 'System.Object', 'System.ValueType'):
                cad.insert(0, x)
                x = self.padre(x)
            sn = ('V_' if self.d(t).es_valor else 'O_') + self.nt(t)
            self.struct(t)
            for x in cad:
                d = self.d(x)
                for c, ft, fn in self.campos(x):
                    at = [a for a, _ in d.asm.atributos(4, c.fila)]
                    if c.flags & 0x80 or c.flags & 0x20 or 'System.NonSerializedAttribute' in at:
                        continue
                    if c.flags & 7 != 6 and 'UnityEngine.SerializeField' not in at and not self.integrado(x):
                        continue
                    if 'UnityEngine.SerializeReference' in at:
                        raise NoSoportado('SerializeReference en ' + texto(x))
                    s = self.lee_ser(ft, 'o->' + (('O_%s::' % self.nt(x)) if not self.d(x).es_valor else '') + fn, 0)
                    if s:
                        L.append('  ' + s)
            self.des[t][1] = 'void %s(void *p, Des &r) { %s *o = (%s *)p; (void)o;\n%s\n}' % (n, sn, sn, '\n'.join(L))
            C = []
            for x in cad:   # la copia sigue el mismo criterio que la lectura
                d = self.d(x)
                for c, ft, fn in self.campos(x):
                    at = [a for a, _ in d.asm.atributos(4, c.fila)]
                    if c.flags & 0xa0 or 'System.NonSerializedAttribute' in at or (c.flags & 7 != 6 and 'UnityEngine.SerializeField' not in at and not self.integrado(x)):
                        continue
                    q = ('O_%s::' % self.nt(x) if not self.d(x).es_valor else '') + fn
                    s = self.copia_ser(ft, 'o->' + q, 'v->' + q, 0)
                    if s:
                        C.append('  ' + s)
            self.des[t].append('void cop_%s(void *p, void *q, Cop &r) { %s *o = (%s *)p, *v = (%s *)q; (void)o; (void)v; (void)r;\n%s\n}' % (self.nt(t), sn, sn, sn, '\n'.join(C)))
        return self.des[t][0]

    def copia_ser(self, t, dst, src, prof):
        """Copia de un campo guardable de un objeto vivo a otro (Instantiate)."""
        if self.esenum(t):
            t = self.base_enum(t[1])
        if t[0] == 'v':
            return '%s = %s;' % (dst, src) if t[1] in ('bool', 'char', 'i1', 'u1', 'i2', 'u2', 'i4', 'u4', 'i8', 'u8', 'r4', 'r8', 'string') else None
        if t[0] == 'sz' or (t[0] == 'c' and t[1].completo == 'System.Collections.Generic.List`1'):
            if prof:
                return None
            e = t[1] if t[0] == 'sz' else t[2][0]
            s = self.copia_ser(e, 'e[i]', 'w[i]', 1)
            if not s:
                return None
            ce, ka = self.ct(e) + ' ', self.cl(('sz', e))
            if t[0] == 'sz':
                return '{ Arr *b = (Arr *)%s; int n = b ? b->n : 0; Arr *a = (Arr *)nuevo_arr(&%s, n); %s*e = (%s*)a->d(); %s*w = b ? (%s*)b->d() : e; for (int i = 0; i < n; i++) { %s } %s = a; }' % (src, ka, ce, ce, ce, ce, s, dst)
            on = 'O_' + self.nt_struct(t)
            return '{ %s *b = (%s *)%s; int n = b ? b->f__size : 0; Arr *a = (Arr *)nuevo_arr(&%s, n); %s*e = (%s*)a->d(); %s*w = n ? (%s*)((Arr *)b->f__items)->d() : e; for (int i = 0; i < n; i++) { %s } Obj *l = nuevo(&%s); ((%s *)l)->f__items = a; ((%s *)l)->f__size = n; %s = l; }' % (
                on, on, src, ka, ce, ce, ce, ce, s, self.cl(t), on, on, dst)
        if t[0] != 'c':
            return None
        n = t[1].completo
        if self.deriva(t, 'UnityEngine.Object'):
            return '%s = r.ref(%s);' % (dst, src)
        if n in ('UnityEngine.AnimationCurve', 'UnityEngine.Gradient', 'UnityEngine.RectOffset'):
            return '%s = r.nativo(%s);' % (dst, src)
        if n == 'UnityEngine.Color32':
            return '%s = %s;' % (dst, src)
        if t[1].es_interfaz or t[1].abstracto or (t[1].ns.startswith('System') and not self.integrado(t)):
            return None
        if not (t[1].flags & 0x2000 or self.integrado(t)) or prof > 7 or self.deriva(t, 'System.Delegate'):
            return None
        f = 'cop' + self.deserializa(t)[3:]
        if t[1].es_valor:
            return '%s(&%s, &%s, r);' % (f, dst, src)
        c = [m for m in t[1].metodos if m.nombre == '.ctor' and not t[1].asm.firma(m).pars]
        return '{ Obj *x = nuevo(&%s); %s if (%s) %s(x, %s, r); %s = x; }' % (self.cl(t), '%s(x);' % self.usa(t, c[0], ()) if c else '', src, f, src, dst)

    def datos_sueltos(self, t):
        for d in t[1].asm.tipos[1:]:
            if not d.ngen and not d.abstracto and cil.simple(d) not in self.des and self.deriva(cil.simple(d), t[1].completo):
                self.prepara_guion(cil.simple(d))

    def metodo_nombrado(self, t, nombre):
        """Metodo que se busca por su nombre en marcha: eventos guardados en los datos, Invoke('...')."""
        x = t
        while x:
            h = [m for m in self.d(x).metodos if m.nombre == nombre and not m.estatico and not m.ngen and len(self.d(x).asm.firma(m).pars) <= 1]
            if h:
                break
            x = self.padre(x)
        else:
            return False
        for m in h:
            if (x, m) in self.nombrados:
                continue
            i = len(self.nombrados)
            self.nombrados[(x, m)] = None
            self.cl(x)
            a, al = '', ''
            if m.pars:
                p = sustituye(m.pars[0], self.args(x), ())
                c = self.ct(p)
                a = ', ' + c
                if self.esval(p):
                    self.cl(p)
                    al = ', a ? *(%s *)caja(a) : %s()' % (c, c)
                else:
                    al = ', a'
            r = self.ct(sustituye(m.ret, self.args(x), ()))
            if m.virtual and not m.flags & 0x20:
                self.vllama(x, m)
                f = 'nn(o)->k->vt[%d]' % self.ranura(x, m)
            else:
                f = '(void *)' + self.usa(x, m, ())
            self.nombrados[(x, m)] = ('static void H_%d(Obj *o, Obj *a) { (void)a; ((%s (*)(Obj *%s))%s)(o%s); }' % (i, r, a, f, al),
                                      '{&K_%s, "%s", %d, H_%d}' % (self.nt(x), nombre, len(m.pars), i))
        return True

    def campos_json(self, t):
        """Tabla de campos para JsonUtility, con el mismo criterio que la serializacion de Unity."""
        if t in self.json:
            return
        self.json[t] = None
        cad, x, L, sub = [], t, [], []
        while x and self.d(x).completo not in ('System.Object', 'System.ValueType', 'UnityEngine.MonoBehaviour', 'UnityEngine.ScriptableObject'):
            cad.insert(0, x)
            x = self.padre(x)
        self.cl(t)
        pre = 'V_' if self.d(t).es_valor else 'O_'

        def tipo(ft):
            if self.esenum(ft):
                ft = self.base_enum(ft[1])
            if ft[0] == 'v':
                return {'bool': 1, 'u1': 1, 'i4': 2, 'u4': 2, 'i8': 3, 'u8': 3, 'r4': 4, 'r8': 5, 'string': 6}.get(ft[1]), '0'
            if ft[0] == 'c' and ft[1].flags & 0x2000 and not self.deriva(ft, 'UnityEngine.Object') and not ft[1].abstracto and not ft[1].ns.startswith('System'):
                self.campos_json(ft)
                if not ft[1].es_valor:
                    self.instancia(ft)
                    for m in ft[1].metodos:
                        if m.nombre == '.ctor' and not ft[1].asm.firma(m).pars:
                            self.usa(ft, m, ())
                return 8 if ft[1].es_valor else 7, '&' + self.cl(ft)
            return None, '0'
        for x in cad:
            d = self.d(x)
            for c, ft, fn in self.campos(x):
                at = [a for a, _ in d.asm.atributos(4, c.fila)]
                if c.flags & 0xa0 or 'System.NonSerializedAttribute' in at or (c.flags & 7 != 6 and 'UnityEngine.SerializeField' not in at):
                    continue
                e = ft[1] if ft[0] == 'sz' else ft[2][0] if ft[0] == 'c' and ft[1].completo == 'System.Collections.Generic.List`1' else None
                if e:
                    k, kn = tipo(e)
                    if not k:
                        continue
                    self.instancia(('sz', e))
                    self.instancia(ft)
                    L.append('{"%s", offsetof(%s%s, %s), %d, %d, %s, &%s, &%s}' % (c.nombre, pre, self.nt(t), fn, 9 if ft[0] == 'sz' else 10, k, kn, self.cl(ft), self.cl(('sz', e))))
                else:
                    k, kn = tipo(ft)
                    if k:
                        L.append('{"%s", offsetof(%s%s, %s), %d, 0, %s, 0, 0}' % (c.nombre, pre, self.nt(t), fn, k, kn))
        self.json[t] = L

    def integrado(self, t):
        return t[0] == 'c' and t[1].asm.nombre == 'UnityEngine.CoreModule' and t[1].es_valor

    def deriva(self, t, completo):
        while t:
            d = self.d(t)
            if d and d.completo == completo:
                return True
            t = self.padre(t) if d else None
        return False

    def lee_ser(self, t, dst, prof):
        if self.esenum(t):
            t = self.base_enum(t[1])
        if t[0] == 'v':
            q = {'bool': 'u8a', 'char': 'u16a', 'i1': 'i8a', 'u1': 'u8a', 'i2': 'i16a', 'u2': 'u16a', 'i4': 'i32', 'u4': 'i32', 'i8': 'i64', 'u8': 'i64',
                 'r4': 'f32', 'r8': 'f64', 'string': 'cad'}.get(t[1])
            return '%s = r.%s();' % (dst, q) if q else None
        if t[0] == 'sz' or (t[0] == 'c' and t[1].completo == 'System.Collections.Generic.List`1'):
            if prof:
                return None
            e = t[1] if t[0] == 'sz' else t[2][0]
            peq = {'bool': 'u8', 'u1': 'u8', 'i1': 'i8', 'i2': 'i16', 'u2': 'u16', 'char': 'u16'}.get(e[1]) if e[0] == 'v' else None
            s = self.lee_ser(e, 'e[i]', 1)
            if not s:
                return None
            if peq:
                s = 'e[i] = r.%s();' % peq
            at = ('sz', e)
            self.instancia(at)
            s = 'int n = r.cuenta(); Arr *a = (Arr *)nuevo_arr(&%s, n); %s*e = (%s*)a->d(); for (int i = 0; i < n; i++) { %s }%s' % (
                self.cl(at), self.ct(e) + ' ', self.ct(e) + ' ', s, ' r.al();' if peq else '')
            if t[0] == 'sz':
                return '{ %s %s = a; }' % (s, dst)
            self.instancia(t)
            on = 'O_' + self.nt_struct(t)
            return '{ %s Obj *l = nuevo(&%s); ((%s *)l)->f__items = a; ((%s *)l)->f__size = n; %s = l; }' % (s, self.cl(t), on, on, dst)
        if t[0] != 'c':
            return None
        n = t[1].completo
        if self.deriva(t, 'UnityEngine.Object'):
            if self.deriva(t, 'UnityEngine.ScriptableObject'):
                self.datos_sueltos(t)
            return '%s = r.ref(&%s);' % (dst, self.cl(t))
        if n in ('UnityEngine.AnimationCurve', 'UnityEngine.Gradient', 'UnityEngine.RectOffset'):
            self.instancia(t)
            return '%s = r.%s(&%s);' % (dst, 'curva' if n.endswith('Curve') else 'margen' if n.endswith('Offset') else 'gradiente', self.cl(t))
        if n == 'UnityEngine.Color32':   # cuatro octetos seguidos
            return '{ int32_t q = r.i32(); memcpy(&%s, &q, 4); }' % dst
        if t[1].es_interfaz or t[1].abstracto or (t[1].ns.startswith('System') and not self.integrado(t)):
            return None
        if not (t[1].flags & 0x2000 or self.integrado(t)) or prof > 7:
            return None
        if self.deriva(t, 'System.Delegate'):
            return None
        f = self.deserializa(t)
        if t[1].es_valor:
            return '%s(&%s, r);' % (f, dst)
        self.instancia(t)
        c = [m for m in t[1].metodos if m.nombre == '.ctor' and not t[1].asm.firma(m).pars]
        return '{ Obj *x = nuevo(&%s); %s %s(x, r); %s = x; }' % (self.cl(t), '%s(x);' % self.usa(t, c[0], ()) if c else '', f, dst)

    # ---- salida ----
    def mensajes(self, t):
        r = []
        if not self.deriva(t, 'UnityEngine.MonoBehaviour') or self.d(t).abstracto:
            return r
        for i, nm in enumerate(MENSAJES):
            x = t
            while x:
                h = [m for m in self.d(x).metodos if m.nombre == nm and not m.estatico and not self.d(x).asm.firma(m).pars and not m.ngen]
                if h and not h[0].abstracto:
                    r.append((i, self.usa(x, h[0], ()), h[0].ret != ('v', 'void')))
                    break
                x = self.padre(x)
        return r

    def prepara_guion(self, t):
        self.instancia(t)
        self.mensajes(t)
        c = [m for m in self.d(t).metodos if m.nombre == '.ctor' and not self.d(t).asm.firma(m).pars]
        if c:
            self.usa(t, c[0], ())
        self.deserializa(t)

    def emite(self, sal, partes):
        os.makedirs(sal, exist_ok=True)
        guiones = [t for t in self.inst if self.deriva(t, 'UnityEngine.MonoBehaviour') or self.deriva(t, 'UnityEngine.ScriptableObject')]
        for t in list(self.clases):   # todo lo que un descriptor nombra debe existir
            if t[0] not in ('ptr', 'ref', 'fn') and not self.abierto(t):
                for i in self.itfs(t):
                    self.cl(i)
        thunks, K = [], []
        for t in list(self.clases):
            K.append(self.descriptor(t, thunks))
        self.corre()
        assert len(K) == len(self.clases), 'clases nuevas al emitir'
        H = ['#pragma once', '#include "rt/rt.h"']
        H += [self.structs[t][0] + ('\n#define HAY_%s 1' % self.nt(t) if self.structs[t][2] else '') for t in self.orden_vt]
        H += ['extern Clase K_%s;' % self.nt(t) for t in self.clases]
        for t, (L, refs) in self.estat.items():
            H.append('struct S_%s { %s }; extern S_%s E_%s;' % (self.nt(t), ' '.join(L) or 'char _;', self.nt(t), self.nt(t)))
        H += ['extern const uint8_t D_%d[];' % i for i in range(len(self.dat_l))]
        H += [v[1] + ';' for v in self.met.values()]
        for x, k in self.exporta:
            n = self.met[k][0]
            r, c = self.firma_c(k[0], k[1], k[2], '(*const x_%s)' % x)
            H.append('extern %s;' % c)
            self.puentes.append('extern %s = %s;' % (c, n))
        H += ['void %s(void *p, Des &r); void cop%s(void *p, void *q, Cop &r);' % (v[0], v[0][3:]) for v in self.des.values()]
        escribe(sal, 'tipos.h', '\n'.join(H) + '\n')
        fs = sorted((('CON_CAPTURA ' if v[0] in self.con_captura else '') + v[1] + '\n' + v[2] for v in self.met.values()), key=len, reverse=True)
        for f in os.listdir(sal):
            if re.fullmatch(r'codigo_\d+\.cpp', f) and int(f[7:-4]) >= partes:
                os.remove(os.path.join(sal, f))
        for i in range(partes):
            escribe(sal, 'codigo_%02d.cpp' % i, '#include "tipos.h"\n' + '\n'.join(fs[i::partes]) + '\n')
        G = ['#include "tipos.h"', '#include <cstddef>'] + thunks + [v[1] + '\n' + v[2] for v in self.des.values()]
        raices = []
        for t, (L, refs) in self.estat.items():
            n = self.nt(t)
            G.append('S_%s E_%s;' % (n, n))
            if refs:
                G.append('static const uint16_t SR_%s[] = {%s};' % (n, ', '.join('offsetof(S_%s, %s)' % (n, x) for x in refs)))
                raices.append('{&E_%s, SR_%s, %d}' % (n, n, len(refs)))
        G += K
        for i, b in enumerate(self.dat_l):
            G.append('alignas(8) const uint8_t D_%d[] = {%s};' % (i, ','.join(map(str, b))))
        lt, off = [], []
        for s in self.lit_l:
            off.append(len(lt))
            lt += [len(s) & 0xffff, len(s) >> 16] + list(s)
        G.append('extern const uint16_t lit_texto[]; extern const uint32_t lit_pos[]; extern const int lit_n, raices_n; extern const Raices raices[]; extern Clase *const clases_guion[], *const clases_todas[];\nconst uint16_t lit_texto[] = {%s};' % ','.join(map(str, lt or [0])))
        G.append('const uint32_t lit_pos[] = {%s}; Obj *lit_obj[%d]; const int lit_n = %d;' % (','.join(map(str, off or [0])), max(1, len(off)), len(off)))
        G.append('const Raices raices[] = {%s}; const int raices_n = %d;' % (', '.join(raices) or '{0,0,0}', len(raices)))
        G.append('Clase *const clases_guion[] = {%s 0};' % ' '.join('&K_%s,' % self.nt(t) for t in guiones))
        G.append('Clase *const clases_todas[] = {%s 0};' % ' '.join('&K_%s,' % self.nt(t) for t in self.clases))
        ex = []
        for e in EXCEPCIONES:
            t = self.T(e, 'mscorlib')
            ex.append('case %d: { Obj *o = nuevo(&K_%s); %s(o, m); return o; }' % (len(ex), self.nt(t), self.met[(t, self.ctor1(t), ())][0]))
        G.append('Obj *crea_exc(int c, Obj *m) { switch (c) { %s } return 0; }' % ' '.join(ex))
        G.append('#include <cstddef>')
        for t, L in self.json.items():
            if L:
                G.append('static const CampoSer JS_%s[] = {%s};' % (self.nt(t), ', '.join(L)))
        G.append('extern const ClaseSer json_clases[] = {%s {0, 0, 0}};' % ' '.join('{&K_%s, %s, %d},' % (self.nt(t), 'JS_' + self.nt(t) if L else '0', len(L)) for t, L in self.json.items()))
        G += [v[0] for v in self.nombrados.values()]
        G.append('extern const Nombrado nombrados[] = {%s {0, 0, 0, 0}};' % ' '.join(v[1] + ',' for v in self.nombrados.values()))
        G += self.puentes
        escribe(sal, 'datos.cpp', '\n'.join(G) + '\n')
        return guiones

    def ctor1(self, t):
        for m in self.d(t).metodos:
            if m.nombre == '.ctor' and self.d(t).asm.firma(m).pars == (CAD,):
                return m

    def entrada(self, r, thunks):
        """Puntero para una tabla de metodos; los de tipos de valor necesitan saltar la cabecera del objeto."""
        t, m = r[0], r[1]
        ma = r[2] if len(r) > 2 else ()
        if (t, m, ma) not in self.met:
            return '0'
        n = self.met[(t, m, ma)][0]
        if not self.d(t).es_valor:
            return '(void *)' + n
        z = 't' + n
        if z not in self._c:
            self._c[z] = 1
            rt, cab = self.firma_c(t, m, ma, z)
            thunks.append('static %s { return %s(%s); }' % (cab.replace('iptr a0', 'Obj *a0', 1), n, ', '.join(['(iptr)caja(a0)'] + ['a%d' % (i + 1) for i in range(len(m.pars))])))
        return '(void *)' + z

    def descriptor(self, t, thunks):
        n, d = self.nt(t), self.d(t) if t[0] not in ('ptr', 'ref', 'fn') and not self.abierto(t) else None
        if not d:
            return 'Clase K_%s = {"%s"};' % (n, texto(t))
        G, val = [], self.esval(t)
        ab = d.es_interfaz
        vt = it = refs = args = en = ms = '0'
        nvt = nit = nr = na = ne = nm = 0
        if t in self.inst and not ab:
            v = [self.entrada(x[1], thunks) for x in self.vtabla(t)]
            G.append('static void *const VT_%s[] = {%s};' % (n, ', '.join(v)))
            vt, nvt = 'VT_' + n, len(v)
        I = []
        for i, x in enumerate(self.itfs(t)):
            ran = '0'
            if t in self.inst and not ab:
                e = [self.impl_itf(t, x, m) for m in x[1].metodos]
                e = [self.entrada(y, thunks) if y else '0' for y in e]
                if any(y != '0' for y in e):
                    G.append('static void *const VI_%s_%d[] = {%s};' % (n, i, ', '.join(e)))
                    ran = 'VI_%s_%d' % (n, i)
            I.append('{&K_%s, %s}' % (self.nt(x), ran))
        if I:
            G.append('static const Itf IT_%s[] = {%s};' % (n, ', '.join(I)))
            it, nit = 'IT_' + n, len(I)
        prim = t[0] == 'v' and val or self.esenum(t)
        if t[0] in ('sz', 'md'):
            tam = '0'
        elif ab or t == ('v', 'void'):
            tam = '0'
        elif val:
            tam = 'sizeof(%s)' % self.ct(t)
        else:
            tam = 'sizeof(O_%s)' % n
        if not prim and not ab and t[0] not in ('sz', 'md'):
            r = self.refs_todas(t)
            if r:
                G.append('static const uint16_t RF_%s[] = {%s};' % (n, ', '.join('offsetof(%s_%s, %s)' % ('V' if val else 'O', n, x) for x in r)))
                refs, nr = 'RF_' + n, len(r)
        if self.args(t):
            G.append('static Clase *const AR_%s[] = {%s};' % (n, ', '.join('&K_' + self.nt(a) for a in self.args(t))))
            args, na = 'AR_' + n, len(self.args(t))
        if d.es_enum:
            ev = []
            for c in d.campos:
                if c.literal:
                    k, b = d.asm.consts[c.fila]
                    ev.append('{"%s", %dLL}' % (c.nombre, int.from_bytes(b, 'little', signed=k in (4, 6, 8, 10))))
            if ev:
                G.append('static const Valor EN_%s[] = {%s};' % (n, ', '.join(ev)))
                en, ne = 'EN_' + n, len(ev)
        M = self.mensajes(t) if t in self.inst else []
        if M:
            G.append('static const Mensaje MS_%s[] = {%s};' % (n, ', '.join('{%d, %d, (void *)%s}' % (i, e, f) for i, f, e in M)))
            ms, nm = 'MS_' + n, len(M)
        c = self.cctor(t) if t in self.estat else None
        c = self.met.get((t, c, ()), [0])[0] if c else 0
        k0 = [m for m in d.metodos if m.nombre == '.ctor' and (t, m, ()) in self.met and not m.pars] if not val else []
        fl = (1 if val else 0) | (2 if ab else 0) | (4 if d.es_enum else 0) | (8 if t[0] in ('sz', 'md') else 0) | (16 if d.abstracto else 0)
        p = self.padre(t)
        el = '&K_' + self.nt(t[1]) if t[0] in ('sz', 'md') else '&K_' + self.nt(self.base_enum(d)) if d.es_enum and self.cl(self.base_enum(d)) else '0'
        nom = d.nombre if t[0] not in ('sz', 'md') else texto(t).split('.')[-1]
        G.append('Clase K_%s = {"%s", "%s", %s, %s, %s, %d, %s, %d, %s, %d, %s, %d, "%s", %s, %d, %s, %d, %s, %d, (void (*)())%s, (void (*)(Obj *))%s, %s, %s, 0, 0};' % (
            n, nom, d.ns, '&K_' + self.nt(p) if p else '0', el, tam, fl, vt, nvt, it, nit, refs, nr, san(d.asm.nombre + d.completo) if self.args(t) else '', args, na, en, ne, ms, nm,
            c, self.met[(t, k0[0], ())][0] if k0 else 0, self.des[t][0] if t in self.des else '0', 'cop' + self.des[t][0][3:] if t in self.des else '0'))
        return '\n'.join(G)


def escribe(c, n, s):
    r = os.path.join(c, n)
    if os.path.isfile(r) and open(r, encoding='utf8').read() == s:
        return   # sin cambios: no se recompila
    with open(r, 'w', encoding='utf8', newline='\n') as f:
        f.write(s)


# ---- metodos que la biblioteca original resuelve por reflexion ----
def _nuevo(tr, t):
    tr.instancia(t)
    c = [m for m in tr.d(t).metodos if m.nombre == '.ctor' and not tr.d(t).asm.firma(m).pars][0]
    return 'Obj *o = nuevo(&%s); %s(o); return o;' % (tr.cl(t), tr.usa(t, c, ()))


def _comparador(gen, obj, itf):
    def f(tr, t, m, ma):
        a = t[2][0]
        si = any(i[0] == 'c' and i[1].completo == itf and i[2] == (a,) for i in tr.itfs(a)) if a[0] in 'cv' else False
        return _nuevo(tr, tr.T('System.Collections.Generic.' + (gen if si else obj), 'mscorlib', (a,)))
    return f


def _crea(tr, t, m, ma):
    if not ma:
        return None
    if tr.esval(ma[0]):
        return '%s x; memset(&x, 0, sizeof x); return x;' % tr.ct(ma[0])
    return _nuevo(tr, ma[0])


def _getgen(tr, t, m, ma):
    c = tr.ct(ma[0])
    return '*(%s*)a2 = ((%s*)((Arr *)a0)->d())[a1];' % (c + ' ', c + ' ')


def _setgen(tr, t, m, ma):
    c = tr.ct(ma[0])
    return '((%s*)((Arr *)a0)->d())[a1] = *(%s*)a2;' % (c + ' ', c + ' ')


def _orden(tr, t, m, ma):
    a = t[2]
    return _nuevo(tr, ('c', t[1], a))


def _elige(tr, t, m, ma):   # Enumerable.Select usa un metodo virtual generico; el iterador general da lo mismo
    if m.pars[1][1].completo != 'System.Func`2':
        return None
    i = tr.T('System.Linq.Enumerable/SelectEnumerableIterator`2', 'System.Core', ma)
    tr.instancia(i)
    c = [q for q in tr.d(i).metodos if q.nombre == '.ctor'][0]
    tr.d(i).asm.firma(c)
    return 'nn(a0); nn(a1); Obj *o = nuevo(&%s); %s(o, a0, a1); return o;' % (tr.cl(i), tr.usa(i, c, ()))


INTRINSECAS = {
    'System.Linq.Enumerable::Select': _elige,
    'System.Collections.Generic.EqualityComparer`1::CreateComparer': _comparador('GenericEqualityComparer`1', 'ObjectEqualityComparer`1', 'System.IEquatable`1'),
    'System.Collections.Generic.Comparer`1::CreateComparer': _comparador('GenericComparer`1', 'ObjectComparer`1', 'System.IComparable`1'),
    'System.Collections.Generic.ArraySortHelper`1::CreateArraySortHelper': _orden,
    'System.Activator::CreateInstance': _crea,
    'System.Array::GetGenericValueImpl': _getgen, 'System.Array::SetGenericValueImpl': _setgen,
}

BIN = {'add': '+', 'sub': '-', 'mul': '*', 'and': '&', 'or': '|', 'xor': '^'}
IND = {'i1': 'int8_t', 'u1': 'uint8_t', 'i2': 'int16_t', 'u2': 'uint16_t', 'i4': 'int32_t', 'u4': 'uint32_t', 'i8': 'int64_t', 'i': 'iptr',
       'r4': 'float', 'r8': 'double', 'ref': 'Obj *', 'u8': 'uint64_t', 'u': 'iptr'}
KIND = {'i8': 'i8', 'i': 'p', 'u': 'p', 'r4': 'r4', 'r8': 'r8', 'ref': 'o', 'u8': 'i8'}
SUF = {'i4': 'i', 'i8': 'l', 'r4': 'f', 'r8': 'd', 'p': 'p', 'o': 'o'}
UNS = {'i4': 'uint32_t', 'i8': 'uint64_t', 'p': 'uptr'}


class Cuerpo:
    def __init__(self, tr, t, m, ma, ret):
        self.tr, self.t, self.m, self.ma, self.ret = tr, t, m, ma, ret
        self.asm = m.tipo.asm
        self.ta = tr.args(t)
        self.il, loc, self.eh = self.asm.cuerpo(m)
        self.loc = [self.s(x) for x in loc]
        self.pars = ([] if m.estatico else [('ref', t) if tr.d(t).es_valor else t]) + [self.s(p) for p in m.pars]
        self.vars, self.L, self.pila, self.vtn = {}, [], [], {}

    def s(self, t):
        return sustituye(t, self.ta, self.ma)

    # pila: lista de (clase, extra)
    def nom(self, i, k):
        if k not in SUF:
            j = self.vtn.setdefault(k, len(self.vtn))
            n = 's%dv%d' % (i, j)
        else:
            n = 's%d%s' % (i, SUF[k])
        self.vars[n] = CK.get(k, k)
        return n

    def mete(self, k, e, extra=None):
        self.pila.append((k, extra))
        self.L.append('%s = %s;' % (self.nom(len(self.pila) - 1, k), e))

    def saca(self):
        if not self.pila:
            raise NoSoportado('pila vacia')
        k, x = self.pila.pop()
        self.ult = x
        return self.nom(len(self.pila), k), k

    def saca_a(self, t):
        """Saca un valor convertido al tipo C++ de t."""
        n, k = self.saca()
        return self.conv(n, k, t)

    def conv(self, n, k, t):
        kt, c = self.tr.ks(t), self.tr.ct(t)
        if k == kt:
            return n if CK.get(k, k) == c else '(%s)%s' % (c, n)
        if k not in SUF or kt not in SUF:
            raise NoSoportado('conversion %s a %s' % (k, texto(t)))
        return '(%s)%s' % (c, n)

    def tipo(self, tok):
        return self.s(self.asm.tipo_token(tok))

    def metodo(self, tok):
        p, m, ma = self.asm.metodo_cod((tok >> 24, tok & 0xffffff))
        return self.s(p), m, tuple(self.s(x) for x in ma)

    def ini(self, t):
        """Constructor estatico antes de tocar campos estaticos."""
        c = self.tr.cctor(t)
        if c and not (t == self.t and (self.m.nombre == '.cctor' or not self.tr.d(t).flags & 0x100000)):
            self.tr.estatico(t)
            self.L.append('INI(%s);' % self.tr.cl(t))

    def texto(self):
        tr = self.tr
        ins = cil.instrucciones(self.il)
        por = {i[0]: n for n, i in enumerate(ins)}
        salt = set()
        for o, n, v, s in ins:
            if n == 'switch':
                salt |= set(v)
            elif n[0] == 'b' and n not in ('box', 'break') or n.startswith('leave'):
                salt.add(v)
        self.regiones(ins)
        ent = {}
        for r in self.reg:
            for cl in r['cl']:
                ent[cl[3]] = [('o', None)] if cl[0] in (0, 1) else []
                salt.add(cl[3])
            salt.add(r['a'])
        self.ent, muerto, self.cons, self.pref = ent, False, None, None
        ini = {r['a'] for r in self.reg}
        for o, n, v, s in ins:
            if o in salt:
                if o in ent:
                    self.pila = list(ent[o])
                elif muerto:
                    self.pila = []
                    ent[o] = []
                else:
                    ent[o] = list(self.pila)
                self.L.append('L%x:;' % o)
                for i, r in enumerate(self.reg):   # de fuera hacia dentro
                    if r['a'] == o:
                        self.L.append('MARCO(%d); if (SJ(x%d.jb)) goto D%d;' % (r['i'], r['i'], r['i']))
                if o in ini:
                    self.L.append('LI%x:;' % o)
                muerto = False
            elif muerto:
                continue   # codigo inalcanzable
            self.o = o
            muerto = self.ins(n, v, s)
        for r in self.reg:
            self.cola_region(r)
        cab = []
        if not (self.m.nombre == '.cctor') and tr.cctor(self.t) and not tr.d(self.t).flags & 0x100000 and (self.m.estatico or self.m.nombre == '.ctor'):
            tr.estatico(self.t)
            cab.append('INI(%s);' % tr.cl(self.t))
        dec = collections.defaultdict(list)
        for n, c in self.vars.items():
            dec[c].append(n)
        d = [('%s %s;' % (c.rstrip(' *'), ', '.join(('*' if c.endswith('*') else '') + x for x in ns))) for c, ns in dec.items()]
        for i, t in enumerate(self.loc):
            c = tr.ct(t)
            d.append('%s%sl%d; memset(&l%d, 0, sizeof l%d);' % (c, '' if c.endswith('*') else ' ', i, i, i) if c.startswith('V_') else '%s%sl%d = 0;' % (c, '' if c.endswith('*') else ' ', i))
        for r in self.reg:
            d.append('Marco x%d; Obj *ex%d = 0; int fr%d = 0;' % (r['i'], r['i'], r['i']))
        return '{ %s\n%s\n}' % (' '.join(d + cab), '\n'.join(self.L))

    # ---- excepciones ----
    def regiones(self, ins):
        g = {}
        for c in self.eh:
            g.setdefault((c[1], c[2], c[0] in (2, 4) and c[3]), []).append(c)
        rs = [{'a': k[0], 'b': k[0] + k[1], 'cl': v, 'sal': []} for k, v in g.items()]
        rs.sort(key=lambda r: (r['a'], -r['b']))
        # con el mismo tramo, el orden original pone primero lo interior
        orden = {id(r): min(self.eh.index(c) for c in r['cl']) for r in rs}
        rs.sort(key=lambda r: (r['a'], -r['b'], -orden[id(r)]))
        for i, r in enumerate(rs):
            r['i'] = i
        self.reg = rs
        if any(c[0] == 1 for c in self.eh):
            raise NoSoportado('filtro de excepcion')

    def dentro(self, r, o):
        return r['a'] <= o < r['b']

    def etiqueta(self, dst):
        """Salto normal: si vuelve al inicio de su propia region no la reabre."""
        for r in self.reg:
            if r['a'] == dst and self.dentro(r, self.o):
                return 'LI%x' % dst
        return 'L%x' % dst

    def sal(self, dst):
        cr = [r for r in self.reg if self.dentro(r, self.o) and not self.dentro(r, dst)][::-1]
        fin = [r for r in cr if r['cl'][0][0] == 2]
        ult = cr[-1]['i'] if cr else None
        pasos = [('cima_exc = x%d.prev; ' % ult if ult is not None else '') + 'goto %s;' % self.etiqueta(dst)]
        for r in fin[::-1]:
            r['sal'].append(pasos[0])
            pasos[0] = 'cima_exc = x%d.prev; fr%d = %d; goto L%x;' % (r['i'], r['i'], len(r['sal']), r['cl'][0][3])
        self.L.append(pasos[0])

    def cola_region(self, r):
        i = r['i']
        self.L.append('D%d: ex%d = exc_act; cima_exc = x%d.prev;' % (i, i, i))
        if r['cl'][0][0] in (2, 4):
            self.L.append('fr%d = 0; goto L%x;' % (i, r['cl'][0][3]))
            self.L.append('EF%d: switch (fr%d) { case 0: relanza(ex%d); %s }' % (i, i, i, ' '.join('case %d: %s' % (j + 1, s) for j, s in enumerate(r['sal']))))
        else:
            for c in r['cl']:
                t = self.tipo(c[5])
                self.L.append('if (es(ex%d, &%s)) { %s = ex%d; goto L%x; }' % (i, self.tr.cl(t), self.nom(0, 'o'), i, c[3]))
            self.L.append('relanza(ex%d);' % i)

    def salta(self, dst, cond=None):
        if dst not in self.ent:
            self.ent[dst] = list(self.pila)
        self.L.append(('if (%s) ' % cond if cond else '') + 'goto %s;' % self.etiqueta(dst))

    # ---- llamadas ----
    def llama(self, tok, virt):
        tr = self.tr
        t, m, ma = self.metodo(tok)
        if isinstance(m, tuple):
            return self.met_matriz(t, m)
        m = tr.original(t, m, self.m)
        cons, self.cons = self.cons, None
        if t[0] == 'c' and t[1].completo == 'UnityEngine.MonoBehaviour' and m.nombre in ('Invoke', 'InvokeRepeating'):
            for _, n, v, _ in cil.instrucciones(self.il):
                if n == 'ldstr':
                    tr.metodo_nombrado(self.t, ''.join(map(chr, self.asm.cadena_us(v & 0xffffff))))
        pt = [self.s2(p, t, ma) for p in m.pars]
        ar = [self.saca_a(p) for p in pt[::-1]][::-1]
        ret = self.s2(m.ret, t, ma)
        d = tr.d(t)
        if m.estatico:
            return self.resultado(ret, '%s(%s)' % (tr.usa(t, m, ma), ', '.join(ar)))
        q, k = self.saca()
        if cons:
            if not tr.esval(cons):
                q, k = '*(Obj **)%s' % q, 'o'
            else:
                r = self.busca_en_valor(cons, t, m)
                if r:
                    return self.resultado(ret, '%s(%s)' % (tr.usa(r[0], r[1], ma), ', '.join([q] + ar)))
                q, k = self.caja(cons, '*(%s *)%s' % (tr.ct(cons), q)), 'o'
        if d.es_valor:
            return self.resultado(ret, '%s(%s)' % (tr.usa(t, m, ma), ', '.join([q] + ar)))
        if virt and m.virtual and not m.flags & 0x20 and not (d.completo in ('System.Type', 'System.Array', 'System.Delegate', 'System.MulticastDelegate') and tr.nativa(t, m, ma)) and not (d.flags & 0x100 and not d.es_interfaz):
            if m.ngen:
                raise NoSoportado('metodo virtual generico %s' % m)
            tr.vllama(t, m)
            i = tr.ranura(t, m)
            cr = tr.ct(ret)
            f = '(%s(*)(%s))' % (cr + ' ', ', '.join(['Obj *'] + [tr.ct(p) for p in pt]))
            z = self.nom(len(self.pila) + len(ar) + 1, 'o')
            self.L.append('%s = nn(%s);' % (z, q))
            tab = 'itf(%s->k, &%s)[%d]' % (z, tr.cl(t), i) if d.es_interfaz else '%s->k->vt[%d]' % (z, i)
            return self.resultado(ret, '(%s%s)(%s)' % (f, tab, ', '.join([z] + ar)))
        self.resultado(ret, '%s(%s)' % (tr.usa(t, m, ma), ', '.join(['nn(%s)' % q if virt else '(Obj *)' + q] + ar)))

    def s2(self, x, t, ma):
        return sustituye(x, self.tr.args(t), ma)

    def resultado(self, ret, e):
        if ret == ('v', 'void'):
            self.L.append(e + ';')
        else:
            self.mete(self.tr.ks(ret), e)

    def busca_en_valor(self, c, t, m):
        """Implementacion directa de m en el tipo de valor c, si la tiene."""
        tr = self.tr
        if tr.d(t).es_interfaz:
            r = tr.impl_itf(c, t, m)
            return r if r and tr.d(r[0]).es_valor else None
        if m.virtual:
            r = tr.vtabla(c)[tr.ranura(t, m)][1]
            return r if tr.d(r[0]).es_valor else None
        return (t, m) if tr.d(t).es_valor else None

    def caja(self, t, e):
        tr = self.tr
        if not tr.esval(t):
            return e
        if t[0] == 'c' and t[1].completo == 'System.Nullable`1':
            v = t[2][0]
            tr.instancia(v)
            self.vars.setdefault('cx_' + tr.nt(t), tr.ct(t))
            n = 'cx_' + tr.nt(t)
            self.L.append('%s = %s;' % (n, e))
            f = [c[2] for c in tr.campos(t)]
            hv, vl = [x for x in f if x.lower() == 'f_hasvalue'][0], [x for x in f if x.lower() == 'f_value'][0]
            return '(%s.%s ? en_caja(&%s, &%s.%s) : 0)' % (n, hv, tr.cl(v), n, vl)
        tr.instancia(t)
        c = tr.ct(t)
        j = 'bx%d' % len(self.vars)
        self.vars[j] = c
        self.L.append('%s = %s;' % (j, e))
        return 'en_caja(&%s, &%s)' % (tr.cl(t), j)

    def met_matriz(self, t, m):
        nom, ret, pars = m
        n = t[2] if t[0] == 'md' else 1
        c = self.tr.ct(t[1])
        v = self.saca_a(t[1]) if nom == 'Set' else None
        ix = [self.saca()[0] for _ in range(n)][::-1]
        a = self.saca()[0]
        e = '((%s *)indice_md(%s, (const int32_t[]){%s}, %d, sizeof(%s)))' % (c, a, ', '.join(ix), n, c)
        if nom == 'Set':
            self.L.append('*%s = %s;' % (e, v))
        elif nom == 'Get':
            self.mete(self.tr.ks(t[1]), '*' + e)
        elif nom == 'Address':
            self.mete('p', '(iptr)' + e)
        else:
            raise NoSoportado('matriz ' + nom)

    def nuevo(self, tok):
        tr = self.tr
        t, m, ma = self.metodo(tok)
        if isinstance(m, tuple):
            n = len(m[2])
            ix = [self.saca()[0] for _ in range(n)][::-1]
            tr.instancia(t)
            return self.mete('o', 'nuevo_md(&%s, (const int32_t[]){%s}, %d)' % (tr.cl(t), ', '.join('(int32_t)' + x for x in ix), n))
        d = tr.d(t)
        if tr.es_delegado(t):
            f, _ = self.saca()
            x = self.ult
            o, _ = self.saca()
            tr.instancia(t)
            est = '0'
            if x and x[1].estatico:
                inv = [q for q in d.metodos if q.nombre == 'Invoke'][0]
                d.asm.firma(inv)
                est = '1' if len(x[1].pars) == len(inv.pars) else '0'
            return self.mete('o', 'nuevo_deleg(&%s, %s, (void *)%s, %s)' % (tr.cl(t), o, f, est))
        if t == CAD:
            for c in d.metodos:
                if c.nombre == 'CreateString' and d.asm.firma(c).pars == m.pars:
                    ar = [self.saca_a(p) for p in m.pars[::-1]][::-1]
                    return self.mete('o', '%s(%s)' % (tr.usa(t, c, ()), ', '.join(['0'] + ar)))
            raise NoSoportado('new string')
        ar = [self.saca_a(self.s2(p, t, ma)) for p in m.pars[::-1]][::-1]
        f = tr.usa(t, m, ma)
        if d.es_valor:
            k = tr.ks(t)
            z = 'nv%d' % len(self.vars)
            self.vars[z] = tr.ct(t)
            self.L.append('memset(&%s, 0, sizeof %s); %s(%s);' % (z, z, f, ', '.join(['(iptr)&' + z] + ar)))
            return self.mete(k, z)
        tr.instancia(t)
        z = self.nom(len(self.pila) + len(ar) + 1, 'o')
        self.L.append('%s = nuevo(&%s); %s(%s);' % (z, tr.cl(t), f, ', '.join([z] + ar)))
        self.mete('o', z)

    # ---- instrucciones ----
    def lugar(self, tok, n, k):
        """Expresion de un campo de instancia a partir de un objeto, puntero o valor."""
        tr = self.tr
        t, c = self.asm.campo_token(tok)
        t = self.s(t)
        ft = sustituye(c.tipo.asm.tipo_campo(c), tr.args(t), ())
        fn = [x[2] for x in tr.campos(t) if x[0] is c][0]
        if tr.d(t).completo in FIJOS:
            raise NoSoportado('campo interno de ' + texto(t))
        tr.struct(t)
        if k == 'o':
            return ft, '((O_%s *)nn(%s))->%s' % (tr.nt(t), n, fn)
        if k == 'p':
            return ft, '((%s_%s *)%s)->%s' % ('V' if tr.d(t).es_valor else 'O', tr.nt(t), n, fn)
        return ft, ('%s.%s' % (n, fn) if t[0] != 'v' else n)

    def ins(self, n, v, sig):
        tr, L, mete, saca = self.tr, self.L, self.mete, self.saca
        b = n.split('.')
        o = b[0]
        if o == 'nop' or o in ('volatile', 'tail', 'readonly', 'unaligned', 'no', 'break'):
            return
        if o in ('ldarg', 'ldloc', 'ldarga', 'ldloca', 'starg', 'stloc'):
            i = v if v is not None else int(b[1])
            ar = 'arg' in o
            t = (self.pars if ar else self.loc)[i]
            x = ('a%d' if ar else 'l%d') % i
            if o[:2] == 'st':
                L.append('%s = %s;' % (x, self.saca_a(t)))
            elif o[-1] == 'a':
                mete('p', '(iptr)&' + x)
            else:
                mete(tr.ks(t), x)
        elif o == 'ldc':
            if b[1] == 'i4':
                v = v if v is not None else -1 if b[2] == 'm1' else int(b[2])
                mete('i4', str(v) if v != -2**31 else '(-2147483647 - 1)')
            elif b[1] == 'i8':
                mete('i8', '(int64_t)0x%xULL' % (v & (2**64 - 1)))
            elif b[1] == 'r4':
                mete('r4', 'f_bits(0x%xu)' % struct.unpack('<I', struct.pack('<f', v))[0])
            else:
                mete('r8', 'd_bits(0x%xULL)' % struct.unpack('<Q', struct.pack('<d', v))[0])
        elif o == 'ldnull':
            mete('o', '0')
        elif o == 'ldstr':
            mete('o', tr.literal(v, self.asm))
        elif o == 'dup':
            x, k = saca()
            e = self.ult
            self.pila.append((k, e))
            mete(k, x, e)
        elif o == 'pop':
            saca()
        elif o == 'ret':
            if self.ret == 'void':
                L.append('return;')
            else:
                L.append('return %s;' % self.saca_a(self.s(self.m.ret)))
            return True
        elif o == 'br':
            self.salta(v)
            return True
        elif o in ('brfalse', 'brtrue'):
            x, k = saca()
            self.salta(v, ('!' if o == 'brfalse' else '') + x)
        elif o in ('beq', 'bne', 'bge', 'bgt', 'ble', 'blt'):
            y, k2 = saca()
            x, k1 = saca()
            self.salta(v, self.comp({'beq': 'eq', 'bne': 'ne', 'bge': 'ge', 'bgt': 'gt', 'ble': 'le', 'blt': 'lt'}[o], x, k1, y, k2, 'un' in b))
        elif o in ('ceq', 'cgt', 'clt'):
            y, k2 = saca()
            x, k1 = saca()
            mete('i4', self.comp(o[1:], x, k1, y, k2, 'un' in b))
        elif o == 'switch':
            x, _ = saca()
            for i, d in enumerate(v):
                if d not in self.ent:
                    self.ent[d] = list(self.pila)
            L.append('switch ((uint32_t)%s) { %s }' % (x, ' '.join('case %d: goto %s;' % (i, self.etiqueta(d)) for i, d in enumerate(v))))
        elif o == 'leave':
            self.pila = []
            self.ent.setdefault(v, [])
            self.sal(v)
            return True
        elif o == 'endfinally':
            r = [r for r in self.reg if r['cl'][0][0] in (2, 4) and r['cl'][0][3] <= self.o < r['cl'][0][3] + r['cl'][0][4]]
            r = min(r, key=lambda r: r['cl'][0][4])
            L.append('goto EF%d;' % r['i'])
            return True
        elif o == 'throw':
            L.append('lanza_obj(%s);' % saca()[0])
            return True
        elif o == 'rethrow':
            r = [(c[4], r) for r in self.reg for c in r['cl'] if c[0] == 0 and c[3] <= self.o < c[3] + c[4]]
            L.append('relanza(ex%d);' % min(r, key=lambda x: x[0])[1]['i'])
            return True
        elif o in ('add', 'sub', 'mul', 'div', 'rem', 'and', 'or', 'xor'):
            y, k2 = saca()
            x, k1 = saca()
            k = k1 if k1 == k2 else 'r8' if 'r8' in (k1, k2) else 'p' if 'p' in (k1, k2) else 'i8' if 'i8' in (k1, k2) and 'r4' not in (k1, k2) else None
            if k is None or k == 'o' or k not in CK:
                raise NoSoportado('aritmetica %s %s' % (k1, k2))
            c = CK[k]
            if 'ovf' in b:
                c = UNS[k] if 'un' in b else c
                mete(k, 'ovf_%s<%s>(%s, %s)' % (o, c, x, y))
            elif o in ('div', 'rem') and k in UNS:
                c = UNS[k] if 'un' in b else c
                mete(k, '%s_ent<%s>(%s, %s)' % (o, c, x, y))
            elif o == 'rem':
                mete(k, 'fmod%s(%s, %s)' % ('f' if k == 'r4' else '', x, y))
            elif o == 'div':
                mete(k, '%s / %s' % (x, y))
            elif k in UNS:
                mete(k, '(%s)((%s)%s %s (%s)%s)' % (c, UNS[k], x, BIN[o], UNS[k], y))
            else:
                mete(k, '%s %s %s' % (x, BIN[o], y))
        elif o in ('shl', 'shr'):
            y, _ = saca()
            x, k = saca()
            ms = 31 if k == 'i4' else 63 if k == 'i8' else '(sizeof(iptr) * 8 - 1)'
            c = UNS[k] if 'un' in b or o == 'shl' else CK[k]
            mete(k, '(%s)((%s)%s %s (%s & %s))' % (CK[k], c, x, '<<' if o == 'shl' else '>>', y, ms))
        elif o in ('neg', 'not'):
            x, k = saca()
            mete(k, '~' + x if o == 'not' else '-' + x if k in ('r4', 'r8') else '(%s)(0 - (%s)%s)' % (CK[k], UNS[k], x))
        elif o == 'conv':
            self.convierte(b[1:])
        elif o in ('call', 'callvirt'):
            self.llama(v, o == 'callvirt')
        elif o == 'constrained':
            self.cons = self.tipo(v)
        elif o == 'newobj':
            self.nuevo(v)
        elif o == 'ldftn':
            t, m, ma = self.metodo(v)
            f = tr.usa(t, m, ma)
            if tr.d(t).es_valor and not m.estatico:
                raise NoSoportado('delegado a metodo de valor')
            mete('p', '(iptr)&' + f, (t, m))
        elif o == 'ldvirtftn':
            x, _ = saca()
            t, m, ma = self.metodo(v)
            if m.virtual:
                tr.vllama(t, m)
                i = tr.ranura(t, m)
                mete('p', '(iptr)' + ('itf(nn(%s)->k, &%s)[%d]' % (x, tr.cl(t), i) if tr.d(t).es_interfaz else 'nn(%s)->k->vt[%d]' % (x, i)), (t, m))
            else:
                mete('p', '(iptr)&' + tr.usa(t, m, ma), (t, m))
        elif o in ('ldfld', 'ldflda', 'stfld'):
            x, c = self.asm.campo_token(v)
            if c.estatico:
                raise NoSoportado('campo estatico por instancia')
            if o == 'stfld':
                ft = sustituye(c.tipo.asm.tipo_campo(c), tr.args(self.s(x)), ())
                e = self.saca_a(ft)
            q, k = saca()
            ft, lu = self.lugar(v, q, k)
            if o == 'ldfld':
                mete(tr.ks(ft), lu)
            elif o == 'ldflda':
                mete('p', '(iptr)&' + lu)
            else:
                L.append('%s = %s;' % (lu, e))
        elif o in ('ldsfld', 'ldsflda', 'stsfld'):
            t, c = self.asm.campo_token(v)
            t = self.s(t)
            if c.fila in c.tipo.asm.rvas and o == 'ldsflda':
                return mete('p', '(iptr)D_%d' % tr.dato(c))
            ft = sustituye(c.tipo.asm.tipo_campo(c), tr.args(t), ())
            e = self.saca_a(ft) if o == 'stsfld' else None
            self.ini(t)
            lu = '%s.f_%s_%d' % (tr.estatico(t), san(c.nombre), c.fila)
            if o == 'stsfld':
                L.append('%s = %s;' % (lu, e))
            else:
                mete('p' if o[-1] == 'a' else tr.ks(ft), ('(iptr)&' if o[-1] == 'a' else '') + lu)
        elif o in ('ldind', 'stind'):
            e = saca() if o == 'stind' else None
            x, k = saca()
            c = IND[b[1]]
            if e:
                L.append('*(%s *)pp(%s) = (%s)%s;' % (c, x, c, e[0]))
            else:
                mete(KIND.get(b[1], 'i4'), '*(%s *)pp(%s)' % (c, x))
        elif o in ('ldobj', 'stobj', 'initobj', 'cpobj'):
            t = self.tipo(v)
            c = tr.ct(t)
            if o == 'cpobj':
                y, _ = saca()
                L.append('*(%s *)%s = *(%s *)%s;' % (c, saca()[0], c, y))
            elif o == 'stobj':
                e = self.saca_a(t)
                L.append('*(%s *)pp(%s) = %s;' % (c, saca()[0], e))
            elif o == 'initobj':
                L.append('memset((void *)%s, 0, sizeof(%s));' % (saca()[0], c))
            else:
                mete(tr.ks(t), '*(%s *)pp(%s)' % (c, saca()[0]))
        elif o in ('castclass', 'isinst'):
            t = self.tipo(v)
            x, _ = saca()
            if t[0] == 'c' and t[1].completo == 'System.Nullable`1':
                t = t[2][0]
            mete('o', '%s(%s, &%s)' % ('castea' if o == 'castclass' else 'si_es', x, tr.cl(t)))
        elif o == 'box':
            t = self.tipo(v)
            if tr.esval(t):
                e = self.saca_a(t)
                e = self.caja(t, e)
                mete('o', e)
        elif n == 'unbox.any':
            t = self.tipo(v)
            x, _ = saca()
            if not tr.esval(t):
                return mete('o', 'castea(%s, &%s)' % (x, tr.cl(t)))
            if t[0] == 'c' and t[1].completo == 'System.Nullable`1':
                f = [c[2] for c in tr.campos(t)]
                z = 'nu%d' % len(self.vars)
                self.vars[z] = tr.ct(t)
                L.append('memset(&%s, 0, sizeof %s); if (%s) { %s.%s = 1; %s.%s = *(%s *)saca_caja(%s, &%s); }' % (
                    z, z, x, z, f[0], z, f[1], tr.ct(t[2][0]), x, tr.cl(t[2][0])))
                return mete(tr.ks(t), z)
            mete(tr.ks(t), '*(%s *)saca_caja(%s, &%s)' % (tr.ct(t), x, tr.cl(t)))
        elif o == 'unbox':
            t = self.tipo(v)
            mete('p', '(iptr)saca_caja(%s, &%s)' % (saca()[0], tr.cl(t)))
        elif o == 'newarr':
            t = ('sz', self.tipo(v))
            tr.instancia(t)
            mete('o', 'nuevo_arr(&%s, %s)' % (tr.cl(t), saca()[0]))
        elif o == 'ldlen':
            mete('p', '((Arr *)nn(%s))->n' % saca()[0])
        elif o in ('ldelem', 'stelem', 'ldelema'):
            t = self.tipo(v) if v is not None else None
            c = tr.ct(t) if t else IND[b[1]]
            e = None
            if o == 'stelem':
                e = self.saca_a(t) if t else '(%s)%s' % (c, saca()[0])
            i, _ = saca()
            lu = 'elem<%s>(%s, %s)' % (c, saca()[0], i)
            if o == 'stelem':
                L.append('%s = %s;' % (lu, e))
            elif o == 'ldelema':
                mete('p', '(iptr)&' + lu)
            else:
                mete(tr.ks(t) if t else KIND.get(b[1], 'i4'), lu)
        elif o == 'ldtoken':
            h = {4: 'Field', 10: 'Field'}.get(v >> 24, 'Type')
            t = tr.T('System.Runtime%sHandle' % h, 'mscorlib')
            if h == 'Field':
                _, c = self.asm.campo_token(v)
                if c.fila not in c.tipo.asm.rvas:
                    raise NoSoportado('ldtoken de campo')
                e = 'D_%d' % tr.dato(c)
            else:
                x = self.tipo(v)
                if tr.deriva(x, 'UnityEngine.MonoBehaviour') and x[0] == 'c' and not x[1].abstracto and x[1].asm.nombre.startswith(('Assembly-CSharp', 'Unity.TextMeshPro', 'UnityEngine.UI')) and not tr.abierto(x):
                    tr.prepara_guion(x)   # typeof(Guion): se puede crear en marcha
                e = '&' + tr.cl(x)
            k = tr.ks(t)
            z = 'tk%d' % len(self.vars)
            self.vars[z] = tr.ct(t)
            L.append('%s.f_value = (iptr)%s;' % (z, e))
            mete(k, z)
        elif o == 'sizeof':
            mete('i4', '(int32_t)sizeof(%s)' % tr.ct(self.tipo(v)))
        elif o == 'localloc':
            x = saca()[0]
            mete('p', '(iptr)memset(__builtin_alloca(%s), 0, %s)' % (x, x))
        elif o in ('cpblk', 'initblk'):
            z, y, x = saca()[0], saca()[0], saca()[0]
            L.append('%s((void *)%s, %s%s, (uint32_t)%s);' % ('memcpy' if o == 'cpblk' else 'memset', x, '(void *)' if o == 'cpblk' else '', y, z))
        elif o == 'ckfinite':
            pass
        else:
            raise NoSoportado(n)

    def comp(self, c, x, k1, y, k2, un):
        op = {'eq': '==', 'ne': '!=', 'ge': '>=', 'gt': '>', 'le': '<=', 'lt': '<'}[c]
        if k1 in ('r4', 'r8'):
            if un and c not in ('eq', 'ne'):   # "o no comparable"
                return '!(%s %s %s)' % (x, {'>=': '<', '>': '<=', '<=': '>', '<': '>='}[op], y)
            return '%s %s %s' % (x, op, y)
        if k1 == 'o' or k2 == 'o':
            return '(iptr)%s %s (iptr)%s' % (x, op if c in ('eq', 'ne') else '!=' if un else op, y)
        if k1 != k2:
            k1 = 'p' if 'p' in (k1, k2) else 'i8'
            x, y = '(%s)%s' % (CK[k1], x), '(%s)%s' % (CK[k1], y)
        if un and c not in ('eq', 'ne'):
            return '(%s)%s %s (%s)%s' % (UNS[k1], x, op, UNS[k1], y)
        return '%s %s %s' % (x, op, y)

    def convierte(self, b):
        x, k = self.saca()
        ovf = b[0] == 'ovf'
        if ovf:
            b = b[1:]
        un, d = 'un' in b, b[0]
        if d == 'r':   # conv.r.un
            return self.mete('r8', '(double)(%s)%s' % (UNS[k], x))
        kt, c = KIND.get(d, 'i4'), IND[d]
        if d in ('r4', 'r8'):
            return self.mete(kt, '(%s)%s' % (c, x))
        if ovf:
            return self.mete(kt, 'ovf_conv<%s>(%s%s)' % (c if d != 'u' else 'uptr', '(%s)' % UNS[k] if un and k in UNS else '', x))
        if k in ('r4', 'r8'):   # como el procesador de PC: fuera de rango no satura
            f = 'f2l' if d in ('i8', 'i') else 'f2ul' if d in ('u8', 'u') else 'f2u' if d == 'u4' else 'f2i'
            return self.mete(kt, '(%s)%s(%s)' % (c, f, x))
        if k == 'o':
            return self.mete(kt, '(%s)(iptr)%s' % (c, x))
        if d in ('u8', 'u') and k == 'i4':
            x = '(uint32_t)' + x
        if d == 'u8' and k == 'p':
            x = '(uptr)' + x
        self.mete(kt, '(%s)%s' % (c, x))


def plano(tr, t):
    """Tipos que se pueden pasar como simples numeros en la prueba contra el original."""
    if t[0] == 'v':
        return t[1] in ('i4', 'r4', 'bool')
    return t[0] == 'c' and (t[1].es_enum and tr.base_enum(t[1]) == ('v', 'i4') or t[1].completo in ('UnityEngine.Vector2', 'UnityEngine.Vector3', 'UnityEngine.Color', 'UnityEngine.Quaternion'))


def puras(u, rt, asms):
    """Metodos estaticos de calculo puro: nada de lo que alcanzan toca el motor, archivos ni el sistema."""
    r = []
    for asm in asms:
        for d in u.carga(asm).tipos[1:]:
            if d.ngen or d.es_interfaz:
                continue
            for m in d.metodos:
                if not (m.estatico and m.rva and not m.ngen and m.nombre != '.cctor'):
                    continue
                d.asm.firma(m)
                tr = Traductor(u, rt)
                if not m.pars or not all(plano(tr, p) for p in m.pars + (m.ret,)):
                    continue
                tr.usa(cil.simple(d), m, ())
                try:
                    tr.corre()
                except Exception:
                    continue
                if not (tr.errores or tr.faltan or tr.cortadas) and all(n.startswith('n_System_Math_') for n in tr.nat_usadas):
                    r.append((cil.simple(d), m))
    return r


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('managed'); ap.add_argument('salida'); ap.add_argument('--rt', required=True)
    ap.add_argument('--clases', default=''); ap.add_argument('--todo', action='store_true')
    ap.add_argument('--nativos', default=''); ap.add_argument('--raices', default=''); ap.add_argument('--partes', type=int, default=8)
    ap.add_argument('--encima', default='', help='carpeta con librerias propias que mandan sobre las del juego')
    ap.add_argument('--datos', default=''); ap.add_argument('--escenas', default=''); ap.add_argument('--sin', default='', help='guiones que no se instancian')
    ap.add_argument('--exporta', default='', help='nombre=Tipo@libreria::Metodo: lo llama el motor')
    ap.add_argument('--json', default='')
    ap.add_argument('--nombres', default='', help='metodos del juego que se llaman por su nombre: sucesos de animacion, avisos')
    ap.add_argument('--pruebas', action='store_true', help='anade la comparacion de calculos con el codigo original')
    a = ap.parse_args()
    sys.setrecursionlimit(5000)
    t0 = time.time()
    tr = Traductor([a.encima, a.managed] if a.encima else a.managed, a.rt)
    for e in EXCEPCIONES:
        t = tr.T(e, 'mscorlib')
        tr.instancia(t)
        tr.usa(t, tr.ctor1(t), ())
    for n in ['System.String', 'System.RuntimeType', 'System.Object'] + [x for x in a.nativos.split(',') if x]:
        n, _, asm = n.partition('@')
        t = tr.T(n, asm or None)
        tr.instancia(t)
    for x in ('string', 'object', 'i4', 'char', 'r4', 'bool'):
        tr.instancia(('sz', ('v', x)))
    clases = [x.partition('@')[::2] for x in a.clases.split(',') if x]
    if a.escenas:
        clases += [k for k in escena.guiones(a.datos, a.escenas.split(',')) if not any(k[0] == s or s[-1:] == '*' and k[0].startswith(s[:-1]) for s in a.sin.split(','))]
    for c, asm in clases:
        try:
            tr.prepara_guion(tr.T(c, asm or None))
        except KeyError:
            print('sin libreria para el guion', c, asm)
    if a.escenas:
        for t, asm, m in sorted(escena.eventos(a.datos, a.escenas.split(','))):
            # Unity busca por el objeto real, no por el nombre guardado, que puede ser antiguo
            for c, q in clases:
                try:
                    tr.metodo_nombrado(tr.T(c, q or None), m)
                except KeyError:
                    pass
    for m in [x for x in a.nombres.split(',') if x]:
        for c, q in clases:
            if q.startswith('Assembly-CSharp'):
                tr.metodo_nombrado(tr.T(c, q), m)
    for x in [x for x in a.exporta.split(',') if x]:
        n, _, q = x.partition('=')
        t, _, m = q.partition('::')
        t, _, asm = t.partition('@')
        t = tr.T(t, asm or None)
        k = (t, [q for q in tr.d(t).metodos if q.nombre == m][0], ())
        tr.usa(*k)
        tr.exporta.append((n, k))
    for x in [x for x in a.json.split(',') if x]:
        tr.campos_json(tr.T(x))
    a.raices += ',System.Collections.IEnumerator::*'
    for r in [x for x in a.raices.split(',') if x]:   # Tipo::Metodo
        t, _, m = r.partition('::')
        t = tr.T(t)
        for q in tr.d(t).metodos:
            if q.nombre == m or m == '*':
                if not q.abstracto:
                    tr.usa(t, q, ())
                if q.virtual:
                    tr.vllama(t, q)
    propios, pr = 0, []
    if a.pruebas:
        pr = [(t, m, tr.usa(t, m, ())) for t, m in puras(tr.u, a.rt, ('Assembly-CSharp', 'Assembly-CSharp-firstpass'))]
    if a.todo:
        for asm in ('Assembly-CSharp', 'Assembly-CSharp-firstpass'):
            for d in tr.u.carga(asm).tipos[1:]:
                if d.ngen or d.es_interfaz:
                    continue
                t = cil.simple(d)
                if tr.deriva(t, 'UnityEngine.MonoBehaviour') and not d.abstracto:
                    tr.prepara_guion(t)
                for m in d.metodos:
                    if m.rva and not m.ngen:
                        propios += 1
                        tr.usa(t, m, ())
    tr.corre()
    if pr:
        P, F = [], []
        for i, (t, m, n) in enumerate(pr):
            L = []
            for j, p in enumerate(m.pars):
                c = tr.ct(p)
                L.append('%s p%d; memcpy(&p%d, a, sizeof p%d); a += (sizeof p%d + 3) / 4;' % (c, j, j, j, j))
            P.append('static int P_%d(const uint32_t *a, uint32_t *r) { %s %s x = %s(%s); r[0] = 0; memcpy(r, &x, sizeof x); return (sizeof x + 3) / 4; }' % (
                i, ' '.join(L), tr.ct(m.ret), n, ', '.join('p%d' % j for j in range(len(m.pars)))))
            F.append('{"%s", 0x%x, "%s", P_%d}' % (t[1].asm.nombre, 0x6000000 | m.fila, texto(t) + '::' + m.nombre, i))
        tr.puentes += P + ['struct Prueba { const char *asm_; uint32_t ficha; const char *nombre; int (*f)(const uint32_t *, uint32_t *); };',
                           'extern const Prueba pruebas[] = {%s, {0, 0, 0, 0}};' % ', '.join(F)]
        os.makedirs(a.salida, exist_ok=True)
        escribe(a.salida, 'pruebas.txt', ''.join('%s %d %s\n' % (t[1].asm.nombre, 0x6000000 | m.fila, texto(t) + '::' + m.nombre) for t, m, _ in pr))
    g = tr.emite(a.salida, a.partes)
    ju = {k for k in tr.met if k[1].tipo.asm.nombre.startswith('Assembly-CSharp')}
    print('traducidos %d metodos (%d del juego), %d clases, %d guiones, %d textos; %.1f s' % (len(tr.met), len(ju), len(tr.clases), len(g), len(tr.lit_l), time.time() - t0))
    print('no soportados: %d | sin funcion nativa: %d | biblioteca cortada: %d' % (len(tr.errores), len(tr.faltan), len(tr.cortadas)))
    with open(os.path.join(a.salida, 'informe.txt'), 'w', encoding='utf8') as f:
        for tit, x in (('NO SOPORTADOS', tr.errores), ('SIN FUNCION NATIVA', tr.faltan), ('CORTADAS', tr.cortadas)):
            f.write('== %s\n' % tit + '\n'.join('%s  %s' % (k, x[k] if tit[0] == 'N' else '') for k in sorted(x)) + '\n')


if __name__ == '__main__':
    main()
