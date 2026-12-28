// Tipos en marcha: tamanos, tablas de metodos, interfaces y descriptores que usa el motor (Clase).
#include <algorithm>
#include <map>

#include "vm/vm.h"
#include "tipos.h"

namespace vm {
static const Clas kClas[P_N] = {K_I4, K_I4, K_I4, K_I4, K_I4, K_I4, K_I4, K_I4, K_I4, K_I8, K_I8, K_R4, K_R8, K_O, K_P, K_P, K_P, K_O};
static const Acc kAcc[P_N] = {C_N, C_U8, C_U16, C_I8, C_U8, C_I16, C_U16, C_32, C_32, C_64, C_64, C_F, C_D, C_P, C_P, C_P, C_P, C_P};
static const uint8_t kTam[C_N] = {1, 1, 2, 2, 4, 8, 4, 8, 0};
T *baseEnum(Def *d) { d->carga(); for (auto &c : d->cam) if (!c.estatico()) return tipoCampo(&c); return prim(P_I4); }
T *padreDe(T *t) {
    if (t->f == F_SZ || t->f == F_MD) return simple(defDe(t));
    Def *d = defDe(t); T *p = d ? d->padre() : nullptr; return p ? sustituye(p, t->a, {}) : nullptr;
}
bool deriva(T *t, const char *c) { while (t) { Def *d = defDe(t); if (!d) return false; if (d->es(c)) return true; t = padreDe(t); } return false; }
Info *info(T *t) {
    if (t->i) return t->i;
    Info *i = t->i = new Info(); i->t = t; i->k = K_O; i->a = C_P; i->tam = i->al = sizeof(void *);
    if (t->f == F_PRIM) { i->k = kClas[t->prim]; i->a = kAcc[t->prim]; i->tam = i->al = i->a == C_N ? 0 : kTam[i->a]; if (t->prim == P_VOID) i->al = 1; }
    else if (t->f == F_PTR || t->f == F_REF || t->f == F_FN) i->k = K_P;
    else if (t->f == F_CLASE && t->d->esValor()) {
        if (t->d->enumera()) { Info *b = info(baseEnum(t->d)); i->k = b->k; i->a = b->a; i->tam = b->tam; i->al = b->al; }
        else { i->k = K_V; i->a = C_S; dispone(i); }
    } else if (t->f == F_VAR || t->f == F_MVAR) falla("tipo generico sin resolver");
    return i;
}
static uint32_t sube(uint32_t v, uint32_t a) { return (v + a - 1) & ~(a - 1); }
static bool prop(Def *d) { return d->a->nombre == "mscorlib"; }
// Misma colocacion que haria el compilador con «struct Hija : Madre»: los campos siguen a los de la madre.
void dispone(Info *i) {
    if (i->hecho) return;
    i->hecho = true; T *t = i->t; Def *d = defDe(t); if (!d) return;
    const bool val = i->k != K_O; uint32_t p = 0, al = 1;
    if (!val) {
        p = sizeof(Obj); al = alignof(Obj);
        if (T *m = padreDe(t)) { Info *q = info(m); dispone(q); p = q->util; al = std::max(al, q->al); i->refs = q->refs; }
    }
    const uint32_t P = sizeof(void *);
    if (!val && prop(d)) {
        const bool deleg = d->es("System.Delegate"), tip = d->es("System.Type"), arr = d->es("System.Array");
        if (deleg) { p = sube(p, P); i->refs.push_back((uint16_t)(p + P)); i->refs.push_back((uint16_t)(p + 2 * P)); p += 3 * P + 4; al = std::max(al, P); }
        if (tip) { p = sube(p, P) + P; al = std::max(al, P); }
        if (arr) p += 8;
        if (deleg || tip || arr || d->es("System.MulticastDelegate")) { i->util = p; i->al = al; i->tam = sube(p, al); return; }
    }
    if (t->f == F_PRIM && val) { d->carga(); for (auto &c : d->cam) if (!c.estatico()) i->cam.push_back({&c, t, 0}); return; }
    if (t->f == F_SZ || t->f == F_MD) { i->tam = 0; return; }
    if (t->f == F_CLASE && val && i->k != K_V) { d->carga(); for (auto &c : d->cam) if (!c.estatico()) i->cam.push_back({&c, tipoCampo(&c), 0}); return; }
    d->carga(); const bool expl = (d->flags & 0x18) == 0x10; uint32_t fin = p; bool hay = false;
    for (auto &c : d->cam) {
        if (c.estatico()) continue;
        T *f = sustituye(tipoCampo(&c), t->a, {}); Info *q = info(f); const uint32_t tm = q->k == K_O ? P : q->tam, a = q->k == K_O ? P : std::max(1u, q->al); uint32_t o;
        if (expl) { auto z = d->a->offsets.find(c.fila); o = sube(z == d->a->offsets.end() ? 0 : z->second, a) + (val ? 0 : 0); }
        else o = sube(fin, a);
        i->cam.push_back({&c, f, o}); fin = std::max(fin, o + tm); al = std::max(al, a); hay = true;
        if (q->k == K_O) i->refs.push_back((uint16_t)o); else if (q->k == K_V) for (uint16_t r : q->refs) i->refs.push_back((uint16_t)(o + r));
    }
    if (val && !hay) fin = std::max(1u, d->tam);
    i->al = al; i->util = val ? sube(fin, al) : fin; i->tam = sube(fin, al);
}
Campo *campoDe(T *t, Cam *c) { Info *i = info(t); dispone(i); for (auto &x : i->cam) if (x.c == c) return &x; return nullptr; }

// ---- jerarquia ----
const Ts &itfsDe(T *t) {
    Info *i = info(t); if (i->conItf) return i->itf;
    i->conItf = true; Ts r;
    if (t->f == F_SZ) for (const char *n : {"IList`1", "ICollection`1", "IEnumerable`1", "IReadOnlyList`1", "IReadOnlyCollection`1"}) if (Def *d = def((std::string("System.Collections.Generic.") + n).c_str(), "mscorlib")) r.push_back(hazClase(d, {t->e}));
    auto pon = [&](T *x) { if (std::find(r.begin(), r.end(), x) == r.end()) r.push_back(x); };
    for (T *x = t; x; x = padreDe(x)) { Def *d = defDe(x); if (!d) break; for (T *y : d->itfs()) { y = sustituye(y, x->a, {}); pon(y); const Ts s = itfsDe(y); for (T *z : s) pon(z); } }
    return i->itf = r;
}
static Hueco hueco(T *t, Met *m) {
    firma(m); Hueco h{m->nombre, m->ngen, nullptr, sustituye(m->ret, t->a, {}), t, m, {}};
    for (T *p : m->pars) h.propios.push_back(sustituye(p, t->a, {}));
    return h;
}
static bool igual(const Hueco &a, const Hueco &b) { return a.ngen == b.ngen && a.ret == b.ret && !strcmp(a.nombre, b.nombre) && a.propios == b.propios; }
const std::vector<Hueco> &tabla(T *t) {
    Info *i = info(t); if (i->conVt) return i->vt;
    i->conVt = true; std::vector<Hueco> r; if (T *p = padreDe(t)) r = tabla(p);
    if (t->f != F_SZ && t->f != F_MD) if (Def *d = defDe(t)) {
        d->carga();
        for (auto &m : d->met) {
            if (!m.virt() || m.estatico()) continue;
            Hueco h = hueco(t, &m); bool puesto = false;
            if (!m.nuevo()) for (int j = (int)r.size() - 1; j >= 0 && !puesto; j--) if (igual(r[j], h)) { r[j] = h; puesto = true; }
            if (!puesto) r.push_back(h);
        }
        for (auto &x : d->impls()) if (!defDe(x.it)->interfaz()) { Hueco h = hueco(sustituye(x.it, t->a, {}), x.decl); for (auto &y : r) if (igual(y, h)) { y.t = t; y.m = x.cuerpo; } }
    }
    return i->vt = std::move(r);
}
int ranura(T *t, Met *m) {
    Def *d = defDe(t); if (d->interfaz()) return (int)(m - d->met.data());
    const Hueco h = hueco(t, m); auto &v = tabla(t); for (int j = (int)v.size() - 1; j >= 0; j--) if (igual(v[j], h)) return j;
    falla("ranura de " + nombreMet(m)); return 0;
}
bool implItf(T *t, T *it, Met *im, T *&rt, Met *&rm, Ts &ma) {
    ma.clear(); const Hueco k = hueco(it, im);
    if (t->f == F_SZ && !it->a.empty() && !strcmp(it->d->ns, "System.Collections.Generic")) {
        Def *ar = defDe(t); ar->carga(); const char *n = it->d->nombre;
        const std::string q = std::string("InternalArray__") + (!strcmp(n, "ICollection`1") ? "ICollection_" : !strcmp(n, "IReadOnlyList`1") ? "IReadOnlyList_" : !strcmp(n, "IReadOnlyCollection`1") ? "IReadOnlyCollection_" : !strcmp(n, "IEnumerable`1") ? "IEnumerable_" : "") + im->nombre;
        for (auto &m : ar->met) if (q == m.nombre) { firma(&m); rt = simple(ar); rm = &m; if (m.ngen) ma = {t->e}; return true; }
    }
    for (T *x = t; x; x = padreDe(x)) for (auto &p : defDe(x)->impls()) if (p.decl == im && sustituye(p.it, x->a, {}) == it) { rt = x; rm = p.cuerpo; return true; }
    for (T *x = t; x; x = padreDe(x)) { Def *d = defDe(x); d->carga(); for (auto &m : d->met) if (m.virt() && m.publico() && !strcmp(m.nombre, im->nombre) && igual(hueco(x, &m), k)) { rt = x; rm = &m; return true; } }
    if (!im->abstracto() && im->rva && !im->estatico()) { rt = it; rm = im; return true; }
    return false;
}

// ---- descriptores ----
struct ClaseVM : Clase { T *t; };
T *tipoDe(Clase *k) { return ((ClaseVM *)k)->t; }
static const char *guarda(const std::string &s) { char *p = (char *)malloc(s.size() + 1); memcpy(p, s.c_str(), s.size() + 1); return p; }
static std::string san(std::string s) { for (char &c : s) if (!isalnum((uint8_t)c) && c != '_') c = '_'; return s; }
// Clases que el motor nombra directamente: su sitio es fijo.
#define FIJA(n) } vm::ClaseVM fija_##n; Clase &K_##n = fija_##n; namespace vm {
FIJA(System_String) FIJA(System_Object) FIJA(System_RuntimeType) FIJA(System_Collections_IEnumerator) FIJA(UnityEngine_Coroutine) FIJA(TMPro_TMP_Text) FIJA(System_UInt16) FIJA(System_Text_UTF8Encoding) FIJA(System_Byte) FIJA(object_arr)
static const struct { const char *n; ClaseVM *k; } kFijas[] = {{"string", &fija_System_String}, {"object", &fija_System_Object}, {"System.RuntimeType", &fija_System_RuntimeType}, {"System.Collections.IEnumerator", &fija_System_Collections_IEnumerator},
    {"UnityEngine.Coroutine", &fija_UnityEngine_Coroutine}, {"TMPro.TMP_Text", &fija_TMPro_TMP_Text}, {"u2", &fija_System_UInt16}, {"System.Text.UTF8Encoding", &fija_System_Text_UTF8Encoding}, {"u1", &fija_System_Byte}, {"object[]", &fija_object_arr}};
void inicia() { for (auto &f : kFijas) if (!f.k->nombre) { const std::string n = f.n; const bool l = n == "object[]"; T *t = l ? hazDe(F_SZ, prim(P_OBJECT)) : n == "string" ? prim(P_STRING) : n == "object" ? prim(P_OBJECT) : n == "u1" ? prim(P_U1) : n == "u2" ? prim(P_U2) : nullptr; for (const char *a : {"mscorlib", "UnityEngine.CoreModule", "Unity.TextMeshPro"}) if (!t) if (Def *d = def(f.n, a)) t = simple(d); if (t) instancia(t); } }
static const char *const kMensajes[] = {"Awake", "OnEnable", "Start", "FixedUpdate", "Update", "LateUpdate", "OnDisable", "OnDestroy", "OnBeforeTransformParentChanged", "OnTransformParentChanged", "OnTransformChildrenChanged",
    "OnRectTransformDimensionsChange", "OnCanvasHierarchyChanged", "OnCanvasGroupChanged", "OnDidApplyAnimationProperties"};
Met *cctorDe(T *t) { Def *d = defDe(t); return d ? d->metodo(".cctor") : nullptr; }
Clase *cl(T *t) {
    Info *i = info(t); if (i->kl) return i->kl;
    ClaseVM *k = nullptr; const std::string n = texto(t);
    for (auto &f : kFijas) if (n == f.n) k = f.k;
    if (!k) k = new ClaseVM();
    i->kl = k; k->t = t; k->gen = "";
    if (t->abierto || t->f == F_PTR || t->f == F_REF || t->f == F_FN) { k->nombre = guarda(n); k->ns = ""; return k; }
    Def *d = defDe(t); const bool lista = t->f == F_SZ || t->f == F_MD, val = i->k != K_O && !lista, en = t->f == F_CLASE && d->enumera();
    k->nombre = lista ? guarda(n.substr(n.rfind('.') == std::string::npos ? 0 : n.rfind('.') + 1)) : d->nombre; k->ns = d->ns;
    if (T *p = padreDe(t)) k->padre = cl(p);
    k->elem = lista ? cl(t->e) : en ? cl(baseEnum(d)) : nullptr;
    if (!d->interfaz() && !lista && !t->es(P_VOID)) { dispone(i); k->tam = i->tam; }
    k->flags = (val ? 1 : 0) | (d->interfaz() ? 2 : 0) | (en ? 4 : 0) | (lista ? 8 : 0) | (d->abstracto() ? 16 : 0);
    if (!lista && !d->interfaz() && !(val && i->k != K_V) && !i->refs.empty()) { k->refs = i->refs.data(); k->nrefs = (int)i->refs.size(); }
    if (!t->a.empty()) { Clase **a = (Clase **)malloc(t->a.size() * sizeof(Clase *)); for (size_t j = 0; j < t->a.size(); j++) a[j] = cl(t->a[j]); k->args = a; k->nargs = (int)t->a.size(); k->gen = guarda(san(d->a->nombre + d->completo())); }
    if (en) { d->carga(); std::vector<Valor> v; for (auto &c : d->cam) { long long x; if (c.literal() && d->a->constante(c.fila, x)) v.push_back({c.nombre, x}); } Valor *p = (Valor *)malloc(v.size() * sizeof(Valor) + 1); std::copy(v.begin(), v.end(), p); k->en = p; k->nen = (int)v.size(); }
    if (!lista) {
        if (Met *m = cctorDe(t)) k->cctor = (void (*)())usa(t, m, {});
        if (!val && !d->interfaz()) if (Met *m = d->metodo(".ctor", 0)) k->ctor = (void (*)(Obj *))usa(t, m, {});
    }
    return k;
}
Clase *instancia(T *t) {
    Info *i = info(t); Clase *k = cl(t);
    if (i->inst || t->abierto || t->f == F_PTR || t->f == F_REF || t->f == F_FN) return k;
    i->inst = true; Def *d = defDe(t);
    if (d->interfaz()) { const Ts it = itfsDe(t); Itf *l = (Itf *)calloc(it.size() + 1, sizeof(Itf)); for (size_t j = 0; j < it.size(); j++) l[j].k = cl(it[j]); k->itf = l; k->nitf = (int)it.size(); return k; }
    if (T *p = padreDe(t)) instancia(p);
    const std::vector<Hueco> v = tabla(t); void **vt = (void **)malloc(v.size() * sizeof(void *) + 1);
    for (size_t j = 0; j < v.size(); j++) vt[j] = v[j].m->abstracto() ? nullptr : usa(v[j].t, v[j].m, {});
    k->vt = vt; k->nvt = (int)v.size();
    const Ts it = itfsDe(t); Itf *l = (Itf *)calloc(it.size() + 1, sizeof(Itf));
    for (size_t j = 0; j < it.size(); j++) {
        l[j].k = cl(it[j]); Def *q = defDe(it[j]); q->carga(); if (it[j]->abierto) continue;
        void **f = (void **)calloc(q->met.size() + 1, sizeof(void *)); bool hay = false; T *rt; Met *rm; Ts ma;
        for (size_t z = 0; z < q->met.size(); z++) if (implItf(t, it[j], &q->met[z], rt, rm, ma) && !rm->abstracto()) { f[z] = usa(rt, rm, ma); hay = true; }
        if (hay) l[j].t = f; else free(f);
    }
    k->itf = l; k->nitf = (int)it.size();
    if (!d->abstracto() && deriva(t, "UnityEngine.MonoBehaviour")) {
        std::vector<Mensaje> ms;
        for (int n = 0; n < 15; n++) for (T *x = t; x; x = padreDe(x)) {
            Def *e = defDe(x); e->carga(); Met *h = nullptr; for (auto &m : e->met) if (!m.estatico() && !m.ngen && !strcmp(m.nombre, kMensajes[n])) { firma(&m); if (m.pars.empty()) { h = &m; break; } }
            if (h && !h->abstracto()) { ms.push_back({n, !h->ret->es(P_VOID), usa(x, h, {})}); break; }
        }
        Mensaje *p = (Mensaje *)malloc(ms.size() * sizeof(Mensaje) + 1); std::copy(ms.begin(), ms.end(), p); k->msg = p; k->nmsg = (int)ms.size();
    }
    return k;
}

// ---- campos de la clase (estaticos) ----
static std::vector<Info *> conEst;
Campo *estatico(T *t, Cam *c, char *&base) {
    Info *i = info(t);
    if (!i->conEst) {
        i->conEst = true; Def *d = defDe(t); d->carga(); uint32_t p = 0;
        for (auto &x : d->cam) if (x.estatico() && !x.literal()) { T *f = sustituye(tipoCampo(&x), t->a, {}); Info *q = info(f); const bool o = q->k == K_O; p = sube(p, o ? (uint32_t)sizeof(void *) : std::max(1u, q->al)); i->estCam.push_back({&x, f, p}); p += o ? (uint32_t)sizeof(void *) : q->tam; }
        i->est = (char *)calloc(1, p + 8); conEst.push_back(i); cl(t);
    }
    base = i->est; for (auto &x : i->estCam) if (x.c == c) return &x;
    return nullptr;
}
void marcaEstaticos() {
    for (Info *i : conEst) for (auto &c : i->estCam) { Info *q = info(c.t); if (q->k == K_O) marca(*(Obj **)(i->est + c.o)); else if (q->k == K_V) for (uint16_t r : q->refs) marca(*(Obj **)(i->est + c.o + r)); }
}
}
