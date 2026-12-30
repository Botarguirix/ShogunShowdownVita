// De instrucciones de pila (.NET) a operaciones sobre casillas. Cada hueco de la pila tiene su casilla; los valores que vienen
// de una variable o son constantes no se copian hasta que hace falta.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>

#include "vm/ops.h"
#include "vm/vm.h"

namespace vm {
int funciones, operaciones, juntadas;
namespace {
constexpr bool P64 = sizeof(void *) == 8;
Clas fam(Clas k) { return k == K_P || k == K_O ? (P64 ? K_I8 : K_I4) : k; }  // con que aritmetica se trata
struct E { Clas k; Acc ac; uint8_t modo; uint32_t s; T *t; Dato c; Fun *fn; };  // modo 0: en su casilla; 1: en otra casilla; 2: constante; 3: direccion de una variable (s en octetos)
struct Salto { uint32_t op, il, de; };
struct Reg { uint32_t a, b; std::vector<vm::Region> cl; uint32_t orden, op, dentro; };

struct Sust { T *t; Met *m; };
std::unordered_map<std::string, Sust> sustitutos;
std::string san(const std::string &s) { std::string r = s; for (char &c : r) if (!isalnum((uint8_t)c) && c != '_') c = '_'; return r; }
void cargaSustitutos() {
    static bool hecho; if (hecho) return;
    hecho = true;
    for (const char *l : {"VitaPuente", "VitaJuego"}) if (Asm *a = carga(l)) for (Def *d : a->tipos) if (d && !strncmp(d->nombre, "S_", 2)) { d->carga(); for (auto &m : d->met) sustitutos[std::string(d->nombre + 2) + "::" + m.nombre] = {simple(d), &m}; }
}
// Dentro de un sustituto, llamar al metodo sustituido es llamar al del juego, no a si mismo.
bool esOriginal(T *t, Met *m, Met *quien) { cargaSustitutos(); auto i = sustitutos.find(san(defDe(t)->completo()) + "::" + m->nombre); return i != sustitutos.end() && i->second.m == quien; }

struct Hace {
    Fun *f; Met *m; Asm *a; Ts ta, ma; Cuerpo c; std::vector<Inst> ins; std::vector<std::vector<uint32_t>> tablas;
    std::vector<T *> varT; std::vector<uint32_t> varS; std::vector<bool> dir; uint32_t npar = 0, base = 0, tope = 0;  // variables: parametros y luego locales
    std::vector<Op> ops; std::vector<E> pila; std::vector<uint32_t> pos; size_t barrera = 0, ult = ~(size_t)0; uint32_t o = 0;
    std::map<uint32_t, std::vector<E>> ent; std::vector<bool> esSalto; std::vector<Salto> saltos; std::vector<uint32_t> opDe; std::vector<Reg> reg; T *cons = nullptr;

    T *s(T *t) { return sustituye(t, ta, ma); }
    T *tipo(int64_t tk) { return s(a->ficha((uint32_t)tk)); }
    static uint32_t ancho(const E &e) { return e.k == K_V ? casillas(e.t) : 1; }
    uint32_t cima() const { return pila.empty() ? base : pos.back() + ancho(pila.back()); }
    Op &pon(int op, uint32_t d = 0, uint32_t x = 0, uint32_t y = 0) { Op q{(uint16_t)op, (uint16_t)d, (uint16_t)x, (uint16_t)y, {}}; q.m.l = 0; ops.push_back(q); if (d > 65000 || x > 65000 || y > 65000) falla("funcion demasiado grande"); return ops.back(); }
    Op &res(int op, uint32_t d, uint32_t x = 0, uint32_t y = 0) { Op &q = pon(op, d, x, y); ult = ops.size() - 1; return q; }   // su unico efecto es escribir d
    void usaHasta(uint32_t n) { tope = std::max(tope, n); }
    void mete(E e) { const uint32_t p = cima(); if (!e.modo) e.s = p; pila.push_back(e); pos.push_back(p); usaHasta(p + ancho(e)); }
    void mete(Clas k, T *t = nullptr, Acc ac = C_N) { mete(E{k, ac, 0, 0, t, {}, nullptr}); }
    void meteT(T *t) { Info *i = info(t); mete(i->k, t, i->a); }
    void meteK(Clas k, Dato c) { mete(E{k, C_N, 2, 0, nullptr, c, nullptr}); }
    void meteP(Clas k, const void *p) { Dato c; c.l = 0; c.p = (void *)p; meteK(k, c); }
    E saca(uint32_t *p = nullptr) { if (pila.empty()) { falla("pila vacia"); if (p) *p = base; return E{K_I4, C_N, 0, base, nullptr, {}, nullptr}; } E e = pila.back(); if (p) *p = pos.back(); pila.pop_back(); pos.pop_back(); return e; }
    static bool g64(Clas k) { return k == K_I8 || k == K_R8 || ((k == K_P || k == K_O) && P64); }
    void mueve(const E &e, uint32_t d) {  // lleva el valor a la casilla d
        usaHasta(d + ancho(e));
        if (e.modo == 2) { Op &q = res(g64(e.k) ? O_K64 : O_K32, d); q.m = e.c; }
        else if (e.modo == 3) res(O_LEA, d).m.u = e.s;
        else if (e.s == d) return;
        else if (e.k == K_V) res(O_MOVV, d, e.s).m.u = ancho(e);
        else res(g64(e.k) ? O_MOV64 : O_MOV32, d, e.s);
    }
    uint32_t casilla(const E &e, uint32_t p) { if (e.modo < 2) return e.s; mueve(e, p); return p; }  // donde leerlo; p: su hueco
    void fija(size_t i) { E &e = pila[i]; if (e.modo) { mueve(e, pos[i]); e.modo = 0; e.s = pos[i]; } }
    void fijaTodo() { for (size_t i = 0; i < pila.size(); i++) fija(i); }
    void sueltaVar(uint32_t sl) { for (size_t i = 0; i < pila.size(); i++) if (pila[i].modo == 1 && pila[i].s == sl) fija(i); }
    // ---- conversiones de clase ----
    void aFam(E &e, uint32_t p, Clas k) {  // cambia de clase dejando el resultado en p
        const Clas x = fam(e.k), y = fam(k);
        if (e.k == K_V || k == K_V) { if (e.k != k) falla("conversion entre valor y numero"); return; }
        if (x != y) {
            if (e.modo == 2 && x == K_I4 && y == K_I8) e.c.l = e.c.i;
            else {
                static const int t[4][4] = {{0, O_C4I8, O_C4F, O_C4D}, {O_C84, 0, O_C8F, O_C8D}, {O_CF4, O_CF8, 0, O_CFD}, {O_CD4, O_CD8, O_CDF, 0}};
                const uint32_t q = casilla(e, p); res(t[x][y], p, q); e.modo = 0; e.s = p;
            }
            e.ac = C_N;
        }
        e.k = k;
    }
    static bool cabe(const E &e, Acc ac) {
        if (e.modo == 2 && e.k == K_I4) return ac == C_U8 ? e.c.u < 256 : ac == C_I8 ? e.c.i == (int8_t)e.c.i : ac == C_U16 ? e.c.u < 65536 : e.c.i == (int16_t)e.c.i;
        return e.ac == ac || (e.ac == C_U8 && (ac == C_U16 || ac == C_I16)) || (e.ac == C_I8 && ac == C_I16);
    }
    void recorta(E &e, uint32_t p, Acc ac) { if (ac > C_I16 || cabe(e, ac)) return; static const int t[4] = {O_C4U1, O_C4I1, O_C4U2, O_C4I2}; const uint32_t q = casilla(e, p); res(t[ac], p, q); e.modo = 0; e.s = p; e.ac = ac; }
    void aTipo(E &e, uint32_t p, T *t, bool guarda = false) { Info *i = info(t); aFam(e, p, i->k); if (!guarda) recorta(e, p, i->a); if (e.k == K_V && !e.t) e.t = t; }
    E sacaT(T *t, uint32_t *p, bool guarda = false) { E e = saca(p); aTipo(e, *p, t, guarda); return e; }

    // ---- saltos ----
    uint32_t etiqueta(uint32_t dst, uint32_t de) { for (size_t i = reg.size(); i--;) if (reg[i].a == dst && reg[i].a <= de && de < reg[i].b) return reg[i].dentro; return opDe[dst]; }
    void salto(uint32_t dst) { if (!ent.count(dst)) { ent[dst] = pila; } saltos.push_back({(uint32_t)ops.size() - 1, dst, o}); }

    static int inverso(int q, bool &cambia) {  // de una comparacion a su contraria
        cambia = false; const int g = (q - O_EQ4) / 12, i = (q - O_EQ4) % 12, b = O_EQ4 + g * 12;
        if (i < 2) return b + (i ^ 1);
        if (g >= 2) return b + (i < 4 ? i + 2 : i - 2);  // con decimales: "no menor"
        cambia = true; return b + (i ^ 1);
    }
    void compara(int c, bool un, uint32_t dst, bool rama) {  // c: 0 = 1 <> 2 < 3 <= 4 > 5 >=
        uint32_t py, px; E y = saca(&py), x = saca(&px); Clas k = x.k == y.k ? x.k : K_N_;
        if (x.k == K_R4 || x.k == K_R8 || y.k == K_R4 || y.k == K_R8) k = x.k == K_R4 && y.k == K_R4 ? K_R4 : K_R8;
        else if (x.k == K_O || y.k == K_O) { k = K_P; if (c > 1 && un) c = 1; }
        else if (k == K_N_) k = x.k == K_P || y.k == K_P ? K_P : K_I8;
        const Clas fx = fam(k); aFam(x, px, k); aFam(y, py, k);
        const bool dec = fx == K_R4 || fx == K_R8; const int b = fx == K_I4 ? O_EQ4 : fx == K_I8 ? O_EQ8 : fx == K_R4 ? O_EQF : O_EQD;
        if (rama && fx == K_I4 && y.modo == 2) {
            static const int ti[6] = {O_BEQI, O_BNEI, O_BLTI, O_BLEI, O_BGTI, O_BGEI}, tu[6] = {O_BEQI, O_BNEI, O_BLTUI, O_BLEUI, O_BGTUI, O_BGEUI};
            const uint32_t q = casilla(x, px); fijaTodo(); pon(un ? tu[c] : ti[c], 0, q).m.z.b = y.c.u; salto(dst); return;
        }
        uint32_t qx = casilla(x, px), qy = casilla(y, py); int i;
        if (c < 2) i = c;
        else if (dec && un) { if (c == 2) { std::swap(qx, qy); i = 5; } else if (c == 3) { std::swap(qx, qy); i = 4; } else i = c == 4 ? 5 : 4; }  // < sin orden = no (y <= x)
        else { if (c >= 4) { std::swap(qx, qy); c -= 2; } i = c + (un ? 2 : 0); }
        if (rama) { fijaTodo(); pon(b + 6 + i, 0, qx, qy); salto(dst); }
        else { res(b + i, px, qx, qy); mete(K_I4, nullptr, C_U8); }
    }
    static constexpr Clas K_N_ = (Clas)99;
    void ramaSi(uint32_t dst, bool si) {
        uint32_t p; E x = saca(&p);
        if (!x.modo && ult == ops.size() - 1 && ops.size() > barrera && ops.back().d == x.s) {   // comparacion recien hecha: se junta con el salto
            Op q = ops.back();
            if (q.o >= O_EQ4 && q.o < O_BEQI && (q.o - O_EQ4) % 12 < 6) {
                ops.pop_back(); ult = ~(size_t)0; int z = q.o; if (!si) { bool c; z = inverso(z, c); if (c) std::swap(q.a, q.b); }
                fijaTodo(); pon(z + 6, 0, q.a, q.b); salto(dst); return;
            }
        }
        if (x.k == K_V) { falla("salto con un valor"); return; }
        if (x.k == K_R4 || x.k == K_R8) { mete(x); Dato c; c.l = 0; meteK(x.k, c); compara(si ? 1 : 0, false, dst, true); return; }
        const uint32_t q = casilla(x, p); fijaTodo(); pon(g64(x.k) ? (si ? O_BT8 : O_BF8) : si ? O_BT4 : O_BF4, 0, q); salto(dst);
    }

    // ---- memoria ----
    static int ac(Acc x) { return x == C_F ? 4 : x == C_D ? 5 : x == C_S ? 6 : (int)x; }
    static bool es32(Acc x) { return ac(x) == 4; }
    static bool es64(Acc x) { return ac(x) == 5; }
    void lee(E q, uint32_t p, T *t, uint32_t off) {  // mete lo que hay en la direccion q + off; p: hueco donde queda
        Info *i = info(t); dispone(i); const bool marco = q.modo == 3 || q.k == K_V; const uint32_t z = q.modo == 3 ? q.s + off : q.s * 8 + off, d = cima(); (void)p;
        usaHasta(d + casillas(t));
        if (marco && i->k != K_V && es32(i->a)) { if (z % 8) res(O_FL32, d).m.u = z; else res(O_MOV32, d, z / 8); }
        else if (marco && i->k != K_V && es64(i->a) && z % 8 == 0) res(O_MOV64, d, z / 8);
        else if (marco && i->k == K_V) { if (z % 8 == 0) res(O_MOVV, d, z / 8).m.u = casillas(t); else { Op &r = res(O_FLS, d); r.m.z.a = z; r.m.z.b = i->tam; } }
        else {
            uint32_t x; if (marco) { x = q.k == K_V ? d + ancho(q) : d; usaHasta(x + 1); res(O_LEA, x).m.u = z; off = 0; } else x = casilla(q, d);
            Op &r = res(O_LDU8 + ac(i->a), d, x); r.m.z.a = off; r.m.z.b = i->k == K_V ? i->tam : 0;
        }
        meteT(t);
    }
    void escribe(E q, uint32_t pq, E e, uint32_t pe, T *t, uint32_t off) {
        Info *i = info(t); dispone(i);
        if (q.modo == 3) {
            const uint32_t z = q.s + off;
            if (i->k != K_V && es32(i->a)) { const uint32_t v = casilla(e, pe); if (z % 8) pon(O_FS32, 0, v).m.u = z; else pon(O_MOV32, z / 8, v); return; }
            if (i->k != K_V && es64(i->a) && z % 8 == 0) { const uint32_t v = casilla(e, pe); pon(O_MOV64, z / 8, v); return; }
            if (i->k == K_V) { const uint32_t v = casilla(e, pe); Op &r = pon(O_FSS, 0, v); r.m.z.a = z; r.m.z.b = i->tam; return; }
        }
        const uint32_t x = casilla(q, pq), v = casilla(e, pe); Op &r = pon(O_STU8 + ac(i->a), 0, x, v); r.m.z.a = off; r.m.z.b = i->k == K_V ? i->tam : 0;
    }

    // ---- variables ----
    void leeVar(uint32_t i) {
        T *t = varT[i]; Info *n = info(t); const uint32_t sl = varS[i], d = cima();
        if (!dir[i]) { mete(E{n->k, n->a, 1, sl, t, {}, nullptr}); return; }
        usaHasta(d + casillas(t));
        if (n->a <= C_I16) { static const int c[4] = {O_C4U1, O_C4I1, O_C4U2, O_C4I2}; res(c[n->a], d, sl); }
        else mueve(E{n->k, n->a, 1, sl, t, {}, nullptr}, d);
        meteT(t);
    }
    void guardaVar(uint32_t i) {
        uint32_t p; E e = sacaT(varT[i], &p); const uint32_t sl = varS[i]; sueltaVar(sl);
        if (!e.modo && ult == ops.size() - 1 && ops.size() > barrera && ops.back().d == e.s && e.s == p) { ops.back().d = (uint16_t)sl; ult = ~(size_t)0; return; }   // se calcula ya en la variable
        mueve(e, sl); ult = ~(size_t)0;
    }

    // ---- aritmetica ----
    void aritmetica(int cual, bool ovf, bool un) {  // 0 suma 1 resta 2 multiplica 3 divide 4 resto 5 y 6 o 7 xor
        uint32_t py, px; E y = saca(&py), x = saca(&px); Clas k;
        if (x.k == y.k) k = x.k; else if (x.k == K_R8 || y.k == K_R8) k = K_R8; else if (x.k == K_P || y.k == K_P) k = K_P;
        else if ((x.k == K_I8 || y.k == K_I8) && x.k != K_R4 && y.k != K_R4) k = K_I8; else { falla("aritmetica entre clases distintas"); return; }
        if (k == K_O || k == K_V) { falla("aritmetica con objetos"); return; }
        aFam(x, px, k); aFam(y, py, k); const Clas q = fam(k);
        if (ovf) { const uint32_t a1 = casilla(x, px), b1 = casilla(y, py); res(O_OVFA, px, a1, b1).m.u = cual | (un ? 4 : 0) | (q == K_I8 ? 8 : 0); mete(k); return; }
        if (q == K_R4 || q == K_R8) { if (cual > 4) { falla("bits con decimales"); return; } const uint32_t a1 = casilla(x, px), b1 = casilla(y, py); res((q == K_R4 ? O_ADDF : O_ADDD) + cual, px, a1, b1); mete(k); return; }
        if (x.modo == 2 && (cual == 0 || cual == 2 || cual == 5) && y.modo != 2) { std::swap(x, y); std::swap(px, py); if (px > py && x.modo == 0) {} }
        const uint32_t d = cima(); usaHasta(d + 1);
        if (y.modo == 2 && q == K_I4 && (cual < 3 || cual == 5)) { const uint32_t a1 = casilla(x, d); res(cual < 2 ? O_ADDI4 : cual == 2 ? O_MULI : O_ANDI, d, a1).m.u = cual == 1 ? 0u - y.c.u : y.c.u; }
        else if (y.modo == 2 && q == K_I8 && cual < 2) { const uint32_t a1 = casilla(x, d); res(O_ADDI8, d, a1).m.l = cual == 1 ? (int64_t)(0ull - (uint64_t)y.c.l) : y.c.l; }
        else {
            const uint32_t a1 = casilla(x, px), b1 = casilla(y, py); static const int t[8] = {0, 1, 2, 9, 11, 3, 4, 5};
            res((q == K_I4 ? O_ADD4 : O_ADD8) + t[cual] + (un && (cual == 3 || cual == 4) ? 1 : 0), d, a1, b1);
        }
        mete(k);
    }
    void desplaza(int cual) {  // 0 izquierda 1 derecha 2 derecha sin signo
        uint32_t py, px; E y = saca(&py), x = saca(&px); const Clas q = fam(x.k); aFam(y, py, K_I4); const uint32_t a1 = casilla(x, px);
        if (q == K_I4 && y.modo == 2 && cual < 2) res(cual ? O_SHRI : O_SHLI, px, a1).m.u = y.c.u & 31;
        else { const uint32_t b1 = casilla(y, py); res((q == K_I4 ? O_SHL4 : O_SHL8) + cual, px, a1, b1); }
        mete(x.k);
    }
    // a: 0 i1 1 u1 2 i2 3 u2 4 i4 5 u4 6 i8 7 u8 8 i 9 u 10 r4 11 r8
    void convierte(int d, bool ovf, bool un) {
        static const Clas kd[12] = {K_I4, K_I4, K_I4, K_I4, K_I4, K_I4, K_I8, K_I8, K_P, K_P, K_R4, K_R8};
        static const Acc ad[12] = {C_I8, C_U8, C_I16, C_U16, C_32, C_32, C_64, C_64, C_P, C_P, C_F, C_D};
        uint32_t p; E x = saca(&p); const Clas q = fam(x.k), kt = kd[d];
        if (x.k == K_V) { falla("conversion de un valor"); return; }
        if (ovf) { const uint32_t s1 = casilla(x, p); int z = d; if (d > 7) z = P64 ? d - 2 : d - 4; res(O_OVFC, p, s1).m.u = z | q << 4 | (un ? 64 : 0); mete(kt, nullptr, ad[d] <= C_I16 ? ad[d] : C_N); return; }
        if (d >= 10) { aFam(x, p, kt); mete(x); return; }
        if (q == K_R4 || q == K_R8) {
            const int b = q == K_R4 ? O_CF4 : O_CD4; const bool largo = d >= 6; const uint32_t s1 = casilla(x, p);
            res(b + (largo ? (d == 7 || d == 9 ? 3 : 2) : d == 5 ? 1 : 0), p, s1); x = E{largo ? K_I8 : K_I4, C_N, 0, p, nullptr, {}, nullptr};
            aFam(x, p, kt); recorta(x, p, ad[d]); x.k = kt; mete(x); return;
        }
        if (q == K_I4 && fam(kt) == K_I8) {
            if (d == 7 || d == 9) { if (x.modo == 2) { x.c.l = x.c.u; x.k = kt; } else { const uint32_t s1 = casilla(x, p); res(O_C4U8, p, s1); x = E{kt, C_N, 0, p, nullptr, {}, nullptr}; } }
            else aFam(x, p, kt);
        } else aFam(x, p, kt);
        if (x.modo == 2 && kt == K_I4) x.c.i = d == 0 ? (int8_t)x.c.i : d == 1 ? (uint8_t)x.c.i : d == 2 ? (int16_t)x.c.i : d == 3 ? (uint16_t)x.c.i : x.c.i;
        recorta(x, p, ad[d]); x.k = kt; x.t = nullptr; x.fn = nullptr; mete(x);
    }

    // ---- llamadas ----
    void ini(T *t) {
        Met *q = cctorDe(t); if (!q) return;
        if (t == f->t && (!strcmp(m->nombre, ".cctor") || !(defDe(t)->flags & 0x100000))) return;
        Clase *k = cl(t); if (!k->ini) pon(O_INICLASE).m.p = k;
    }
    void resultado(T *r) { if (!r->es(P_VOID)) { meteT(r); } }
    Nul *nulable(T *t) {
        static std::unordered_map<T *, Nul *> l; Nul *&n = l[t]; if (n) return n;
        n = new Nul(); Info *i = info(t); dispone(i); T *v = t->a[0]; n->k = instancia(v); n->tam = i->tam; n->tv = info(v)->tam;
        for (auto &x : i->cam) (strcasecmp(x.c->nombre, "hasValue") ? n->v : n->hv) = x.o;
        return n;
    }
    static bool esNulable(T *t) { return t->f == F_CLASE && t->d->es("System.Nullable`1"); }
    bool enValor(T *q, T *t, Met *x, T *&rt, Met *&rm, Ts &rma) {
        rma.clear();
        if (defDe(t)->interfaz()) return implItf(q, t, x, rt, rm, rma) && defDe(rt)->esValor();
        if (x->virt()) { const Hueco &h = tabla(q)[ranura(t, x)]; rt = h.t; rm = h.m; return defDe(rt)->esValor(); }
        rt = t; rm = x; return defDe(t)->esValor();
    }
    // Una funcion diminuta se copia dentro de quien la llama: sus casillas empiezan donde irian sus parametros, asi que basta con correrlas.
    static bool cabeDentro(Fun *g) {
        static int hondo = 0; static const bool no = getenv("SINJUNTAR");
        if (no || g->enMarcha) return false;
        if (g->tipo == F_SIN) {
            Met *x = g->m; if (hondo > 6 || !x->rva || (x->impl & 0x1003) || (x->flags & 0x2000)) return false;
            const Asm *l = x->de->a; const uint8_t *q = &l->b[l->off(x->rva)]; if ((q[0] & 3) != 2) { uint32_t z; memcpy(&z, q + 4, 4); if ((q[0] & 8) || z > 90) return false; }
            hondo++; prepara(g); hondo--;
        }
        if (g->tipo != F_IL || g->reg || g->nops > 26) return false;
        for (uint32_t i = 0; i < g->nops; i++) switch (g->ops[i].o) { case O_SWITCH: case O_TRY: case O_SAL: case O_FINF: case O_RELANZA: case O_LOCALLOC: return false; default: break; }
        return true;
    }
    void ponLlamada(uint32_t b, Fun *g) {
        if (!cabeDentro(g)) { pon(O_CALL, b).m.p = g; return; }
        usaHasta(b + g->marco); if (b + g->marco > 60000) { falla("funcion demasiado grande"); return; }
        const uint32_t n = g->nops; uint32_t sitio[28], p = (uint32_t)ops.size(); auto vuelta = [](int o) { return o >= O_RET && o <= O_RETV; };
        auto nada = [&](const Op &q) { return q.o == O_NADA || (q.o == O_RET) || ((q.o == O_RET32 || q.o == O_RET64 || q.o == O_RETV) && q.a == 0); };   // no hay nada que mover
        for (uint32_t i = 0; i < n; i++) { const Op &q = g->ops[i]; sitio[i] = p; p += !nada(q) + (vuelta(q.o) && i + 1 < n); }
        sitio[n] = p; const uint16_t c = (uint16_t)b;
        for (uint32_t i = 0; i < n; i++) {
            Op q = g->ops[i]; const int o = q.o;
            if (vuelta(o)) {
                if (!nada(q)) { Op &r = pon(o == O_RET32 ? O_MOV32 : o == O_RET64 ? O_MOV64 : O_MOVV, b, q.a + b); if (o == O_RETV) r.m.u = q.m.u; }
                if (i + 1 < n) pon(O_BR).m.u = p;
                continue;
            }
            if (nada(q)) continue;
            q.d += c; const bool aNum = o == O_CALLV || o == O_CALLIT, bNum = o == O_LGS || o == O_SGS || o == O_NUEVOMD || o == O_IDXMD || o == O_FTNV || o == O_FTNI;   // ahi a o b no son casillas
            if (!aNum) q.a += c;
            if (!bNum) q.b += c;
            if (o == O_LEA || o == O_FL32 || o == O_FS32) q.m.u += b * 8; else if (o == O_FLS || o == O_FSS) q.m.z.a += b * 8;
            else if (o >= O_BEQI && o <= O_BGEUI) q.m.z.a = sitio[q.m.z.a];
            else if (o == O_BR || (o >= O_BT4 && o <= O_BF8) || (o >= O_EQ4 && o < O_BEQI && (o - O_EQ4) % 12 >= 6)) q.m.u = sitio[q.m.u];
            ops.push_back(q);
        }
        barrera = ops.size(); ult = ~(size_t)0; juntadas++;
    }
    void llama(uint32_t tk, bool virt) {
        const RefMet r = a->metodo(tk); if (!r.t) return;
        T *t = s(r.t); if (r.matriz) { matriz(t, r.matriz); return; }
        Met *x = r.m; Ts xa; for (T *z : r.ma) xa.push_back(s(z));
        T *con = cons; cons = nullptr; firma(x); Def *d = defDe(t); const bool est = x->estatico();
        const size_t n = x->pars.size() + !est; if (pila.size() < n) { falla("pila corta en una llamada"); return; }
        const size_t i0 = pila.size() - n; const uint32_t b = n ? pos[i0] : cima();
        // parametros en su sitio y con su tipo
        uint32_t p = b + !est; 
        for (size_t i = 0; i < x->pars.size(); i++) {
            T *pt = sustituye(x->pars[i], t->a, xa); E &e = pila[i0 + !est + i]; const uint32_t v = pos[i0 + !est + i];
            if (v != p && e.k == K_V) { falla("parametros descolocados"); return; }
            aTipo(e, v, pt); if (e.modo) { mueve(e, v); e.modo = 0; e.s = v; } p = v + casillas(pt);
        }
        T *ret = sustituye(x->ret, t->a, xa); usaHasta(b + std::max<uint32_t>(casillas(ret), 1));
        auto fuera = [&] { pila.resize(i0); pos.resize(i0); resultado(ret); };
        const bool orig = t->f == F_CLASE && esOriginal(t, x, m);
        if (est) { ponLlamada(b, usa(t, x, xa, orig)); fuera(); return; }
        E q = pila[i0];
        if (con) {
            if (info(con)->k == K_O) { const uint32_t c1 = casilla(q, b); res(O_LD32 + P64, b, c1); q = E{K_O, C_N, 0, b, con, {}, nullptr}; }
            else {
                T *rt; Met *rm; Ts rma;
                if (enValor(con, t, x, rt, rm, rma)) { mueve(q, b); ponLlamada(b, usa(rt, rm, xa.empty() ? rma : xa)); fuera(); return; }
                const uint32_t c1 = casilla(q, b); if (esNulable(con)) res(O_CAJAN, b, c1).m.p = nulable(con); else res(O_CAJA, b, c1).m.p = instancia(con);
                q = E{K_O, C_N, 0, b, con, {}, nullptr};
            }
        }
        mueve(q, b);
        if (d->esValor()) { ponLlamada(b, usa(t, x, xa, orig)); fuera(); return; }
        const bool fijo = d->es("System.Type") || d->es("System.Array") || d->es("System.Delegate") || d->es("System.MulticastDelegate");
        if (virt && x->virt() && !(x->flags & 0x20) && !(fijo && tieneNativa(t, x, xa)) && !((d->flags & 0x100) && !d->interfaz())) {
            if (x->ngen) { falla("metodo virtual generico " + nombreMet(x)); return; }
            Op &z = pon(d->interfaz() ? O_CALLIT : O_CALLV, b, ranura(t, x)); z.m.p = d->interfaz() ? cl(t) : nullptr; fuera(); return;
        }
        if (virt) pon(O_NONULO, 0, b);
        ponLlamada(b, usa(t, x, xa, orig)); fuera();
    }
    static bool tieneNativa(T *t, Met *x, const Ts &xa) { return buscaNativa(t, x, xa) != nullptr; }
    void matriz(T *t, const char *nom) {
        const uint32_t n = t->f == F_MD ? t->n : 1; Info *i = info(t->e); dispone(i); E v{}; uint32_t pv = 0; const bool pone = !strcmp(nom, "Set");
        if (pone) { v = sacaT(t->e, &pv, true); if (v.modo != 2) { const uint32_t z = casilla(v, pv); if (z != pv) { mueve(v, pv); } v.modo = 0; v.s = pv; } }
        if (pila.size() < n + 1) { falla("pila corta en una matriz"); return; }
        const size_t i0 = pila.size() - n - 1; for (size_t j = i0; j < pila.size(); j++) { if (j > i0) aFam(pila[j], pos[j], K_I4); fija(j); }
        const uint32_t b = pos[i0]; pila.resize(i0); pos.resize(i0); res(O_IDXMD, b, b, n).m.u = tamEn(t->e); usaHasta(b + 1); E q{K_P, C_N, 0, b, nullptr, {}, nullptr};
        if (pone) escribe(q, b, v, pv, t->e, 0); else if (!strcmp(nom, "Get")) lee(q, b, t->e, 0); else if (!strcmp(nom, "Address")) mete(q); else falla("matriz");
    }
    void nuevoObj(uint32_t tk) {
        const RefMet r = a->metodo(tk); if (!r.t) return;
        T *t = s(r.t);
        if (r.matriz) {
            const size_t n = r.pars.size(); if (pila.size() < n) { falla("pila corta"); return; }
            const size_t i0 = pila.size() - n; for (size_t j = i0; j < pila.size(); j++) { aFam(pila[j], pos[j], K_I4); fija(j); }
            const uint32_t b = pos[i0]; pila.resize(i0); pos.resize(i0); res(O_NUEVOMD, b, b, n).m.p = instancia(t); mete(K_O, t); return;
        }
        Met *x = r.m; Def *d = defDe(t); T *pd = padreDe(t);
        if (pd && pd->f == F_CLASE && pd->d->es("System.MulticastDelegate")) {
            uint32_t pf, po; E g = saca(&pf), ob = saca(&po); bool est = false;
            if (g.fn && g.fn->m->estatico()) { Met *iv = d->metodo("Invoke"); firma(iv); firma(g.fn->m); est = g.fn->m->pars.size() == iv->pars.size(); }
            const uint32_t s1 = casilla(ob, po), s2 = casilla(g, pf); res(est ? O_DELEG1 : O_DELEG0, po, s1, s2).m.p = instancia(t); mete(K_O, t); return;
        }
        const size_t n = x->pars.size(); if (pila.size() < n) { falla("pila corta"); return; }
        const size_t i0 = pila.size() - n; std::vector<E> ar(pila.begin() + i0, pila.end()); std::vector<uint32_t> pp(pos.begin() + i0, pos.end()); const uint32_t b = n ? pos[i0] : cima();
        const bool cad = t->es(P_STRING), val = d->esValor(); const uint32_t dl = cad ? 1 : val ? casillas(t) + 1 : 2;
        Ts pt; uint32_t to = b + dl; for (size_t i = 0; i < n; i++) { pt.push_back(sustituye(x->pars[i], t->a, {})); to += casillas(pt[i]); }
        usaHasta(to);
        for (size_t i = n; i--;) { to -= casillas(pt[i]); aTipo(ar[i], pp[i], pt[i]); mueve(ar[i], to); }  // de atras adelante: se corren hacia arriba
        pila.resize(i0); pos.resize(i0);
        if (cad) {
            Met *g = nullptr; d->carga(); for (auto &y : d->met) if (!strcmp(y.nombre, "CreateString")) { firma(&y); if (y.pars == x->pars) g = &y; }
            if (!g) { falla("texto nuevo"); return; }
            pon(P64 ? O_K64 : O_K32, b); pon(O_CALL, b).m.p = usa(t, g, {}); mete(K_O, t); return;
        }
        if (val) { const uint32_t w = casillas(t); pon(O_ZERO, b).m.u = w; pon(O_LEA, b + w).m.u = b * 8; ponLlamada(b + w, usa(t, x, {})); meteT(t); if (info(t)->a <= C_I16) pila.back().ac = C_N; return; }
        pon(O_NUEVO, b).m.p = instancia(t); ponLlamada(b + 1, usa(t, x, {})); mete(K_O, t);
    }

    // ---- regiones protegidas ----
    void regiones() {
        for (size_t i = 0; i < c.eh.size(); i++) {
            auto &e = c.eh[i]; if (e.tipo == 1) { falla("filtro de excepcion"); return; }
            const bool fin = e.tipo == 2 || e.tipo == 4; Reg *g = nullptr;
            for (auto &r : reg) if (!fin && r.a == e.a && r.b == e.a + e.na && r.cl[0].tipo == 0) g = &r;
            if (g) g->cl.push_back(e); else reg.push_back({e.a, e.a + e.na, {e}, (uint32_t)i, 0, 0});
        }
        std::sort(reg.begin(), reg.end(), [](const Reg &x, const Reg &y) { return x.a != y.a ? x.a < y.a : x.b != y.b ? x.b > y.b : x.orden > y.orden; });
    }

    bool haz();
    bool una(const Inst &i);
    static Nativa buscaNativa(T *t, Met *x, const Ts &xa);
};

Nativa Hace::buscaNativa(T *t, Met *x, const Ts &xa) {
    static std::unordered_map<std::string, std::vector<const NatFila *>> l;
    if (l.empty()) for (const NatFila *p = nativas; p->n; p++) l[p->n].push_back(p);
    const std::string b = "n_" + san(defDe(t)->completo()) + "_" + san(x->nombre); firma(x); std::string q = b;
    for (size_t i = 0; i < x->pars.size(); i++) { std::string z = texto(x->pars[i]); size_t j = z.rfind('.'); if (j != std::string::npos) z = z.substr(j + 1); j = z.rfind('/'); if (j != std::string::npos) z = z.substr(j + 1); q += (i ? "_" : "__") + san(z); }
    const int n = (int)(x->pars.size() + !x->estatico() + t->a.size() + xa.size());
    for (const std::string &z : {q, b}) { auto i = l.find(z); if (i != l.end()) for (auto *p : i->second) if (p->pars == n) return p->f; }
    return nullptr;
}

bool Hace::una(const Inst &i) {  // devuelve si lo que sigue ya no se alcanza
    const int op = i.op; uint32_t p, q;
    auto elemT = [&](int z) -> T * { static const Prim k[] = {P_I1, P_U1, P_I2, P_U2, P_I4, P_U4, P_I8, P_I, P_R4, P_R8, P_OBJECT}; return prim(k[z]); };
    if (op <= 1) return false;
    if (op >= 2 && op <= 5) { leeVar(op - 2); return false; }
    if (op >= 6 && op <= 9) { leeVar(npar + op - 6); return false; }
    if (op >= 0x0a && op <= 0x0d) { guardaVar(npar + op - 0x0a); return false; }
    switch (op) {
        case 0x0e: case 0xfe09: leeVar((uint32_t)i.i); return false;
        case 0x0f: case 0xfe0a: mete(E{K_P, C_N, 3, varS[i.i] * 8, nullptr, {}, nullptr}); return false;
        case 0x10: case 0xfe0b: guardaVar((uint32_t)i.i); return false;
        case 0x11: case 0xfe0c: leeVar(npar + (uint32_t)i.i); return false;
        case 0x12: case 0xfe0d: mete(E{K_P, C_N, 3, varS[npar + i.i] * 8, nullptr, {}, nullptr}); return false;
        case 0x13: case 0xfe0e: guardaVar(npar + (uint32_t)i.i); return false;
        case 0x14: meteP(K_O, nullptr); return false;
        case 0x1f: case 0x20: { Dato c; c.l = 0; c.i = (int32_t)i.i; meteK(K_I4, c); return false; }
        case 0x21: { Dato c; c.l = i.i; meteK(K_I8, c); return false; }
        case 0x22: { Dato c; c.l = 0; c.f = i.r4; meteK(K_R4, c); return false; }
        case 0x23: { Dato c; c.d = i.r8; meteK(K_R8, c); return false; }
        case 0x25: { if (pila.empty()) { falla("pila vacia"); return false; } E e = pila.back(); if (!e.modo) e.modo = 1; mete(e); return false; }
        case 0x26: saca(); return false;
        case 0x28: llama((uint32_t)i.i, false); return false;
        case 0x6f: llama((uint32_t)i.i, true); return false;
        case 0x73: nuevoObj((uint32_t)i.i); return false;
        case 0x2a: {
            T *r = s(m->ret); if (r->es(P_VOID)) { pon(O_RET); return true; }
            E e = sacaT(r, &p); const uint32_t x = casilla(e, p); if (e.k == K_V) pon(O_RETV, 0, x).m.u = casillas(r); else pon(g64(e.k) ? O_RET64 : O_RET32, 0, x); return true;
        }
        case 0x2b: case 0x38: fijaTodo(); pon(O_BR); salto((uint32_t)i.i); return true;
        case 0x2c: case 0x39: ramaSi((uint32_t)i.i, false); return false;
        case 0x2d: case 0x3a: ramaSi((uint32_t)i.i, true); return false;
        case 0x45: {
            E x = saca(&p); aFam(x, p, K_I4); const uint32_t z = casilla(x, p); fijaTodo(); pon(O_SWITCH, 0, z).m.u = (uint32_t)i.tabla->size();
            for (uint32_t d : *i.tabla) { pon(O_BR); salto(d); }
            return false;
        }
        case 0xdd: case 0xde: { pila.clear(); pos.clear(); bool fuera = false; for (auto &r : reg) { if (r.a <= o && o < r.b && !(r.a <= (uint32_t)i.i && (uint32_t)i.i < r.b)) fuera = true; for (auto &h : r.cl) if (h.h <= o && o < h.h + h.nh) fuera = true; } pon(fuera ? O_SAL : O_BR); salto((uint32_t)i.i); return true; }
        case 0xdc: pon(O_FINF); return true;
        case 0x7a: { E e = saca(&p); pon(O_LANZA, 0, casilla(e, p)); return true; }
        case 0xfe1a: { size_t mj = ~(size_t)0; uint32_t t = ~0u; for (size_t r = 0; r < reg.size(); r++) for (auto &h : reg[r].cl) if (h.tipo == 0 && h.h <= o && o < h.h + h.nh && h.nh < t) { t = h.nh; mj = r; } if (mj == ~(size_t)0) { falla("relanzar fuera de sitio"); return true; } pon(O_RELANZA, 0, base - 1 - (uint32_t)mj); return true; }
        case 0x58: aritmetica(0, false, false); return false;
        case 0x59: aritmetica(1, false, false); return false;
        case 0x5a: aritmetica(2, false, false); return false;
        case 0x5b: case 0x5c: aritmetica(3, false, op == 0x5c); return false;
        case 0x5d: case 0x5e: aritmetica(4, false, op == 0x5e); return false;
        case 0x5f: case 0x60: case 0x61: aritmetica(op - 0x5f + 5, false, false); return false;
        case 0x62: case 0x63: case 0x64: desplaza(op - 0x62); return false;
        case 0x65: case 0x66: { E e = saca(&p); const Clas k = fam(e.k); if (e.k == K_V || (op == 0x66 && k > K_I8)) { falla("signo de un valor"); return false; } const uint32_t x = casilla(e, p); res(k == K_R4 ? O_NEGF : k == K_R8 ? O_NEGD : (k == K_I4 ? O_NEG4 : O_NEG8) + (op == 0x66), p, x); mete(e.k); return false; }
        case 0xd6: case 0xd7: aritmetica(0, true, op == 0xd7); return false;
        case 0xd8: case 0xd9: aritmetica(2, true, op == 0xd9); return false;
        case 0xda: case 0xdb: aritmetica(1, true, op == 0xdb); return false;
        case 0x67: convierte(0, false, false); return false;
        case 0x68: convierte(2, false, false); return false;
        case 0x69: convierte(4, false, false); return false;
        case 0x6a: convierte(6, false, false); return false;
        case 0x6b: convierte(10, false, false); return false;
        case 0x6c: convierte(11, false, false); return false;
        case 0x6d: convierte(5, false, false); return false;
        case 0x6e: convierte(7, false, false); return false;
        case 0xd1: convierte(3, false, false); return false;
        case 0xd2: convierte(1, false, false); return false;
        case 0xd3: convierte(8, false, false); return false;
        case 0xe0: convierte(9, false, false); return false;
        case 0x76: { E e = saca(&p); const Clas k = fam(e.k); if (k > K_I8) { aFam(e, p, K_R8); mete(e); return false; } const uint32_t x = casilla(e, p); res(k == K_I4 ? O_C4UD : O_C8UD, p, x); mete(K_R8); return false; }
        case 0xc3: return false;
        case 0x72: { int n; const uint16_t *z = a->cadena((uint32_t)i.i, n); meteP(K_O, cadFija(z, n)); return false; }
        case 0x74: case 0x75: { T *t = tipo(i.i); if (esNulable(t)) t = t->a[0]; E e = saca(&p); const uint32_t x = casilla(e, p); res(op == 0x74 ? O_CAST : O_ESDE, p, x).m.p = cl(t); mete(K_O, t); return false; }
        case 0x79: { T *t = tipo(i.i); E e = saca(&p); const uint32_t x = casilla(e, p); res(O_SACA, p, x).m.p = cl(t); mete(K_P); return false; }
        case 0xa5: {
            T *t = tipo(i.i); E e = saca(&p); const uint32_t x = casilla(e, p);
            if (info(t)->k == K_O) { res(O_CAST, p, x).m.p = cl(t); mete(K_O, t); return false; }
            if (esNulable(t)) { usaHasta(p + casillas(t)); res(O_SACAN, p, x).m.p = nulable(t); meteT(t); return false; }
            res(O_SACA, p, x).m.p = cl(t); lee(E{K_P, C_N, 0, p, nullptr, {}, nullptr}, p, t, 0); return false;
        }
        case 0x8c: { T *t = tipo(i.i); if (info(t)->k == K_O) return false; E e = sacaT(t, &p, true); const uint32_t x = casilla(e, p); if (esNulable(t)) res(O_CAJANF, p, x).m.p = nulable(t); else res(O_CAJAF, p, x).m.p = instancia(t); mete(K_O, t); return false; }
        case 0x7b: case 0x7c: {
            const RefCam r = a->campo((uint32_t)i.i); if (!r.c) return false;
            if (r.c->estatico()) { falla("campo de clase por instancia"); return false; }
            T *t = s(r.t); E e = saca(&p); Campo *z = campoDe(t, r.c); if (!z) { falla("campo interno de " + texto(t)); return false; }
            if (e.k != K_V && e.k != K_O && e.k != K_P) { if (op == 0x7c) falla("direccion de un valor suelto"); mete(e); return false; }
            if (op == 0x7b) { lee(e, p, z->t, z->o); return false; }
            if (e.modo == 3) { e.s += z->o; e.k = K_P; mete(e); return false; }
            if (e.k == K_V) { const uint32_t x = casilla(e, p); res(O_LEA, p).m.u = x * 8 + z->o; falla("direccion de un valor de la pila"); return false; }
            { const uint32_t x = casilla(e, p); if (e.k == K_O) pon(O_NONULO, 0, x); if (P64) res(O_ADDI8, p, x).m.l = z->o; else res(O_ADDI4, p, x).m.u = z->o; mete(K_P); }
            return false;
        }
        case 0x7d: { const RefCam r = a->campo((uint32_t)i.i); if (!r.c) return false; T *t = s(r.t); Campo *z = campoDe(t, r.c); if (!z || r.c->estatico()) { falla("campo interno de " + texto(t)); return false; } E v = sacaT(z->t, &q, true), e = saca(&p); escribe(e, p, v, q, z->t, z->o); return false; }
        case 0x7e: case 0x7f: case 0x80: {
            const RefCam r = a->campo((uint32_t)i.i); if (!r.c) return false;
            T *t = s(r.t); if (op == 0x7f && r.c->de->a->rvas.count(r.c->fila)) { meteP(K_P, datoFijo(r.c)); return false; }
            char *b; Campo *z = estatico(t, r.c, b); if (!z) { falla("campo de clase"); return false; }
            char *dir1 = b + z->o; Info *n = info(z->t); dispone(n);
            if (op == 0x80) { E v = sacaT(z->t, &p, true); const uint32_t x = casilla(v, p); ini(t); pon(O_SGU8 + ac(n->a), 0, x, n->k == K_V ? n->tam : 0).m.p = dir1; return false; }
            ini(t); if (op == 0x7f) { meteP(K_P, dir1); return false; }
            const uint32_t d = cima(); usaHasta(d + casillas(z->t)); res(O_LGU8 + ac(n->a), d, 0, n->k == K_V ? n->tam : 0).m.p = dir1; meteT(z->t); return false;
        }
        case 0x71: { T *t = tipo(i.i); E e = saca(&p); lee(e, p, t, 0); return false; }
        case 0x81: { T *t = tipo(i.i); E v = sacaT(t, &q, true), e = saca(&p); escribe(e, p, v, q, t, 0); return false; }
        case 0x70: { T *t = tipo(i.i); E v = saca(&q), e = saca(&p); const uint32_t x = casilla(e, p), y = casilla(v, q); pon(O_COPIA, 0, x, y).m.u = tamEn(t); return false; }
        case 0xfe15: { T *t = tipo(i.i); E e = saca(&p); const uint32_t n = tamEn(t); if (e.modo == 3 && e.s % 8 == 0 && n % 8 == 0) { pon(O_ZERO, e.s / 8).m.u = n / 8; return false; } const uint32_t x = casilla(e, p); pon(O_CERO, 0, x).m.u = n; return false; }
        case 0x8d: { T *t = hazDe(F_SZ, tipo(i.i)); E e = saca(&p); aFam(e, p, K_P); const uint32_t x = casilla(e, p); res(O_NUEVOARR, p, x).m.p = instancia(t); mete(K_O, t); return false; }
        case 0x8e: { E e = saca(&p); const uint32_t x = casilla(e, p); res(O_LARGO, p, x); mete(K_P); return false; }
        case 0x8f: { T *t = tipo(i.i); E n = saca(&q), e = saca(&p); aFam(n, q, K_I4); const uint32_t x = casilla(e, p), y = casilla(n, q); res(O_LEAE, p, x, y).m.u = tamEn(t); mete(K_P); return false; }
        case 0xa3: case 0x90: case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97: case 0x98: case 0x99: case 0x9a: {
            T *t = op == 0xa3 ? tipo(i.i) : elemT(op - 0x90); E n = saca(&q), e = saca(&p); aFam(n, q, K_I4); const uint32_t x = casilla(e, p), y = casilla(n, q); Info *k = info(t); dispone(k); usaHasta(p + casillas(t));
            res(O_ELU8 + ac(k->a), p, x, y).m.u = k->tam; meteT(t); return false;
        }
        case 0xa4: case 0x9b: case 0x9c: case 0x9d: case 0x9e: case 0x9f: case 0xa0: case 0xa1: case 0xa2: {
            static const int z[] = {7, 0, 2, 4, 6, 8, 9, 10}; T *t = op == 0xa4 ? tipo(i.i) : elemT(z[op - 0x9b]); uint32_t pv;
            E v = sacaT(t, &pv, true), n = saca(&q), e = saca(&p); aFam(n, q, K_I4); const uint32_t x = casilla(e, p), y = casilla(n, q), w = casilla(v, pv); Info *k = info(t); dispone(k); pon(O_SEU8 + ac(k->a), w, x, y).m.u = k->tam; return false;
        }
        case 0x46: case 0x47: case 0x48: case 0x49: case 0x4a: case 0x4b: case 0x4c: case 0x4d: case 0x4e: case 0x4f: case 0x50: { E e = saca(&p); lee(e, p, elemT(op - 0x46), 0); return false; }
        case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57: case 0xdf: {
            static const int z[] = {10, 0, 2, 4, 6, 8, 9}; T *t = elemT(op == 0xdf ? 7 : z[op - 0x51]); E v = saca(&q); if (info(t)->k == K_O && v.k != K_V) v.k = v.k == K_O || v.k == K_P ? K_O : v.k; aTipo(v, q, t, true); E e = saca(&p); escribe(e, p, v, q, t, 0); return false;
        }
        case 0xd0: {
            T *h = simple(def((i.i >> 24) == 4 || (i.i >> 24) == 10 ? "System.RuntimeFieldHandle" : "System.RuntimeTypeHandle", "mscorlib")); const void *z;
            if ((i.i >> 24) == 4 || (i.i >> 24) == 10) { const RefCam r = a->campo((uint32_t)i.i); if (!r.c) return false; if (!r.c->de->a->rvas.count(r.c->fila)) { falla("ficha de campo"); return false; } z = datoFijo(r.c); }
            else z = cl(tipo(i.i));
            const uint32_t d = cima(); usaHasta(d + 1); res(P64 ? O_K64 : O_K32, d).m.p = (void *)z; meteT(h); return false;
        }
        case 0xfe01: compara(0, false, 0, false); return false;
        case 0xfe02: case 0xfe03: compara(4, op == 0xfe03, 0, false); return false;
        case 0xfe04: case 0xfe05: compara(2, op == 0xfe05, 0, false); return false;
        case 0xfe06: { const RefMet r = a->metodo((uint32_t)i.i); if (!r.m) { falla("ficha de metodo"); return false; } Ts xa; for (T *z : r.ma) xa.push_back(s(z)); Fun *g = usa(s(r.t), r.m, xa); meteP(K_P, g); pila.back().fn = g; return false; }
        case 0xfe07: {
            const RefMet r = a->metodo((uint32_t)i.i); if (!r.m) { falla("ficha de metodo"); return false; } T *t = s(r.t); Ts xa; for (T *z : r.ma) xa.push_back(s(z)); E e = saca(&p); Fun *g = usa(t, r.m, xa);
            if (!r.m->virt()) meteP(K_P, g); else { if (r.m->ngen) { falla("metodo virtual generico"); return false; } const uint32_t x = casilla(e, p); const bool it = defDe(t)->interfaz(); res(it ? O_FTNI : O_FTNV, p, x, ranura(t, r.m)).m.p = it ? cl(t) : nullptr; mete(K_P); }
            pila.back().fn = g; return false;
        }
        case 0xfe0f: { E e = saca(&p); aFam(e, p, K_P); const uint32_t x = casilla(e, p); pon(O_LOCALLOC, p, x); mete(K_P); return false; }
        case 0xfe12: case 0xfe13: case 0xfe14: case 0xfe19: case 0xfe1e: return false;
        case 0xfe16: cons = tipo(i.i); return false;
        case 0xfe17: case 0xfe18: { uint32_t r; E z = saca(&r), y = saca(&q), x = saca(&p); aFam(z, r, K_I4); const uint32_t d = casilla(x, p), x1 = casilla(y, q), x2 = casilla(z, r); pon(op == 0xfe17 ? O_CPBLK : O_INITBLK, d, x1, x2); return false; }
        case 0xfe1c: { T *t = tipo(i.i); Dato c; c.l = 0; c.i = (int)tamEn(t); meteK(K_I4, c); return false; }
    }
    if (op >= 0x15 && op <= 0x1e) { Dato c; c.l = 0; c.i = op - 0x16; meteK(K_I4, c); return false; }
    const int b = op >= 0x3b ? op - 0x3b : op - 0x2e;
    if (b >= 0 && b < 10) { static const int c[10] = {0, 5, 4, 3, 2, 1, 5, 4, 3, 2}; compara(c[b], b >= 5, (uint32_t)i.i, true); return false; }
    const int v = op >= 0xb3 && op <= 0xba ? op - 0xb3 : -1;   // conv.ovf
    if (v >= 0) { convierte(v, true, false); return false; }
    if (op == 0xd4 || op == 0xd5) { convierte(op == 0xd4 ? 8 : 9, true, false); return false; }
    if (op >= 0x82 && op <= 0x8b) { static const int z[] = {0, 2, 4, 6, 1, 3, 5, 7, 8, 9}; convierte(z[op - 0x82], true, true); return false; }
    falla("instruccion " + std::to_string(op)); return false;
}

bool Hace::haz() {
    m = f->m; a = m->de->a; ta = f->t->a; ma = f->ma; firma(m); a->cuerpo(m, c); if (!instrucciones(c, ins, tablas)) return false;
    uint32_t sl = 0; auto var = [&](T *t) { varT.push_back(t); varS.push_back(sl); sl += casillas(t); };
    if (!m->estatico()) var(defDe(f->t)->esValor() ? hazDe(F_REF, f->t) : f->t);
    for (T *p : m->pars) var(s(p));
    npar = (uint32_t)varT.size(); const uint32_t sPar = sl; for (T *p : c.loc) var(s(p));
    const uint32_t sLoc = sl; regiones(); base = sl + (uint32_t)reg.size(); tope = base + 1; dir.assign(varT.size(), false);
    esSalto.assign(c.n + 1, false); opDe.assign(c.n + 1, 0);
    for (auto &i : ins) {
        if (i.op == 0x0f || i.op == 0xfe0a) dir[i.i] = true; else if (i.op == 0x12 || i.op == 0xfe0d) dir[npar + i.i] = true;
        else if (i.op == 0x45) { for (uint32_t d : *i.tabla) esSalto[d] = true; } else if ((i.op >= 0x2b && i.op <= 0x44) || i.op == 0xdd || i.op == 0xde) esSalto[i.i] = true;
    }
    for (auto &r : reg) { esSalto[r.a] = true; for (auto &h : r.cl) { esSalto[h.h] = true; std::vector<E> e; if (h.tipo == 0) e.push_back(E{K_O, C_N, 0, base, nullptr, {}, nullptr}); ent[h.h] = e; } }
    if (sLoc > sPar) pon(O_ZERO, sPar).m.u = sLoc - sPar;
    if (strcmp(m->nombre, ".cctor") && cctorDe(f->t) && !(defDe(f->t)->flags & 0x100000) && (m->estatico() || !strcmp(m->nombre, ".ctor"))) { Clase *k = cl(f->t); if (!k->ini) pon(O_INICLASE).m.p = k; }
    bool muerto = false;
    for (auto &i : ins) {
        o = i.pos;
        if (esSalto[o]) {
            if (!muerto) fijaTodo();
            auto e = ent.find(o);
            if (e != ent.end()) { pila = e->second; pos.clear(); uint32_t p = base; for (auto &x : pila) { x.modo = 0; x.s = p; pos.push_back(p); p += ancho(x); } }
            else if (muerto) { pila.clear(); pos.clear(); ent[o] = pila; } else ent[o] = pila;
            opDe[o] = (uint32_t)ops.size();
            for (size_t r = 0; r < reg.size(); r++) if (reg[r].a == o) { reg[r].op = (uint32_t)ops.size(); pon(O_TRY).m.u = (uint32_t)r; reg[r].dentro = (uint32_t)ops.size(); }
            barrera = ops.size(); ult = ~(size_t)0; muerto = false;
        } else { opDe[o] = (uint32_t)ops.size(); if (muerto) continue; }
        muerto = una(i); if (!fallo.empty()) return false;
    }
    opDe[c.n] = (uint32_t)ops.size();
    for (auto &x : saltos) { const uint32_t d = etiqueta(x.il, x.de); Op &q = ops[x.op]; if (q.o >= O_BEQI && q.o <= O_BGEUI) q.m.z.a = d; else q.m.u = d; }
    if (!reg.empty()) {
        f->reg = new std::vector<Region2>();
        for (size_t r = 0; r < reg.size(); r++) {
            Reg &g = reg[r]; Region2 z{}; z.ini = g.dentro; z.fin = opDe[g.b]; z.final = g.cl[0].tipo != 0; z.fallo = g.cl[0].tipo == 4; z.ex = (uint16_t)base; z.guarda = (uint16_t)(base - 1 - r);
            for (auto &h : g.cl) z.cl.push_back({h.tipo == 0 ? cl(tipo(h.ficha)) : nullptr, opDe[h.h], opDe[h.h + h.nh]});
            z.cini = 0; z.cfin = (uint32_t)ops.size(); uint32_t mejor = ~0u;   // el tramo mas pequeno que contiene su inicio
            for (size_t k = 0; k < reg.size(); k++) {
                if (k < r && reg[k].a <= g.a && g.b <= reg[k].b && reg[k].b - reg[k].a <= mejor) { mejor = reg[k].b - reg[k].a; z.cini = reg[k].dentro; z.cfin = opDe[reg[k].b]; }
                for (auto &h : reg[k].cl) if (h.h <= g.a && g.b <= h.h + h.nh && h.nh < mejor) { mejor = h.nh; z.cini = opDe[h.h]; z.cfin = opDe[h.h + h.nh]; }
            }
            f->reg->push_back(z);
        }
    }
    if (tope > 60000) falla("funcion demasiado grande");
    return fallo.empty();
}

// ---- preparar una funcion ----
const char *const kCortes[] = {"System.Reflection.", "System.Globalization.", "System.Security.", "System.Resources.", "System.Diagnostics.", "System.IO.", "System.Runtime.Remoting.", "System.Runtime.Serialization.",
    "System.Runtime.InteropServices.", "System.RuntimeType", "System.Type", "System.Delegate", "System.MulticastDelegate", "System.Threading.", "System.Environment", "System.AppDomain", "System.Console", "System.Number",
    "System.TimeZoneInfo", "System.DateTimeFormat", "System.DateTimeParse", "System.Text.Encoding", "System.Text.UTF", "System.Net.", "Mono.", "Microsoft.", "System.Runtime.CompilerServices.RuntimeHelpers", "System.Activator",
    "System.Enum", "System.ParseNumbers", "System.Runtime.CompilerServices.Async", "System.Buffers.", "System.Resources", "System.Text.Normalization", "System.Runtime.ExceptionServices.",
    "System.Runtime.CompilerServices.ConditionalWeakTable", "System.Attribute", "System.GC"};
const char *const kListas[] = {"GetComponents", "GetComponentsInChildren", "GetComponentsInParent", "FindObjectsOfType", "FindObjectsByType", "LoadAll", "ConvertObjects"};
Met *ctorVacio(T *t) { Def *d = defDe(t); return d ? d->metodo(".ctor", 0) : nullptr; }
bool cumple(T *a, const char *itf) { if (a->f != F_CLASE && a->f != F_PRIM) return false; for (T *i : itfsDe(a)) if (i->f == F_CLASE && i->a.size() == 1 && i->a[0] == a && i->d->es(itf)) return true; return false; }
// Tablas con enteros como clave: donde estan sus piezas, para ir directo a ellas (corre.cpp).
bool tablaEntera(Fun *f, const std::string &c) {
    if (f->original || c != "System.Collections.Generic.Dictionary`2" || !(f->t->a[0]->es(P_I4) || f->t->a[0]->es(P_U4))) return false;
    const bool busca = !strcmp(f->m->nombre, "FindEntry"); if (!busca && strcmp(f->m->nombre, "TryInsert")) return false;
    Dicc d{}; int hay = 0; Info *i = info(f->t); dispone(i); T *en = nullptr;
    for (auto &x : i->cam) { const char *n = x.c->nombre; uint32_t *q = !strcmp(n, "_buckets") ? &d.cubos : !strcmp(n, "_entries") ? &d.entradas : !strcmp(n, "_count") ? &d.cuenta : !strcmp(n, "_freeCount") ? &d.libres : !strcmp(n, "_version") ? &d.version : !strcmp(n, "_comparer") ? &d.compara : nullptr; if (q) { *q = x.o; hay++; } if (q == &d.entradas) en = x.t->e; }
    if (hay != 6 || !en) return false;
    Info *j = info(en); dispone(j); d.tam = j->tam;
    for (auto &x : j->cam) { const char *n = x.c->nombre; uint32_t *q = !strcmp(n, "hashCode") ? &d.codigo : !strcmp(n, "next") ? &d.sig : !strcmp(n, "key") ? &d.clave : !strcmp(n, "value") ? &d.valor : nullptr; if (q) { *q = x.o; hay++; } }
    if (hay != 10) return false;
    d.tv = tamEn(f->t->a[1]); f->dic = new Dicc(d); f->salto = usa(f->t, f->m, f->ma, true); f->tipo = busca ? F_BUSCA : F_METE; return true;
}
// Metodos que la biblioteca original resuelve mirando los tipos en marcha.
bool especial(Fun *f, const std::string &c) {
    const char *n = f->m->nombre; auto crea = [&](T *t) { Met *k = ctorVacio(t); if (!k) return false; f->tipo = F_CREA; f->x = t; f->salto = usa(t, k, {}); instancia(t); return true; };
    if (c == "System.Collections.Generic.EqualityComparer`1" && !strcmp(n, "CreateComparer")) return crea(hazClase(def(cumple(f->t->a[0], "System.IEquatable`1") ? "System.Collections.Generic.GenericEqualityComparer`1" : "System.Collections.Generic.ObjectEqualityComparer`1", "mscorlib"), f->t->a));
    if (c == "System.Collections.Generic.Comparer`1" && !strcmp(n, "CreateComparer")) return crea(hazClase(def(cumple(f->t->a[0], "System.IComparable`1") ? "System.Collections.Generic.GenericComparer`1" : "System.Collections.Generic.ObjectComparer`1", "mscorlib"), f->t->a));
    if (c == "System.Collections.Generic.ArraySortHelper`1" && !strcmp(n, "CreateArraySortHelper")) return crea(f->t);
    if (c == "System.Activator" && !strcmp(n, "CreateInstance") && !f->ma.empty()) { if (info(f->ma[0])->k == K_O) return crea(f->ma[0]); f->tipo = F_CEROS; return true; }
    if (c == "System.Array" && (!strcmp(n, "GetGenericValueImpl") || !strcmp(n, "SetGenericValueImpl"))) { f->tipo = *n == 'G' ? F_GETGEN : F_SETGEN; f->x = f->ma[0]; dispone(info(f->x)); return true; }
    if (c == "System.Linq.Enumerable" && !strcmp(n, "Select") && f->m->pars[1]->f == F_CLASE && f->m->pars[1]->d->es("System.Func`2")) {
        T *t = hazClase(def("System.Linq.Enumerable/SelectEnumerableIterator`2", "System.Core"), f->ma); f->tipo = F_ELIGE; f->x = t; f->salto = usa(t, t->d->metodo(".ctor"), {}); instancia(t); return true;
    }
    return false;
}
}  // namespace

const void *datoFijo(Cam *c) {   // copia alineada de los datos que acompanan a un campo
    static std::unordered_map<Cam *, void *> l; void *&p = l[c]; if (p) return p;
    Asm *a = c->de->a; T *t = tipoCampo(c); const uint32_t n = t->f == F_PRIM ? info(t)->tam : t->d->tam; p = malloc(n + 8); memcpy(p, &a->b[a->off(a->rvas[c->fila])], n); return p;
}
struct ClaveF { T *t; Met *m; bool o; Ts ma; bool operator==(const ClaveF &x) const { return t == x.t && m == x.m && o == x.o && ma == x.ma; } };
struct HashF { size_t operator()(const ClaveF &k) const { size_t h = (size_t)k.t * 31 ^ (size_t)k.m * 17 ^ k.o; for (T *x : k.ma) h = h * 1000003 ^ (size_t)x; return h ^ h >> 9; } };
Fun *usa(T *t, Met *m, const Ts &ma, bool original) {
    static std::unordered_map<ClaveF, Fun *, HashF> l; Fun *&f = l[{t, m, original, ma}]; if (f) return f;
    f = new Fun(); f->t = t; f->m = m; f->ma = ma; f->original = original; Def *d = defDe(t); f->desempaca = d && d->esValor() && !m->estatico(); return f;
}
void prepara(Fun *f) {
    if (f->tipo != F_SIN || f->enMarcha) return;
    struct Marcha { Fun *f; Marcha(Fun *f) : f(f) { f->enMarcha = true; } ~Marcha() { f->enMarcha = false; } } marcha(f);
    static const bool ver = getenv("VERVM"); if (ver) { printf("prepara %s::%s\n", texto(f->t).c_str(), f->m->nombre); fflush(stdout); }
    const std::string antes = fallo; fallo.clear(); if (alPreparar) alPreparar(f);
    firma(f->m); Met *m = f->m; T *t = f->t; Def *d = defDe(t); const std::string c = d->completo(); funciones++;
    uint32_t n = !m->estatico(); for (T *p : m->pars) n += casillas(sustituye(p, t->a, f->ma));
    T *r = sustituye(m->ret, t->a, f->ma); f->nargs = (uint16_t)n; f->nret = (uint16_t)(r->es(P_VOID) ? 0 : casillas(r)); f->kret = info(r)->k; f->aret = info(r)->a;
    if (f->ma.size() == 1 && !strncmp(d->ns, "UnityEngine", 11)) for (const char *x : kListas) if (!strcmp(x, m->nombre)) instancia(hazDe(F_SZ, f->ma[0]));
    auto lista = [&] { fallo = antes; };
    if (tablaEntera(f, c) || especial(f, c)) return lista();
    cargaSustitutos();
    if (!f->original && f->ma.empty() && strcmp(m->nombre, ".cctor")) { auto i = sustitutos.find(san(c) + "::" + m->nombre); if (i != sustitutos.end() && i->second.m != m) { f->tipo = F_SALTO; f->salto = usa(i->second.t, i->second.m, {}); return lista(); } }
    if (Nativa q = Hace::buscaNativa(t, m, f->ma)) { f->nat = q; for (T *x : t->a) f->extra.push_back(cl(x)); for (T *x : f->ma) f->extra.push_back(cl(x)); f->tipo = F_NAT; return lista(); }
    T *pd = padreDe(t); const bool deleg = (m->impl & 3) == 3 && pd && pd->f == F_CLASE && pd->d->es("System.MulticastDelegate");
    if (deleg && !strcmp(m->nombre, "Invoke")) { f->tipo = F_DELEG; return lista(); }
    bool corte = false; if (!d->interfaz()) for (const char *x : kCortes) if (!strncmp(c.c_str(), x, strlen(x))) corte = true;
    if (deleg || corte || (m->impl & 0x1000) || (m->impl & 3) || (m->flags & 0x2000) || !m->rva) { f->tipo = F_CEROS; f->nombre = new std::string(texto(t) + "::" + m->nombre); return lista(); }
    Hace h; h.f = f;
    if (h.haz()) { Op *o = (Op *)malloc(h.ops.size() * sizeof(Op)); std::copy(h.ops.begin(), h.ops.end(), o); f->ops = o; f->nops = (uint32_t)h.ops.size(); f->marco = (uint16_t)(h.tope + 2); operaciones += f->nops; f->tipo = F_IL;
#ifdef VMPILA
#define X(n) #n,
        static const char *const no[] = {VM_OPS(X)};
#undef X
        if (ver && getenv("VERVM")[0] == '2') for (uint32_t i = 0; i < f->nops; i++) printf("  %3u %-8s d%u a%u b%u m%lld (%u %u)\n", i, no[o[i].o], o[i].d, o[i].a, o[i].b, (long long)o[i].m.l, o[i].m.z.a, o[i].m.z.b);
#endif
    }
    else { f->tipo = F_CEROS; f->nombre = new std::string(texto(t) + "::" + m->nombre + " [" + fallo + "]"); }
    lista();
}
}
