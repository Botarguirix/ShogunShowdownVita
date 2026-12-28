#include "vm/cil.h"

#include <algorithm>
#include <cstdio>

#include "unity/archivo.h"

void anota(const char *f, ...);
namespace vm {
std::vector<std::string> carpetas; std::string fallo;
void falla(const std::string &q) { if (fallo.empty()) fallo = q; }
static uint16_t u16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static uint32_t u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
uint32_t num(const uint8_t *&p) {
    const uint32_t x = *p;
    if (x < 0x80) { p++; return x; }
    if (x < 0xc0) { p += 2; return (x & 0x3f) << 8 | p[-1]; }
    p += 4; return (x & 0x1f) << 24 | p[-3] << 16 | p[-2] << 8 | p[-1];
}
static const char *const kPrim[P_N] = {"Void", "Boolean", "Char", "SByte", "Byte", "Int16", "UInt16", "Int32", "UInt32", "Int64", "UInt64", "Single", "Double", "String", "TypedReference", "IntPtr", "UIntPtr", "Object"};
static const char *const kCorto[P_N] = {"void", "bool", "char", "i1", "u1", "i2", "u2", "i4", "u4", "i8", "u8", "r4", "r8", "string", "typedref", "i", "u", "object"};

// ---- tablas ----
// 2 y 4: entero; S cadena; G guid; B blob; t<n>: fila de la tabla n; c<n>: varias tablas posibles (kCod)
static const struct { int bits; std::vector<int> t; } kCod[] = {
    {2, {2, 1, 27}}, {2, {4, 8, 23}}, {5, {6, 4, 1, 2, 8, 9, 10, 0, 14, 23, 20, 17, 26, 27, 32, 35, 38, 39, 40, 42, 44, 43}}, {1, {4, 8}}, {2, {2, 6, 32}}, {3, {2, 1, 26, 6, 27}},
    {1, {20, 23}}, {1, {6, 10}}, {1, {4, 6}}, {2, {38, 35, 39}}, {3, {-1, -1, 6, 10, -1}}, {2, {0, 26, 35, 1}}, {1, {2, 6}}};
static const char *const kTab[45] = {"2 S G G G", "c11 S S", "4 S S c0 t4 t6", "t4", "2 S B", "t6", "4 2 2 S B t8", "t8", "2 2 S", "t2 c0", "c5 S B", "2 c1 B", "c2 c10 B", "c3 B", "2 c4 B", "2 4 t2",
    "4 t4", "B", "t2 t20", "t20", "2 S c0", "t2 t23", "t23", "2 S B", "2 t6 c6", "t2 c7 c7", "S", "B", "2 c8 S t26", "4 t4", "4 4", "4", "4 2 2 2 2 4 B S S", "4", "4 4 4", "2 2 2 2 4 B S S B", "4 t35",
    "4 4 4 t35", "4 S B", "4 4 S S c9", "4 4 S c9", "t2 t2", "2 2 c12 S", "c7 B", "t42 c0"};
uint32_t Asm::off(uint32_t r) const {
    for (size_t i = 0; i < secs.size(); i += 4) if (r >= secs[i + 1] && r < secs[i + 1] + std::max(secs[i], secs[i + 2])) return r - secs[i + 1] + secs[i + 3];
    falla("direccion fuera de " + nombre); return 0;
}
uint32_t Asm::v(int t, uint32_t f, int c) const {
    const Col &k = tab[t].c[c]; const uint8_t *p = &b[tab[t].base + (f - 1) * tab[t].fila + k.o];
    return k.tam == 4 ? u32(p) : u16(p);
}
std::pair<int, uint32_t> Asm::cod(int t, uint32_t f, int c) const { const uint32_t x = v(t, f, c); const auto &k = kCod[tab[t].c[c].cod]; return {k.t[x & ((1u << k.bits) - 1)], x >> k.bits}; }
const uint8_t *Asm::blob(uint32_t i, uint32_t *l) const { const uint8_t *p = blob0 + i; const uint32_t m = num(p); if (l) *l = m; return p; }
static uint32_t resumen(const char *s, uint32_t h = 2166136261u) { for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u; return h; }
static uint32_t resumenDe(const Def *d) {
    if (d->dentro) return resumen(d->nombre, resumen("/", resumenDe(d->dentro)));
    return *d->ns ? resumen(d->nombre, resumen(".", resumen(d->ns))) : resumen(d->nombre);
}
std::string Def::completo() const { return dentro ? dentro->completo() + "/" + nombre : *ns ? std::string(ns) + "." + nombre : nombre; }
bool Def::es(const char *c) const {
    if (dentro) return completo() == c;
    const size_t l = strlen(ns); if (!l) return !strcmp(c, nombre);
    return !strncmp(c, ns, l) && c[l] == '.' && !strcmp(c + l + 1, nombre);
}
bool Asm::abre(const std::string &ruta) {
    const int64_t t = tamArchivo(ruta);
    if (t < 1024 || !leeTrozo(ruta, 0, (size_t)t, b)) return false;
    const uint32_t pe = u32(&b[60]), ns = u16(&b[pe + 6]), on = u16(&b[pe + 20]), opt = pe + 24, dd = opt + (u16(&b[opt]) == 0x10b ? 96 : 112);
    for (uint32_t i = 0; i < ns; i++) for (int j = 0; j < 4; j++) secs.push_back(u32(&b[opt + on + 40 * i + 8 + 4 * j]));
    const uint32_t cli = off(u32(&b[dd + 14 * 8])), md = off(u32(&b[cli + 8])); uint32_t p = md + 16 + u32(&b[md + 12]);
    int nf = u16(&b[p + 2]); p += 4; uint32_t tb = 0; str0 = us0 = blob0 = &b[0];
    while (nf--) {
        const uint32_t o = md + u32(&b[p]); const char *q = (const char *)&b[p + 8];
        if (!strcmp(q, "#Strings")) str0 = &b[o]; else if (!strcmp(q, "#US")) us0 = &b[o]; else if (!strcmp(q, "#Blob")) blob0 = &b[o]; else if (!strcmp(q, "#~") || !strcmp(q, "#-")) tb = o;
        p += 8 + ((strlen(q) + 4) & ~3u);
    }
    const uint8_t hs = b[tb + 6]; const uint32_t v0 = u32(&b[tb + 8]), v1 = u32(&b[tb + 12]); p = tb + 24;
    for (int i = 0; i < 64; i++) if ((i < 32 ? v0 >> i : v1 >> (i - 32)) & 1) { n[i] = u32(&b[p]); p += 4; }
    for (int i = 0; i < 45; i++) {
        uint16_t o = 0;
        for (const char *q = kTab[i]; *q;) {
            Col c{o, 2, -1}; const char x = *q; int k = 0; const bool solo = q[1] == ' ' || !q[1];
            if (solo) { c.tam = x == '4' ? 4 : x == '2' ? 2 : x == 'S' ? (hs & 1 ? 4 : 2) : x == 'G' ? (hs & 2 ? 4 : 2) : hs & 4 ? 4 : 2; q++; }
            else {
                for (q++; *q >= '0' && *q <= '9'; q++) k = k * 10 + *q - '0';
                if (x == 't') c.tam = n[k] > 65535 ? 4 : 2;
                else { uint32_t m = 0; for (int z : kCod[k].t) if (z >= 0) m = std::max(m, n[z]); c.tam = m >= 1u << (16 - kCod[k].bits) ? 4 : 2; c.cod = (int8_t)k; }
            }
            tab[i].c.push_back(c); o += c.tam; if (*q == ' ') q++;
        }
        tab[i].base = p; tab[i].fila = o; p += o * n[i];
    }
    // tipos
    tipos.assign(n[2] + 1, nullptr); Def *ds = new Def[n[2]]();
    for (uint32_t i = 1; i <= n[2]; i++) { Def *d = tipos[i] = &ds[i - 1]; d->a = this; d->fila = i; d->flags = v(2, i, 0); d->nombre = s(2, i, 1); d->ns = s(2, i, 2); d->valor = -1; }
    for (uint32_t i = 1; i <= n[41]; i++) { Def *d = tipos[v(41, i, 0)]; d->dentro = tipos[v(41, i, 1)]; d->dentro->anidados.push_back(d); }
    genMet.assign(n[6] + 1, 0);
    for (uint32_t i = 1; i <= n[42]; i++) { auto c = cod(42, i, 2); if (c.first == 2) tipos[c.second]->ngen++; else genMet[c.second]++; }
    for (uint32_t i = 1; i <= n[15]; i++) { Def *d = tipos[v(15, i, 2)]; d->pack = (uint16_t)v(15, i, 0); d->tam = v(15, i, 1); }
    for (uint32_t i = 1; i <= n[9]; i++) secItf.push_back({v(9, i, 0), i});
    for (uint32_t i = 1; i <= n[25]; i++) secImpl.push_back({v(25, i, 0), i});
    for (uint32_t i = 1; i <= n[11]; i++) { auto c = cod(11, i, 1); if (c.first == 4) secConst.push_back({c.second, i}); }
    for (auto *l : {&secItf, &secImpl, &secConst}) std::sort(l->begin(), l->end());
    for (uint32_t i = 1; i <= n[29]; i++) rvas[v(29, i, 1)] = v(29, i, 0);
    for (uint32_t i = 1; i <= n[16]; i++) offsets[v(16, i, 1)] = v(16, i, 0);
    for (uint32_t i = 1; i <= n[39]; i++) { auto c = cod(39, i, 4); if (c.first == 35) exporta[*s(39, i, 3) ? std::string(s(39, i, 3)) + "." + s(39, i, 2) : s(39, i, 2)] = s(35, c.second, 6); }
    for (uint32_t i = 1; i <= n[2]; i++) porNombre.push_back({resumenDe(tipos[i]), tipos[i]});
    std::sort(porNombre.begin(), porNombre.end(), [](auto &x, auto &y) { return x.first != y.first ? x.first < y.first : x.second->fila < y.second->fila; });
    mRef.assign(n[1] + 1, nullptr);
    return true;
}
Def *Asm::busca(const char *c) const {
    const uint32_t h = resumen(c); Def *r = nullptr;
    for (auto it = std::lower_bound(porNombre.begin(), porNombre.end(), h, [](auto &x, uint32_t y) { return x.first < y; }); it != porNombre.end() && it->first == h; ++it) if (it->second->es(c)) r = it->second;
    return r;
}
static std::unordered_map<std::string, Asm *> asms;
size_t bytesLibrerias(std::string *l) { size_t n = 0; for (auto &a : asms) if (a.second) { n += a.second->b.size(); if (l) *l += a.first + " "; } return n; }
Asm *carga(const std::string &nom) {
    auto it = asms.find(nom); if (it != asms.end()) return it->second;
    Asm *&r = asms[nom]; r = nullptr;
    for (auto &c : carpetas) if (tamArchivo(c + "/" + nom + ".dll") > 0) { Asm *a = new Asm; a->nombre = nom; if (a->abre(c + "/" + nom + ".dll")) return asms[nom] = a; delete a; }
    return nullptr;
}
Def *def(const char *c, const char *as) {
    if (as && *as) { Asm *a = carga(as); return a ? a->busca(c) : nullptr; }
    for (const char *n : {"mscorlib", "System", "System.Core", "UnityEngine.CoreModule", "Assembly-CSharp", "Assembly-CSharp-firstpass"}) if (Asm *a = carga(n)) if (Def *d = a->busca(c)) return d;
    return nullptr;
}

// ---- tipos unicos ----
static std::unordered_multimap<size_t, T *> unicos;
static T *unico(T &&k) {
    size_t h = k.f * 31u + k.prim * 7u + k.n * 131u + (size_t)k.d * 17u + (size_t)k.e * 257u; for (T *x : k.a) h = h * 1000003u ^ (size_t)x;
    auto r = unicos.equal_range(h);
    for (auto i = r.first; i != r.second; ++i) { T *t = i->second; if (t->f == k.f && t->prim == k.prim && t->n == k.n && t->d == k.d && t->e == k.e && t->a == k.a) return t; }
    k.abierto = k.f == F_VAR || k.f == F_MVAR || (k.e && k.e->abierto); for (T *x : k.a) k.abierto |= x->abierto;
    T *t = new T(std::move(k)); unicos.insert({h, t}); return t;
}
T *prim(Prim p) { static T *l[P_N]; if (!l[p]) l[p] = unico({F_PRIM, p, false, 0, nullptr, nullptr, {}, nullptr}); return l[p]; }
T *hazClase(Def *d, const Ts &a) { return unico({F_CLASE, 0, false, 0, d, nullptr, a, nullptr}); }
T *hazDe(Forma f, T *e, int n) { return unico({f, 0, false, (uint16_t)n, nullptr, e, {}, nullptr}); }
T *hazVar(Forma f, int n) { return unico({f, 0, false, (uint16_t)n, nullptr, nullptr, {}, nullptr}); }
T *simple(Def *d) {
    if (!d->dentro && !strcmp(d->ns, "System") && d->a->nombre == "mscorlib") for (int i = 0; i < P_N; i++) if (!strcmp(kPrim[i], d->nombre)) return prim((Prim)i);
    Ts a; for (int i = 0; i < d->ngen; i++) a.push_back(hazVar(F_VAR, i));
    return hazClase(d, a);
}
Def *defDe(T *t) {
    static Def *l[P_N], *arr;
    if (t->f == F_CLASE) return t->d;
    if (t->f == F_PRIM) { if (!l[t->prim]) l[t->prim] = def((std::string("System.") + kPrim[t->prim]).c_str(), "mscorlib"); return l[t->prim]; }
    if (t->f == F_SZ || t->f == F_MD) { if (!arr) arr = def("System.Array", "mscorlib"); return arr; }
    return nullptr;
}
T *sustituye(T *t, const Ts &ta, const Ts &ma) {
    if (!t || !t->abierto) return t;
    if (t->f == F_VAR) return t->n < ta.size() ? ta[t->n] : t;
    if (t->f == F_MVAR) return t->n < ma.size() ? ma[t->n] : t;
    if (t->f == F_CLASE) { Ts a; a.reserve(t->a.size()); for (T *x : t->a) a.push_back(sustituye(x, ta, ma)); return hazClase(t->d, a); }
    return hazDe(t->f, sustituye(t->e, ta, ma), t->n);
}
std::string texto(T *t) {
    if (!t) return "?";
    switch (t->f) {
        case F_PRIM: return kCorto[t->prim];
        case F_CLASE: { std::string s = t->d->completo(); if (!t->a.empty()) { s += '<'; for (size_t i = 0; i < t->a.size(); i++) s += (i ? "," : "") + texto(t->a[i]); s += '>'; } return s; }
        case F_SZ: return texto(t->e) + "[]";
        case F_MD: return texto(t->e) + "[" + std::string(t->n - 1, ',') + "]";
        case F_PTR: return texto(t->e) + "*";
        case F_REF: return texto(t->e) + "&";
        case F_VAR: return "!" + std::to_string(t->n);
        case F_MVAR: return "!!" + std::to_string(t->n);
        default: return "fn";
    }
}
std::string nombreMet(Met *m) { return m->de->completo() + "::" + m->nombre; }

// ---- partes de un tipo ----
void Def::carga() {
    if (listo) return;
    listo = true;
    const bool u = fila == a->n[2]; const uint32_t c0 = a->v(2, fila, 4), c1 = u ? a->n[4] + 1 : a->v(2, fila + 1, 4), m0 = a->v(2, fila, 5), m1 = u ? a->n[6] + 1 : a->v(2, fila + 1, 5);
    cam.reserve(c1 - c0); met.reserve(m1 - m0);
    for (uint32_t j = c0; j < c1; j++) cam.push_back({this, a->s(4, j, 1), a->blob(a->v(4, j, 2)), j, (uint16_t)a->v(4, j, 0), nullptr});
    for (uint32_t j = m0; j < m1; j++) met.push_back({this, a->s(6, j, 3), a->blob(a->v(6, j, 4)), j, a->v(6, j, 0), (uint16_t)a->v(6, j, 1), (uint16_t)a->v(6, j, 2), a->genMet[j], false, false, nullptr, {}});
}
T *Def::padre() { if (!conPadre) { conPadre = true; if (a->v(2, fila, 3)) { auto c = a->cod(2, fila, 3); if (c.second) padre_ = a->tipo(c); } } return padre_; }
const Ts &Def::itfs() {
    if (!conItf) { conItf = true; for (auto i = std::lower_bound(a->secItf.begin(), a->secItf.end(), std::make_pair(fila, 0u)); i != a->secItf.end() && i->first == fila; ++i) itf_.push_back(a->tipo(a->cod(9, i->second, 1))); }
    return itf_;
}
const std::vector<Def::Impl> &Def::impls() {
    if (!conImpl) {
        conImpl = true;
        for (auto i = std::lower_bound(a->secImpl.begin(), a->secImpl.end(), std::make_pair(fila, 0u)); i != a->secImpl.end() && i->first == fila; ++i) {
            auto x = a->cod(25, i->second, 1), y = a->cod(25, i->second, 2);
            const RefMet p = a->metodo((uint32_t)x.first << 24 | x.second), q = a->metodo((uint32_t)y.first << 24 | y.second);
            if (p.m && q.m) impl_.push_back({p.t, p.m, q.t, q.m});
        }
    }
    return impl_;
}
bool Def::enumera() { T *p = padre(); return p && p->f == F_CLASE && p->d->es("System.Enum"); }
bool Def::esValor() { if (valor < 0) { T *p = padre(); valor = p && p->f == F_CLASE && (p->d->es("System.Enum") || (p->d->es("System.ValueType") && !es("System.Enum"))); } return valor; }
Met *Def::metodo(const char *q, int np) { carga(); for (auto &m : met) if (!strcmp(m.nombre, q)) { if (np >= 0) { firma(&m); if ((int)m.pars.size() != np) continue; } return &m; } return nullptr; }

// ---- firmas ----
T *Asm::sigTipo(const uint8_t *&p) {
    const uint8_t e = *p++;
    switch (e) {
        case 0x16: return prim(P_TREF);
        case 0x18: return prim(P_I);
        case 0x19: return prim(P_U);
        case 0x1c: return prim(P_OBJECT);
        case 0x1f: case 0x20: num(p); return sigTipo(p);
        case 0x45: case 0x41: return sigTipo(p);
        case 0x11: case 0x12: { const uint32_t v = num(p); static const int k[4] = {2, 1, 27, 27}; return tipo({k[v & 3], v >> 2}); }
        case 0x13: return hazVar(F_VAR, num(p));
        case 0x1e: return hazVar(F_MVAR, num(p));
        case 0x0f: return hazDe(F_PTR, sigTipo(p));
        case 0x10: return hazDe(F_REF, sigTipo(p));
        case 0x1d: return hazDe(F_SZ, sigTipo(p));
        case 0x14: { T *t = sigTipo(p); const int r = num(p); for (int j = 0; j < 2; j++) for (uint32_t k = num(p); k; k--) num(p); return hazDe(F_MD, t, r); }
        case 0x15: { T *t = sigTipo(p); Ts a; for (uint32_t k = num(p); k; k--) a.push_back(sigTipo(p)); return t->f == F_CLASE ? hazClase(t->d, a) : t; }
        case 0x1b: { int g; T *r; Ts a; const uint8_t cc = *p++; if (cc & 0x10) num(p); g = num(p); r = sigTipo(p); while (g--) a.push_back(sigTipo(p)); (void)r; return hazVar(F_FN, 0); }
    }
    if (e >= 1 && e <= 14) return prim((Prim)(e - 1));
    falla("firma desconocida"); return prim(P_OBJECT);
}
void Asm::sigMetodo(const uint8_t *p, int &ng, T *&ret, Ts &pars) {
    const uint8_t cc = *p++; ng = cc & 0x10 ? num(p) : 0; uint32_t k = num(p); ret = sigTipo(p); pars.clear(); while (k--) pars.push_back(sigTipo(p));
}
void firma(Met *m) { if (!m->firmado) { m->firmado = true; int g; m->de->a->sigMetodo(m->sig, g, m->ret, m->pars); } }
T *tipoCampo(Cam *c) { if (!c->t) { const uint8_t *p = c->sig + 1; c->t = c->de->a->sigTipo(p); } return c->t; }

// ---- referencias ----
Def *Asm::refTipo(uint32_t i) {
    if (mRef[i]) return mRef[i];
    auto amb = cod(1, i, 0); const char *nom = s(1, i, 1), *ns = s(1, i, 2);
    if (amb.first == 1) { Def *p = refTipo(amb.second); if (p) for (Def *x : p->anidados) if (!strcmp(x->nombre, nom)) return mRef[i] = x; falla(std::string("tipo ") + nom); return nullptr; }
    const std::string c = *ns ? std::string(ns) + "." + nom : nom;
    if (amb.first != 35) return mRef[i] = busca(c.c_str());
    std::string as = s(35, amb.second, 6);
    for (int k = 0; k < 8; k++) { Asm *a = carga(as); if (!a) break; if (Def *d = a->busca(c.c_str())) return mRef[i] = d; auto e = a->exporta.find(c); if (e == a->exporta.end()) break; as = e->second; }
    falla("tipo " + c + " en " + as); return nullptr;
}
T *Asm::tipo(std::pair<int, uint32_t> c) {
    if (c.first == 2) return simple(tipos[c.second]);
    if (c.first == 1) { Def *d = refTipo(c.second); return d ? simple(d) : prim(P_OBJECT); }
    const uint8_t *p = blob(v(27, c.second, 0)); return sigTipo(p);
}
static Met *metFila(Asm *a, uint32_t f) {  // el metodo de una fila: su tipo es el ultimo que empieza antes
    uint32_t lo = 1, hi = a->n[2]; while (lo < hi) { const uint32_t m = (lo + hi + 1) / 2; if (a->v(2, m, 5) <= f) lo = m; else hi = m - 1; }
    Def *d = a->tipos[lo]; d->carga(); return &d->met[f - d->met[0].fila];
}
static Cam *camFila(Asm *a, uint32_t f) {
    uint32_t lo = 1, hi = a->n[2]; while (lo < hi) { const uint32_t m = (lo + hi + 1) / 2; if (a->v(2, m, 4) <= f) lo = m; else hi = m - 1; }
    Def *d = a->tipos[lo]; d->carga(); return &d->cam[f - d->cam[0].fila];
}
const RefMet &Asm::metodo(uint32_t tk) {
    auto it = mMet.find(tk); if (it != mMet.end()) return it->second;
    const int t = tk >> 24; const uint32_t i = tk & 0xffffff; RefMet r;
    if (t == 43) {
        auto c = cod(43, i, 0); r = metodo((uint32_t)c.first << 24 | c.second); r.ma.clear();
        const uint8_t *p = blob(v(43, i, 1)) + 1; for (uint32_t k = num(p); k; k--) r.ma.push_back(sigTipo(p));
    } else if (t == 6) { r.m = metFila(this, i); firma(r.m); r.t = simple(r.m->de); }
    else {
        auto par = cod(10, i, 0); const char *nom = s(10, i, 1);
        if (par.first == 6) return mMet[tk] = metodo(6u << 24 | par.second);
        T *p = tipo(par); int ng; T *ret; Ts pars; sigMetodo(blob(v(10, i, 2)), ng, ret, pars);
        if (p->f == F_MD || p->f == F_SZ) { r.t = p; r.matriz = nom; r.ret = ret; r.pars = pars; return mMet[tk] = r; }
        for (T *q = p; q && !r.m;) {
            Def *d = defDe(q); if (!d) break;
            d->carga();
            for (auto &m : d->met) if (m.ngen == ng && !strcmp(m.nombre, nom)) { firma(&m); if (m.pars == pars && m.ret == ret) { r.t = q; r.m = &m; break; } }
            T *z = d->padre(); q = z ? sustituye(z, q->a, {}) : nullptr;
        }
        if (!r.m) falla("metodo " + texto(p) + "::" + nom);
    }
    return mMet[tk] = r;
}
const RefCam &Asm::campo(uint32_t tk) {
    auto it = mCam.find(tk); if (it != mCam.end()) return it->second;
    const uint32_t i = tk & 0xffffff; RefCam r;
    if (tk >> 24 == 4) { r.c = camFila(this, i); r.t = simple(r.c->de); }
    else {
        const char *nom = s(10, i, 1);
        for (T *q = tipo(cod(10, i, 0)); q && !r.c;) { Def *d = defDe(q); if (!d) break; d->carga(); for (auto &c : d->cam) if (!strcmp(c.nombre, nom)) { r.t = q; r.c = &c; break; } T *z = d->padre(); q = z ? sustituye(z, q->a, {}) : nullptr; }
        if (!r.c) falla(std::string("campo ") + nom);
    }
    return mCam[tk] = r;
}
const uint16_t *Asm::cadena(uint32_t tk, int &k) const { const uint8_t *p = us0 + (tk & 0xffffff); k = num(p) / 2; return (const uint16_t *)p; }
bool Asm::constante(uint32_t f, long long &r) const {
    auto i = std::lower_bound(secConst.begin(), secConst.end(), std::make_pair(f, 0u)); if (i == secConst.end() || i->first != f) return false;
    const int k = v(11, i->second, 0) & 255; uint32_t l; const uint8_t *p = blob(v(11, i->second, 2), &l); r = 0; if (l > 8) return false;
    memcpy(&r, p, l); if ((k == 4 || k == 6 || k == 8 || k == 10) && l < 8 && l) r = (long long)((unsigned long long)r << (64 - 8 * l)) >> (64 - 8 * l);
    return true;
}
bool Asm::atributo(int t, uint32_t fila, const char *c) {
    static const auto &k = kCod[2]; int q = -1; for (size_t i = 0; i < k.t.size(); i++) if (k.t[i] == t) q = (int)i;
    if (!conAtr) { conAtr = true; for (uint32_t i = 1; i <= n[12]; i++) secAtr.push_back({v(12, i, 0), i}); std::sort(secAtr.begin(), secAtr.end()); }
    const uint32_t x = fila << k.bits | (uint32_t)q;
    for (auto i = std::lower_bound(secAtr.begin(), secAtr.end(), std::make_pair(x, 0u)); i != secAtr.end() && i->first == x; ++i) {
        auto m = cod(12, i->second, 1);
        if (m.first == 6) { if (metFila(this, m.second)->de->es(c)) return true; continue; }
        auto p = cod(10, m.second, 0); std::string s2;
        if (p.first == 1) { const char *ns = s(1, p.second, 2); s2 = *ns ? std::string(ns) + "." + s(1, p.second, 1) : s(1, p.second, 1); } else if (p.first == 2) s2 = tipos[p.second]->completo();
        if (s2 == c) return true;
    }
    return false;
}

// ---- cuerpos ----
void Asm::cuerpo(Met *m, Cuerpo &c) {
    uint32_t p = off(m->rva);
    if ((b[p] & 3) == 2) { c.il = &b[p + 1]; c.n = b[p] >> 2; return; }
    const uint16_t fl = u16(&b[p]); c.n = u32(&b[p + 4]); const uint32_t lv = u32(&b[p + 8]); c.il = &b[p + 12];
    if (lv) { const uint8_t *q = blob(v(17, lv & 0xffffff, 0)) + 1; for (uint32_t k = num(q); k; k--) c.loc.push_back(sigTipo(q)); }
    if (fl & 8) for (uint32_t q = (p + 12 + c.n + 3) & ~3u;;) {
        const uint8_t k = b[q];
        if (k & 0x40) { const uint32_t z = (u32(&b[q]) >> 8) / 24; for (uint32_t i = 0; i < z; i++) { const uint8_t *e = &b[q + 4 + 24 * i]; c.eh.push_back({u32(e), u32(e + 4), u32(e + 8), u32(e + 12), u32(e + 16), u32(e + 20)}); } q += 4 + 24 * z; }
        else { const uint32_t z = b[q + 1] / 12; for (uint32_t i = 0; i < z; i++) { const uint8_t *e = &b[q + 4 + 12 * i]; c.eh.push_back({u16(e), u16(e + 2), e[4], u16(e + 5), e[7], u32(e + 8)}); } q += 4 + 12 * z; }
        if (!(k & 0x80)) break;
        q = (q + 3) & ~3u;
    }
}
static Arg argDe(int o) {
    if (o >= 0xfe00) { const int k = o & 255; return k == 6 || k == 7 || k == 0x15 || k == 0x16 || k == 0x1c ? A_FICHA : k >= 9 && k <= 14 ? A_U2 : k == 0x12 || k == 0x19 ? A_U1 : k <= 0x1e && k != 8 && k != 0x10 && k != 0x1b ? A_NADA : A_MAL; }
    if (o >= 0x0e && o <= 0x13) return A_U1;
    if (o == 0x1f) return A_I1;
    if (o == 0x20) return A_I4;
    if (o == 0x21) return A_I8;
    if (o == 0x22) return A_R4;
    if (o == 0x23) return A_R8;
    if (o >= 0x27 && o <= 0x29) return A_FICHA;
    if ((o >= 0x2b && o <= 0x37) || o == 0xde) return A_SALTO1;
    if ((o >= 0x38 && o <= 0x44) || o == 0xdd) return A_SALTO4;
    if (o == 0x45) return A_TABLA;
    if ((o >= 0x6f && o <= 0x75) || o == 0x79 || (o >= 0x7b && o <= 0x81) || o == 0x8c || o == 0x8d || o == 0x8f || (o >= 0xa3 && o <= 0xa5) || o == 0xc2 || o == 0xc6 || o == 0xd0) return A_FICHA;
    if (o == 0x24 || o == 0x77 || o == 0x78 || (o >= 0xa6 && o <= 0xb2) || (o >= 0xbb && o <= 0xc1) || o == 0xc4 || o == 0xc5 || (o >= 0xc7 && o <= 0xcf) || o > 0xe0) return A_MAL;
    return A_NADA;
}
bool instrucciones(const Cuerpo &c, std::vector<Inst> &r, std::vector<std::vector<uint32_t>> &tablas) {
    const uint8_t *il = c.il; r.reserve(c.n / 2);
    std::vector<size_t> pend;
    for (uint32_t p = 0; p < c.n;) {
        Inst i{}; i.pos = p; int o = il[p++]; if (o == 0xfe) o = 0xfe00 | il[p++];
        i.op = (uint16_t)o; const uint8_t *q = il + p;
        switch (argDe(o)) {
            case A_NADA: break;
            case A_U1: i.i = *q; p += 1; break;
            case A_U2: i.i = u16(q); p += 2; break;
            case A_I1: i.i = (int8_t)*q; p += 1; break;
            case A_I4: i.i = (int32_t)u32(q); p += 4; break;
            case A_I8: memcpy(&i.i, q, 8); p += 8; break;
            case A_R4: memcpy(&i.r4, q, 4); p += 4; break;
            case A_R8: memcpy(&i.r8, q, 8); p += 8; break;
            case A_FICHA: i.i = u32(q); p += 4; break;
            case A_SALTO1: p += 1; i.i = p + (int8_t)*q; break;
            case A_SALTO4: p += 4; i.i = p + (int32_t)u32(q); break;
            case A_TABLA: { const uint32_t k = u32(q); p += 4 + 4 * k; std::vector<uint32_t> t; for (uint32_t j = 0; j < k; j++) t.push_back(p + u32(q + 4 + 4 * j)); i.i = (int64_t)tablas.size(); tablas.push_back(std::move(t)); pend.push_back(r.size()); break; }
            default: falla("instruccion desconocida"); return false;
        }
        i.sig = p; r.push_back(i);
    }
    for (size_t k : pend) r[k].tabla = &tablas[r[k].i];
    return true;
}
}
