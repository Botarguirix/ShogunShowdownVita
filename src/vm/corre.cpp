// Ejecuta las operaciones preparadas por compila.cpp.
#include <algorithm>
#include <chrono>
#include <map>
#ifdef _WIN32
#include <malloc.h>
#else
#include <alloca.h>
#endif

#include <cstdio>

#include "vm/ops.h"
#include "vm/vm.h"

namespace vm {
union R { int32_t i; uint32_t u; int64_t l; uint64_t ul; float f; double d; void *p; char *c; Obj *o; iptr ip; };
static constexpr size_t kCasillas = 96 * 1024;   // 768 KiB para todas las funciones a medias
static uint64_t pilaVM[kCasillas + 4096]; static uint64_t *tope = pilaVM;
uint64_t *entra() { return tope; }
void sale(uint64_t *p) { tope = p; }

static __attribute__((noinline)) int64_t conDesborde(uint32_t q, R x, R y) {
    if (q & 8) { switch (q & 7) { case 0: return ovf_add<int64_t>(x.l, y.l); case 1: return ovf_sub<int64_t>(x.l, y.l); case 2: return ovf_mul<int64_t>(x.l, y.l); case 4: return (int64_t)ovf_add<uint64_t>(x.l, y.l); case 5: return (int64_t)ovf_sub<uint64_t>(x.l, y.l); default: return (int64_t)ovf_mul<uint64_t>(x.l, y.l); } }
    switch (q & 7) { case 0: return ovf_add<int32_t>(x.i, y.i); case 1: return ovf_sub<int32_t>(x.i, y.i); case 2: return ovf_mul<int32_t>(x.i, y.i); case 4: return ovf_add<uint32_t>(x.i, y.i); case 5: return ovf_sub<uint32_t>(x.i, y.i); default: return ovf_mul<uint32_t>(x.i, y.i); }
}
template <class A> static int64_t cabe(int d, A v) {
    switch (d) { case 0: return ovf_conv<int8_t>(v); case 1: return ovf_conv<uint8_t>(v); case 2: return ovf_conv<int16_t>(v); case 3: return ovf_conv<uint16_t>(v); case 4: return ovf_conv<int32_t>(v); case 5: return (int32_t)ovf_conv<uint32_t>(v); case 6: return ovf_conv<int64_t>(v); default: return (int64_t)ovf_conv<uint64_t>(v); }
}
static __attribute__((noinline)) int64_t convDesborde(uint32_t q, R x) {
    const int d = q & 15; const bool un = q & 64;
    switch (q >> 4 & 3) { case K_I4: return un ? cabe(d, x.u) : cabe(d, x.i); case K_I8: return un ? cabe(d, x.ul) : cabe(d, x.l); case K_R4: return cabe(d, x.f); default: return cabe(d, x.d); }
}
static Obj *cajaNul(const Nul *n, const char *v) { return v[n->hv] ? en_caja(n->k, v + n->v) : nullptr; }
static __attribute__((noinline)) void nulo() { lanza(E_NULO); }
static __attribute__((noinline)) void fuera() { lanza(E_INDICE); }
static __attribute__((noinline)) void llena() { anota("[RAM-bound] demasiadas llamadas dentro de otras"); lanza(E_OPERACION, "pila llena"); }
static uint32_t ejecuta(const Fun *f, R *F, uint32_t pc, uint32_t ini, uint32_t fin);

#ifdef VMPILA   // para buscar fallos: que funciones habia a medias
struct Medias { const Fun *f; Medias *prev; Marco *m; }; static Medias *medias;
struct Apunta { Medias m; Apunta(const Fun *f) : m{f, medias, cima_exc} { medias = &m; } ~Apunta() { medias = m.prev; } };
int diMedias(char *b, int n) {   // las de mas adentro primero; la llama otro hilo, solo para buscar parones
    int u = 0, k = 0; for (Medias *m = medias; m && k < 40 && u < n - 200; m = m->prev, k++) { const Fun *f = m->f; u += snprintf(b + u, n - u, "   %s::%s\n", f->t && f->t->f == F_CLASE ? f->t->d->nombre : "?", f->m->nombre); }
    return u;
}
void pilaDe(Obj *e) { printf("excepcion %s:", e ? e->k->nombre : "?"); int n = 0; for (Medias *m = medias; m && n < 14; m = m->prev, n++) printf(" < %s", (texto(m->f->t) + "::" + m->f->m->nombre).c_str()); puts(""); }
#endif
#ifdef VMPERF   // para buscar tirones: cuanto tarda cada funcion, con lo que llama, en un cuadro
struct Coste { double ms = 0, solo = 0; int n = 0; }; static std::map<const Fun *, Coste> costes;
static double ahoraMs() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static double dentroMs = 0;   // lo que han tardado las llamadas de la funcion en marcha
struct Mide { const Fun *f; double antes = dentroMs, t = ahoraMs(); Mide(const Fun *f) : f(f) { dentroMs = 0; } ~Mide() { const double d = ahoraMs() - t; Coste &c = costes[f]; c.ms += d; c.solo += d - dentroMs; c.n++; dentroMs = antes + d; } };
void costesDe(bool ver) {
    if (ver) { std::vector<std::pair<const Fun *, Coste>> v(costes.begin(), costes.end()); std::sort(v.begin(), v.end(), [](auto &a, auto &b) { return a.second.solo > b.second.solo; });
        for (size_t i = 0; i < v.size() && i < 45; i++) printf("  %7.2f ms, total %7.2f, %6d %s%s::%s\n", v[i].second.solo, v[i].second.ms, v[i].second.n, v[i].first->tipo == F_NAT ? "[motor] " : "", texto(v[i].first->t).c_str(), v[i].first->m->nombre); }
    costes.clear();
}
#endif
// Un tramo protegido: ejecuta el cuerpo y, si algo falla, el tramo que lo recoge. Devuelve donde seguir.
static __attribute__((noinline)) uint32_t tramo(const Fun *f, R *F, const Region2 *r) {
    Marco x; x.prev = cima_exc; cima_exc = &x;
#ifdef VMPILA
    Medias *const med = medias;
#endif
    if (SJ(x.jb)) {
#ifdef VMPILA
        medias = med;
#endif
        cima_exc = x.prev; Obj *e = exc_act;
        if (r->final) { F[r->guarda].o = e; ejecuta(f, F, r->cl[0].h, r->cl[0].h, r->cl[0].fin); relanza(F[r->guarda].o); }
        for (auto &c : r->cl) if (es(e, c.k)) { F[r->ex].o = F[r->guarda].o = e; return ejecuta(f, F, c.h, c.h, c.fin); }
        relanza(e);
    }
    const uint32_t t = ejecuta(f, F, r->ini, r->ini, r->fin);
    cima_exc = x.prev;
    if (r->final && !r->fallo) ejecuta(f, F, r->cl[0].h, r->cl[0].h, r->cl[0].fin);
    return t;
}
// Tablas (Dictionary) con enteros como clave y sin comparador propio: lo mismo que hace la biblioteca, en un paso. Lo poco comun va por el camino original.
#define DIC(x, t) (*(t *)(o + d.x))
static bool rapidaBusca(const Fun *f, R *F) {
    const Dicc &d = *f->dic; char *o = F[0].c; if (!o || DIC(compara, void *)) return false;
    const Arr *b = DIC(cubos, Arr *); const uint32_t k = F[1].u, h = k & 0x7fffffff; if (!b) { F[0].i = -1; return true; }
    const Arr *e = DIC(entradas, Arr *); const char *es = (const char *)e + Arr::kCab; int32_t i = ((const int32_t *)((const char *)b + Arr::kCab))[h % (uint32_t)b->n] - 1;
    while ((uint32_t)i < (uint32_t)e->n) { const char *q = es + (size_t)i * d.tam; if (*(const uint32_t *)(q + d.clave) == k) break; i = *(const int32_t *)(q + d.sig); }
    F[0].i = i; return true;
}
static bool rapidaMete(const Fun *f, R *F) {
    const Dicc &d = *f->dic; char *o = F[0].c; if (!o || DIC(compara, void *)) return false;
    Arr *b = DIC(cubos, Arr *), *e = DIC(entradas, Arr *); const uint32_t k = F[1].u, h = k & 0x7fffffff; const int32_t n = DIC(cuenta, int32_t); if (!b || !e || n >= e->n || DIC(libres, int32_t) > 0) return false;
    char *es = (char *)e + Arr::kCab; int32_t &c = ((int32_t *)((char *)b + Arr::kCab))[h % (uint32_t)b->n];
    for (int32_t i = c - 1; (uint32_t)i < (uint32_t)e->n;) { const char *q = es + (size_t)i * d.tam; if (*(const uint32_t *)(q + d.clave) == k) return false; i = *(const int32_t *)(q + d.sig); }   // ya estaba
    char *q = es + (size_t)n * d.tam; DIC(version, int32_t)++; DIC(cuenta, int32_t) = n + 1;
    *(int32_t *)(q + d.codigo) = (int32_t)h; *(int32_t *)(q + d.sig) = c - 1; *(uint32_t *)(q + d.clave) = k; memcpy(q + d.valor, F + 2, d.tv); c = n + 1; F[0].i = 1; return true;
}
static __attribute__((noinline)) void otra(Fun *f, R *F) {  // todo lo que no son operaciones ya preparadas
    for (;;) switch (f->tipo) {
        case F_SIN: prepara(f); break;
        case F_IL: if ((uint64_t *)F + f->marco > pilaVM + kCasillas) llena(); ejecuta(f, F, 0, 0, FIN); return;
        case F_SALTO: f = f->salto; break;
        case F_NAT: { R *p = F + f->nargs; for (Clase *k : f->extra) (p++)->p = k;
#ifdef VMPERF
            Mide mi(f);
#endif
            tope = (uint64_t *)p + 2; f->nat((uint64_t *)F); return; }
        case F_BUSCA: if (rapidaBusca(f, F)) return; f = f->salto; break;
        case F_METE: if (rapidaMete(f, F)) return; f = f->salto; break;
        case F_CEROS: if (f->nombre) sin_hacer(f->nombre->c_str()); memset(F, 0, f->nret * 8u); return;
        case F_CREA: { Obj *o = nuevo(instancia(f->x)); F[1].o = o; otra(f->salto, F + 1); F[0].o = o; return; }
        case F_ELIGE: { nn(F[0].o); nn(F[1].o); Obj *o = nuevo(instancia(f->x)); F[5] = F[1]; F[4] = F[0]; F[3].o = o; otra(f->salto, F + 3); F[0].o = o; return; }
        case F_GETGEN: { const uint32_t t = tamEn(f->x); memcpy(F[2].p, ((Arr *)nn(F[0].o))->d() + (size_t)F[1].i * t, t); return; }
        case F_SETGEN: { const uint32_t t = tamEn(f->x); memcpy(((Arr *)nn(F[0].o))->d() + (size_t)F[1].i * t, F[2].p, t); return; }
        case F_DELEG: {
            const uint32_t n = f->nargs; Deleg *d = (Deleg *)nn(F[0].o);
            if (d->lista) {
                Arr *l = (Arr *)d->lista; const uint32_t z = std::max<uint32_t>(n, f->nret) + 1;
                for (int i = 0; i < l->n - 1; i++) { memcpy(F + z, F, n * 8); F[z].o = l->o()[i]; otra(f, F + z); }
                d = (Deleg *)l->o()[l->n - 1];
            }
            Fun *g = (Fun *)d->f;
            if (d->est) memmove(F, F + 1, (n - 1) * 8); else F[0].p = g->desempaca ? caja(nn(d->obj)) : (void *)d->obj;
            f = g; break;
        }
    }
}
void corre(Fun *f, uint64_t *F) { otra(f, (R *)F); }

// Bucle principal. Cada operacion termina saltando directamente a la siguiente.
static uint32_t ejecuta(const Fun *f, R *F, uint32_t pc, uint32_t ini, uint32_t fin) {
#define X(n) &&L_##n,
    static const void *const T[] = {VM_OPS(X)};
#ifdef VMPILA
    Apunta ap(f);
#endif
#ifdef VMPERF
    Mide mi(f);
#endif
#undef X
    const Op *const B = f->ops, *p = B + pc; Fun *g; uint64_t *const mio = (uint64_t *)F + f->marco; tope = mio;   // lo que el motor llame ira por encima de esta funcion
#define SIG do { ++p; goto *T[p->o]; } while (0)
#define VA(n) do { p = B + (n); goto *T[p->o]; } while (0)
#define D F[p->d]
#define A F[p->a]
#define Y F[p->b]
#define OP(n, x) L_##n: { x; } SIG;
    goto *T[p->o];
    OP(NADA, ) OP(MOV32, D.u = A.u) OP(MOV64, D.ul = A.ul) OP(MOVV, memmove(&D, &A, p->m.u * 8)) OP(K32, D.u = p->m.u) OP(K64, D.l = p->m.l) OP(LEA, D.p = (char *)F + p->m.u) OP(ZERO, memset(&D, 0, p->m.u * 8))
#define ENT(T, s, u, S, U, mk) \
    OP(ADD##T, D.u = A.u + Y.u) OP(SUB##T, D.u = A.u - Y.u) OP(MUL##T, D.u = A.u * Y.u) OP(AND##T, D.u = A.u & Y.u) OP(OR##T, D.u = A.u | Y.u) OP(XOR##T, D.u = A.u ^ Y.u) \
    OP(SHL##T, D.u = A.u << (Y.i & mk)) OP(SHR##T, D.s = A.s >> (Y.i & mk)) OP(SHRU##T, D.u = A.u >> (Y.i & mk)) OP(DIV##T, D.s = div_ent<S>(A.s, Y.s)) OP(DIVU##T, D.u = div_ent<U>(A.u, Y.u)) \
    OP(REM##T, D.s = rem_ent<S>(A.s, Y.s)) OP(REMU##T, D.u = rem_ent<U>(A.u, Y.u)) OP(NEG##T, D.u = 0 - A.u) OP(NOT##T, D.u = ~A.u)
    ENT(4, i, u, int32_t, uint32_t, 31) OP(ADDI4, D.u = A.u + p->m.u)
#define ul_ ul
    ENT(8, l, ul, int64_t, uint64_t, 63) OP(ADDI8, D.ul = A.ul + (uint64_t)p->m.l)
    OP(MULI, D.u = A.u * p->m.u) OP(ANDI, D.u = A.u & p->m.u) OP(SHLI, D.u = A.u << p->m.u) OP(SHRI, D.i = A.i >> p->m.u)
#define DEC(T, x, r) OP(ADD##T, D.x = A.x + Y.x) OP(SUB##T, D.x = A.x - Y.x) OP(MUL##T, D.x = A.x * Y.x) OP(DIV##T, D.x = A.x / Y.x) OP(REM##T, D.x = r(A.x, Y.x)) OP(NEG##T, D.x = -A.x)
    DEC(F, f, fmodf) DEC(D, d, fmod)
#define SI(n, c) L_##n: if (c) VA(p->m.u); SIG;
#define SII(n, c) L_##n: if (c) VA(p->m.z.a); SIG;
#define CMP(T, a1, a2, a3, a4, a5, a6) OP(EQ##T, D.i = a1) OP(NE##T, D.i = a2) OP(LT##T, D.i = a3) OP(LE##T, D.i = a4) OP(LTU##T, D.i = a5) OP(LEU##T, D.i = a6) \
    SI(BEQ##T, a1) SI(BNE##T, a2) SI(BLT##T, a3) SI(BLE##T, a4) SI(BLTU##T, a5) SI(BLEU##T, a6)
    CMP(4, A.i == Y.i, A.i != Y.i, A.i < Y.i, A.i <= Y.i, A.u < Y.u, A.u <= Y.u) CMP(8, A.l == Y.l, A.l != Y.l, A.l < Y.l, A.l <= Y.l, A.ul < Y.ul, A.ul <= Y.ul)
    CMP(F, A.f == Y.f, A.f != Y.f, A.f < Y.f, A.f <= Y.f, !(A.f < Y.f), !(A.f <= Y.f)) CMP(D, A.d == Y.d, A.d != Y.d, A.d < Y.d, A.d <= Y.d, !(A.d < Y.d), !(A.d <= Y.d))
    SII(BEQI, A.u == p->m.z.b) SII(BNEI, A.u != p->m.z.b) SII(BLTI, A.i < (int32_t)p->m.z.b) SII(BLEI, A.i <= (int32_t)p->m.z.b) SII(BGTI, A.i > (int32_t)p->m.z.b) SII(BGEI, A.i >= (int32_t)p->m.z.b)
    SII(BLTUI, A.u < p->m.z.b) SII(BLEUI, A.u <= p->m.z.b) SII(BGTUI, A.u > p->m.z.b) SII(BGEUI, A.u >= p->m.z.b)
    SI(BT4, A.u) SI(BF4, !A.u) SI(BT8, A.ul) SI(BF8, !A.ul) L_BR: VA(p->m.u);
    L_SWITCH: { const uint32_t v = A.u, n = p->m.u; p += v < n ? v : n; } SIG;
    OP(C4I1, D.i = (int8_t)A.i) OP(C4U1, D.i = (uint8_t)A.i) OP(C4I2, D.i = (int16_t)A.i) OP(C4U2, D.i = (uint16_t)A.i) OP(C4I8, D.l = A.i) OP(C4U8, D.ul = A.u) OP(C4F, D.f = (float)A.i) OP(C4D, D.d = A.i) OP(C4UD, D.d = A.u)
    OP(C84, D.i = (int32_t)A.l) OP(C8F, D.f = (float)A.l) OP(C8D, D.d = (double)A.l) OP(C8UD, D.d = (double)A.ul) OP(CFD, D.d = A.f) OP(CDF, D.f = (float)A.d)
    OP(CF4, D.i = f2i(A.f)) OP(CFU4, D.u = f2u(A.f)) OP(CF8, D.l = f2l(A.f)) OP(CFU8, D.ul = f2ul(A.f)) OP(CD4, D.i = f2i(A.d)) OP(CDU4, D.u = f2u(A.d)) OP(CD8, D.l = f2l(A.d)) OP(CDU8, D.ul = f2ul(A.d))
    OP(OVFA, D.l = conDesborde(p->m.u, A, Y)) OP(OVFC, D.l = convDesborde(p->m.u, A))
#define NN(q) do { if (__builtin_expect(!(q), 0)) nulo(); } while (0)
#define PTR(t) *(t *)(A.c + p->m.z.a)
    // leer de una direccion / escribir en ella
#define LEE(n, x, t) L_##n: { NN(A.p); D.x = PTR(t); } SIG;
#define ESC(n, x, t) L_##n: { NN(A.p); PTR(t) = (t)Y.x; } SIG;
    LEE(LDU8, i, uint8_t) LEE(LDI8, i, int8_t) LEE(LDU16, i, uint16_t) LEE(LDI16, i, int16_t) LEE(LD32, u, uint32_t) LEE(LD64, ul, uint64_t) L_LDS: { NN(A.p); memmove(&D, A.c + p->m.z.a, p->m.z.b); } SIG;
    ESC(STU8, u, uint8_t) ESC(STI8, u, int8_t) ESC(STU16, u, uint16_t) ESC(STI16, u, int16_t) ESC(ST32, u, uint32_t) ESC(ST64, ul, uint64_t) L_STS: { NN(A.p); memmove(A.c + p->m.z.a, &Y, p->m.z.b); } SIG;
    // elementos de una lista
#define LISTA Arr *l = (Arr *)A.p; NN(l); const uint32_t i = Y.u; if (__builtin_expect(i >= (uint32_t)l->n, 0)) fuera(); char *e = (char *)l + Arr::kCab
#define EL(n, x, t) L_##n: { LISTA; D.x = ((t *)e)[i]; } SIG;
#define SE(n, x, t) L_##n: { LISTA; ((t *)e)[i] = (t)D.x; } SIG;
    EL(ELU8, i, uint8_t) EL(ELI8, i, int8_t) EL(ELU16, i, uint16_t) EL(ELI16, i, int16_t) EL(EL32, u, uint32_t) EL(EL64, ul, uint64_t) L_ELS: { LISTA; memcpy(&D, e + (size_t)i * p->m.u, p->m.u); } SIG;
    SE(SEU8, u, uint8_t) SE(SEI8, u, int8_t) SE(SEU16, u, uint16_t) SE(SEI16, u, int16_t) SE(SE32, u, uint32_t) SE(SE64, ul, uint64_t) L_SES: { LISTA; memcpy(e + (size_t)i * p->m.u, &D, p->m.u); } SIG;
    L_LEAE: { LISTA; D.p = e + (size_t)i * p->m.u; } SIG;
#define LG(n, x, t) L_##n: D.x = *(t *)p->m.p; SIG;
#define SG(n, x, t) L_##n: *(t *)p->m.p = (t)A.x; SIG;
    LG(LGU8, i, uint8_t) LG(LGI8, i, int8_t) LG(LGU16, i, uint16_t) LG(LGI16, i, int16_t) LG(LG32, u, uint32_t) LG(LG64, ul, uint64_t) OP(LGS, memcpy(&D, p->m.p, p->b))
    SG(SGU8, u, uint8_t) SG(SGI8, u, int8_t) SG(SGU16, u, uint16_t) SG(SGI16, u, int16_t) SG(SG32, u, uint32_t) SG(SG64, ul, uint64_t) OP(SGS, memcpy(p->m.p, &A, p->b))
    OP(FL32, D.u = *(uint32_t *)((char *)F + p->m.u)) OP(FS32, *(uint32_t *)((char *)F + p->m.u) = A.u) OP(FLS, memmove(&D, (char *)F + p->m.z.a, p->m.z.b)) OP(FSS, memmove((char *)F + p->m.z.a, &A, p->m.z.b))
    OP(COPIA, NN(A.p); NN(Y.p); memmove(A.p, Y.p, p->m.u)) OP(CERO, NN(A.p); memset(A.p, 0, p->m.u))
    OP(INICLASE, Clase *k = (Clase *)p->m.p; if (__builtin_expect(!k->ini, 0)) ini_clase(k)) OP(NONULO, NN(A.p))
    L_CALL: g = (Fun *)p->m.p;
    llama: {
        R *N = &D;
        if (__builtin_expect(g->tipo == F_IL, 1)) { if (__builtin_expect((uint64_t *)N + g->marco > pilaVM + kCasillas, 0)) llena(); ejecuta(g, N, 0, 0, FIN); }
        else otra(g, N);
        tope = mio;
    } SIG;
    L_CALLV: { Obj *o = D.o; NN(o); g = (Fun *)o->k->vt[p->a]; if (g->desempaca) D.p = caja(o); goto llama; }
    L_CALLIT: { Obj *o = D.o; NN(o); g = (Fun *)itf(o->k, (Clase *)p->m.p)[p->a]; if (g->desempaca) D.p = caja(o); goto llama; }
    OP(NUEVO, Obj *o = nuevo((Clase *)p->m.p); F[p->d].o = o; F[p->d + 1].o = o) OP(NUEVOARR, D.o = nuevo_arr((Clase *)p->m.p, A.ip))
    L_NUEVOMD: { int32_t n[8]; for (int i = 0; i < p->b && i < 8; i++) n[i] = F[p->a + i].i; D.o = nuevo_md((Clase *)p->m.p, n, p->b); } SIG;
    L_IDXMD: { int32_t n[8]; for (int i = 0; i < p->b && i < 8; i++) n[i] = F[p->a + 1 + i].i; D.p = indice_md(A.o, n, p->b, p->m.u); } SIG;
    OP(DELEG0, D.o = nuevo_deleg((Clase *)p->m.p, A.o, Y.p, 0)) OP(DELEG1, D.o = nuevo_deleg((Clase *)p->m.p, A.o, Y.p, 1))
    OP(CAJA, NN(A.p); D.o = en_caja((Clase *)p->m.p, A.p)) OP(CAJAF, D.o = en_caja((Clase *)p->m.p, &A)) OP(CAJAN, NN(A.p); D.o = cajaNul((Nul *)p->m.p, A.c)) OP(CAJANF, D.o = cajaNul((Nul *)p->m.p, (char *)&A))
    OP(SACA, D.p = saca_caja(A.o, (Clase *)p->m.p)) L_SACAN: { const Nul *n = (Nul *)p->m.p; Obj *o = A.o; char *c = (char *)&D; memset(c, 0, n->tam); if (o) { c[n->hv] = 1; memcpy(c + n->v, saca_caja(o, n->k), n->tv); } } SIG;
    OP(CAST, D.o = castea(A.o, (Clase *)p->m.p)) OP(ESDE, D.o = si_es(A.o, (Clase *)p->m.p)) OP(LARGO, NN(A.p); D.ip = ((Arr *)A.p)->n)
    OP(FTNV, D.p = (void *)nn(A.o)->k->vt[p->b]) OP(FTNI, D.p = (void *)itf(nn(A.o)->k, (Clase *)p->m.p)[p->b])
    L_LANZA: lanza_obj(A.o);
    L_RELANZA: relanza(A.o);
    L_TRY: { const Region2 *r = &(*f->reg)[p->m.u]; const uint32_t t = tramo(f, F, r); if (t >= ini && t < fin) VA(t); return t; }
    L_SAL: { const uint32_t t = p->m.u; return t; }
    L_FINF: return FIN_F;
    L_RET: return FIN;
    L_RET32: F[0].u = A.u; return FIN;
    L_RET64: F[0].ul = A.ul; return FIN;
    L_RETV: memmove(F, &A, p->m.u * 8); return FIN;
    L_LOCALLOC: { const size_t n = ((size_t)A.ip + 15) & ~(size_t)7; void *q = alloca(n); memset(q, 0, n); D.p = q; } SIG;
    OP(CPBLK, memcpy(D.p, A.p, Y.u)) OP(INITBLK, memset(D.p, A.i, Y.u))
}

// ---- lo que el nucleo pide a la maquina ----
Obj *cadFijaDe(const uint16_t *s, int n);
Obj *cadFija(const uint16_t *s, int n) {
    static std::map<std::u16string, Obj *> l; Obj *&o = l[std::u16string((const char16_t *)s, n)]; if (!o) o = cadFijaDe(s, n); return o;
}
void llama(void *f, const uint64_t *a, int n, uint64_t *r, int nr) {
    uint64_t *F = tope; if (n) memcpy(F, a, n * 8u);
    otra((Fun *)f, (R *)F); if (nr) memcpy(r, F, nr * 8u);
    tope = F;
}
void inicia(); void iniciaVM() { inicia(); }
void llamaCctor(void *f) { llama(f, nullptr, 0, nullptr, 0); }
void completa(Clase *k) { T *t = tipoDe(k); if (!info(t)->inst) instancia(t); }
void **vacio() { return (void **)campoClase("System.String", "Empty"); }
}
Obj *crea_exc(int c, Obj *m) {
    static const char *const n[] = {"NullReference", "IndexOutOfRange", "InvalidCast", "DivideByZero", "Overflow", "NotSupported", "Argument", "ArgumentOutOfRange", "ArgumentNull", "InvalidOperation"};
    using namespace vm; T *t = simple(def((std::string("System.") + n[c] + "Exception").c_str(), "mscorlib")); Met *k = nullptr;
    t->d->carga(); for (auto &x : t->d->met) if (!strcmp(x.nombre, ".ctor")) { firma(&x); if (x.pars.size() == 1 && x.pars[0]->es(P_STRING)) k = &x; }
    Obj *o = nuevo(instancia(t)); uint64_t a[2] = {}; memcpy(a, &o, sizeof o); memcpy(a + 1, &m, sizeof m); llama(usa(t, k, {}), a, 2, nullptr, 0); return o;
}
