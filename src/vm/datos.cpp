// Datos guardados de los guiones, copias, JSON, metodos buscados por nombre y lo que el motor llama de la logica.
#include <map>

#include "tipos.h"
#include "vm/vm.h"

struct ListaNet : Obj { Obj *datos; int32_t n, version; };  // System.Collections.Generic.List
namespace vm {
static bool conNs(const char *n, const char *p) { return !strncmp(n, p, strlen(p)); }
// Librerias donde buscar lo que el motor o las escenas nombran sin decir su libreria.
static const char *const kUnity[] = {"UnityEngine.CoreModule", "UnityEngine.UI", "UnityEngine.UIModule", "Unity.RenderPipelines.Universal.Runtime", "Unity.RenderPipelines.Core.Runtime", "UnityEngine.AudioModule", "UnityEngine.AnimationModule",
    "UnityEngine.Physics2DModule", "UnityEngine.PhysicsModule", "UnityEngine.ParticleSystemModule", "UnityEngine.TextRenderingModule"};
static const char *const kGuiones[] = {"Assembly-CSharp", "Assembly-CSharp-firstpass", "Unity.TextMeshPro", "UnityEngine.UI", "Unity.RenderPipelines.Universal.Runtime", "Unity.RenderPipelines.Core.Runtime", "Unity.InputSystem", "Unity.Localization",
    "Unity.ResourceManager", "Unity.Addressables"};
// Guiones de Unity que no se crean: raton, camaras del PC y efectos de imagen (la misma lista que SIN en tools/traduccion.sh).
static bool omitido(Def *d) {
    const std::string c = d->completo();
    for (const char *n : {"UnityEngine.EventSystems.EventSystem", "UnityEngine.InputSystem.UI.InputSystemUIInputModule", "UnityEngine.Rendering.Universal.UniversalAdditionalCameraData", "VolumeProfile", "UnityEngine.UI.Text"}) if (c == n) return true;
    return conNs(c.c_str(), "UnityEngine.Rendering.UI.");
}
Clase *claseUnity(const char *n) {
    for (const char *l : kUnity) if (Asm *a = carga(l)) for (Def *d : a->tipos) if (d && !d->dentro && conNs(d->ns, "UnityEngine") && !strcmp(d->nombre, n)) return instancia(simple(d));
    return nullptr;
}
Clase *claseGuion(const std::string &e, const std::string &n) {
    const std::string c = e.empty() ? n : e + "." + n;
    for (const char *l : kGuiones) if (Asm *a = carga(l)) if (Def *d = a->busca(c.c_str())) { T *t = simple(d); if (!omitido(d) && !d->ngen && (deriva(t, "UnityEngine.MonoBehaviour") || deriva(t, "UnityEngine.ScriptableObject"))) return instancia(t); }
    return nullptr;
}
bool esGuion(Clase *k) { T *t = tipoDe(k); if (t->f != F_CLASE || omitido(t->d) || !deriva(t, "UnityEngine.MonoBehaviour")) return false; instancia(t); return true; }
Clase *claseLista(Clase *e) { return instancia(hazDe(F_SZ, tipoDe(e))); }
static T *busca(const char *c) { for (const char *l : {"mscorlib", "UnityEngine.CoreModule", "UnityEngine.UI", "Unity.TextMeshPro", "Unity.RenderPipelines.Universal.Runtime", "Unity.RenderPipelines.Core.Runtime"}) if (Asm *a = carga(l)) if (Def *d = a->busca(c)) return simple(d); return nullptr; }
uint32_t posicion(const char *tipo, const char *campo) {
    T *t = busca(tipo); if (t) { t->d ? t->d->carga() : (void)0; Info *i = info(t); dispone(i); for (auto &c : i->cam) if (!strcmp(c.c->nombre, campo)) return c.o; }
    anota("FALTA el campo %s.%s", tipo, campo); return 0;
}
void *campoClase(const char *tipo, const char *campo) {
    T *t = busca(tipo); Def *d = defDe(t); d->carga(); char *b = nullptr; for (auto &c : d->cam) if (!strcmp(c.nombre, campo)) { Campo *x = estatico(t, &c, b); return b + x->o; }
    return nullptr;
}

// ---- metodos buscados por nombre ----
struct NombradoVM : Nombrado { T *t; Met *m; };
const Nombrado *buscaNombrado(Clase *k, const std::string &n) {
    static std::map<std::pair<Clase *, std::string>, NombradoVM *> l; auto i = l.find({k, n}); if (i != l.end()) return i->second;
    NombradoVM *&r = l[{k, n}]; r = nullptr;
    for (T *t = tipoDe(k); t && !r; t = padreDe(t)) { Def *d = defDe(t); d->carga(); for (auto &m : d->met) if (!m.estatico() && !m.ngen && n == m.nombre) { firma(&m); if (m.pars.size() > 1) continue; r = new NombradoVM(); r->k = cl(t); r->nombre = m.nombre; r->pars = (int)m.pars.size(); r->t = t; r->m = &m; break; } }
    return r;
}
void llamaNombrado(const Nombrado *n, Obj *o, Obj *a) {
    const NombradoVM *v = (const NombradoVM *)n; Met *m = v->m; nn(o); uint64_t F[64] = {}; memcpy(F, &o, sizeof o); int c = 1;
    if (m->pars.size()) { T *p = sustituye(m->pars[0], v->t->a, {}); Info *i = info(p); if (i->k == K_O) memcpy(F + 1, &a, sizeof a); else if (a) { if (i->a <= C_I16) { const void *q = caja(a); const int32_t x = i->a == C_U8 ? *(uint8_t *)q : i->a == C_I8 ? *(int8_t *)q : i->a == C_U16 ? *(uint16_t *)q : *(int16_t *)q; memcpy(F + 1, &x, 4); } else memcpy(F + 1, caja(a), i->tam); } c += (int)casillas(p); }
    llama(m->virt() && !(m->flags & 0x20) ? o->k->vt[ranura(v->t, m)] : (void *)usa(v->t, m, {}), F, c, nullptr, 0);
}

// ---- datos de guiones ----
enum Ser : uint8_t { S_NADA, S_U8, S_I8, S_U16, S_I16, S_32, S_64, S_CAD, S_FIJA, S_LISTA, S_REF, S_CURVA, S_GRAD, S_MARGEN, S_COLOR, S_OBJ, S_VAL };
struct Paso { Ser que; Ser e; uint32_t o; T *t, *te; Clase *k, *ka; uint32_t te1; };   // un campo: que es, donde va y, si es una lista, que lleva dentro
struct Plan { std::vector<Paso> p; };
static bool integrado(T *t) { return t->f == F_CLASE && t->d->a->nombre == "UnityEngine.CoreModule" && t->d->esValor(); }
static bool esLista(T *t) { return t->f == F_CLASE && t->d->es("System.Collections.Generic.List`1"); }
static Ser claseSer(T *t) {
    if (t->f == F_CLASE && t->d->enumera()) t = baseEnum(t->d);
    if (t->f == F_PRIM) switch (t->prim) { case P_BOOL: case P_U1: return S_U8; case P_I1: return S_I8; case P_CHAR: case P_U2: return S_U16; case P_I2: return S_I16; case P_I4: case P_U4: case P_R4: return S_32; case P_I8: case P_U8: case P_R8: return S_64; case P_STRING: return S_CAD; default: return S_NADA; }
    if (t->f == F_SZ) return S_FIJA;
    if (t->f != F_CLASE) return S_NADA;
    if (esLista(t)) return S_LISTA;
    if (deriva(t, "UnityEngine.Object")) return S_REF;
    if (t->d->es("UnityEngine.AnimationCurve")) return S_CURVA;
    if (t->d->es("UnityEngine.Gradient")) return S_GRAD;
    if (t->d->es("UnityEngine.RectOffset")) return S_MARGEN;
    if (t->d->es("UnityEngine.Color32")) return S_COLOR;
    if (t->d->interfaz() || t->d->abstracto() || (conNs(t->d->ns, "System") && !integrado(t)) || !(t->d->flags & 0x2000 || integrado(t)) || deriva(t, "System.Delegate")) return S_NADA;
    return t->d->esValor() ? S_VAL : S_OBJ;
}
static std::vector<T *> cadena(T *t) {
    std::vector<T *> c; for (T *x = t; x; x = padreDe(x)) { Def *d = defDe(x); if (d->es("UnityEngine.MonoBehaviour") || d->es("UnityEngine.ScriptableObject") || d->es("System.Object") || d->es("System.ValueType")) break; c.insert(c.begin(), x); }
    return c;
}
static bool seGuarda(T *t, Cam *c, bool json) {  // el mismo criterio que Unity
    Asm *a = c->de->a; if (c->flags & 0xa0 || a->atributo(4, c->fila, "System.NonSerializedAttribute")) return false;
    return (c->flags & 7) == 6 || a->atributo(4, c->fila, "UnityEngine.SerializeField") || (!json && integrado(t));
}
static const Plan *plan(T *t) {
    static std::unordered_map<T *, Plan *> l; Plan *&p = l[t]; if (p) return p;
    Plan *q = p = new Plan();
    for (T *x : cadena(t)) { Info *i = info(x); dispone(i); for (auto &c : i->cam) {
        if (!seGuarda(x, c.c, false)) continue;
        Paso s{claseSer(c.t), S_NADA, c.o, c.t, nullptr, nullptr, nullptr, 0}; if (s.que == S_NADA) continue;
        if (s.que == S_FIJA || s.que == S_LISTA) { s.te = c.t->f == F_SZ ? c.t->e : c.t->a[0]; s.e = claseSer(s.te); if (s.e == S_NADA || s.e == S_FIJA || s.e == S_LISTA) continue; Info *e = info(s.te); dispone(e); s.te1 = e->k == K_O ? sizeof(void *) : e->tam; s.ka = instancia(hazDe(F_SZ, s.te)); if (s.que == S_LISTA) s.k = instancia(c.t); }
        else if (s.que == S_REF) s.k = cl(c.t); else if (s.que >= S_CURVA && s.que <= S_MARGEN) s.k = instancia(c.t);
        q->p.push_back(s);
    } }
    return q;
}
static void lee(T *t, char *o, Des &r);
static void uno(Ser q, T *t, Clase *k, char *d, Des &r, bool suelto) {
    switch (q) {
        case S_U8: case S_I8: *(uint8_t *)d = r.u8(); if (suelto) r.al(); break;
        case S_U16: case S_I16: { const uint16_t v = r.u16(); memcpy(d, &v, 2); if (suelto) r.al(); break; }
        case S_32: case S_COLOR: { const int32_t v = r.i32(); memcpy(d, &v, 4); break; }
        case S_64: { const int64_t v = r.i64(); memcpy(d, &v, 8); break; }
        case S_CAD: *(Obj **)d = r.cad(); break;
        case S_REF: *(Obj **)d = r.ref(k ? k : cl(t)); break;
        case S_CURVA: *(Obj **)d = r.curva(k ? k : instancia(t)); break;
        case S_GRAD: *(Obj **)d = r.gradiente(k ? k : instancia(t)); break;
        case S_MARGEN: *(Obj **)d = r.margen(k ? k : instancia(t)); break;
        case S_VAL: lee(t, d, r); break;
        case S_OBJ: { Clase *z = instancia(t); Obj *x = nuevo(z); construye(z, x); lee(t, (char *)x, r); *(Obj **)d = x; break; }
        default: break;
    }
}
static void lee(T *t, char *o, Des &r) {
    for (const Paso &s : plan(t)->p) {
        char *d = o + s.o; if (s.que != S_FIJA && s.que != S_LISTA) { uno(s.que, s.t, s.k, d, r, true); continue; }
        const int n = r.cuenta(); Arr *a = (Arr *)nuevo_arr(s.ka, n); Clase *ke = s.e == S_REF ? s.ka->elem : nullptr; for (int i = 0; i < n; i++) uno(s.e, s.te, ke, a->d() + (size_t)i * s.te1, r, false);
        if (s.e <= S_I16) r.al();
        if (s.que == S_FIJA) *(Obj **)d = a; else { ListaNet *l = (ListaNet *)nuevo(s.k); l->datos = a; l->n = n; *(Obj **)d = l; }
    }
}
void lee(Clase *k, void *o, Des &r) { lee(tipoDe(k), (char *)o, r); }
static void copia(T *t, char *o, const char *v, Cop &r);
static void copiaUno(Ser q, T *t, char *d, const char *v, Cop &r) {
    switch (q) {
        case S_U8: case S_I8: *d = *v; break;
        case S_U16: case S_I16: memcpy(d, v, 2); break;
        case S_32: case S_COLOR: memcpy(d, v, 4); break;
        case S_64: memcpy(d, v, 8); break;
        case S_CAD: *(Obj **)d = *(Obj *const *)v; break;
        case S_REF: *(Obj **)d = r.ref(*(Obj *const *)v); break;
        case S_CURVA: case S_GRAD: case S_MARGEN: *(Obj **)d = r.nativo(*(Obj *const *)v); break;
        case S_VAL: copia(t, d, v, r); break;
        case S_OBJ: { Clase *z = instancia(t); Obj *x = nuevo(z), *w = *(Obj *const *)v; construye(z, x); if (w) copia(t, (char *)x, (const char *)w, r); *(Obj **)d = x; break; }
        default: break;
    }
}
static void copia(T *t, char *o, const char *v, Cop &r) {
    for (const Paso &s : plan(t)->p) {
        char *d = o + s.o; const char *w = v + s.o; if (s.que != S_FIJA && s.que != S_LISTA) { copiaUno(s.que, s.t, d, w, r); continue; }
        Obj *b = *(Obj *const *)w; Arr *c = s.que == S_FIJA ? (Arr *)b : b ? (Arr *)((ListaNet *)b)->datos : nullptr; const int n = !b ? 0 : s.que == S_FIJA ? c->n : ((ListaNet *)b)->n;
        Arr *a = (Arr *)nuevo_arr(s.ka, n); for (int i = 0; i < n; i++) copiaUno(s.e, s.te, a->d() + (size_t)i * s.te1, c->d() + (size_t)i * s.te1, r);
        if (s.que == S_FIJA) *(Obj **)d = a; else { ListaNet *l = (ListaNet *)nuevo(s.k); l->datos = a; l->n = n; *(Obj **)d = l; }
    }
}
void copia(Clase *k, void *o, void *de, Cop &r) { copia(tipoDe(k), (char *)o, (const char *)de, r); }

// ---- JSON ----
static int tipoJson(T *t, Clase *&k) {
    k = nullptr; if (t->f == F_CLASE && t->d->enumera()) t = baseEnum(t->d);
    if (t->f == F_PRIM) switch (t->prim) { case P_BOOL: case P_U1: return 1; case P_I4: case P_U4: return 2; case P_I8: case P_U8: return 3; case P_R4: return 4; case P_R8: return 5; case P_STRING: return 6; default: return 0; }
    if (t->f == F_CLASE && t->d->flags & 0x2000 && !deriva(t, "UnityEngine.Object") && !t->d->abstracto() && !conNs(t->d->ns, "System")) { k = instancia(t); return t->d->esValor() ? 8 : 7; }
    return 0;
}
const ClaseSer *ser(Clase *k) {
    static std::unordered_map<Clase *, ClaseSer *> l; auto i = l.find(k); if (i != l.end()) return i->second;
    std::vector<CampoSer> v;
    for (T *x : cadena(tipoDe(k))) { Info *n = info(x); dispone(n); for (auto &c : n->cam) {
        if (!seGuarda(x, c.c, true)) continue;
        T *e = c.t->f == F_SZ ? c.t->e : esLista(c.t) ? c.t->a[0] : nullptr; Clase *ke; const int q = tipoJson(e ? e : c.t, ke); if (!q) continue;
        if (e) v.push_back({c.c->nombre, (uint16_t)c.o, (uint8_t)(c.t->f == F_SZ ? 9 : 10), (uint8_t)q, ke, instancia(c.t), instancia(hazDe(F_SZ, e))}); else v.push_back({c.c->nombre, (uint16_t)c.o, (uint8_t)q, 0, ke, nullptr, nullptr});
    } }
    CampoSer *p = (CampoSer *)malloc(v.size() * sizeof(CampoSer) + 1); std::copy(v.begin(), v.end(), p); return l[k] = new ClaseSer{k, p, (int)v.size()};
}
static void *publico(const char *tipo, const char *lib, const char *met) { Def *d = def(tipo, lib); Met *m = d ? d->metodo(met) : nullptr; if (!m) { anota("FALTA %s::%s", tipo, met); return nullptr; } return usa(simple(d), m, {}); }
}  // namespace vm
#define PUBLICO(t, l, m) static void *const f = vm::publico(t, l, m); if (f)
void x_entrada() { PUBLICO("UnityEngine.InputSystem.InputSystem", "Unity.InputSystem", "Actualiza") logica<void>(f); }
void x_lienzos() { PUBLICO("UnityEngine.Canvas", "UnityEngine.UIModule", "SendWillRenderCanvases") logica<void>(f); }
void x_medidas(Obj *o) { PUBLICO("UnityEngine.RectTransform", "UnityEngine.CoreModule", "SendReapplyDrivenProperties") logica<void>(f, o); }
void x_escena(V_UnityEngine_SceneManagement_Scene s, int32_t m) { PUBLICO("UnityEngine.SceneManagement.SceneManager", "UnityEngine.CoreModule", "Internal_SceneLoaded") logica<void>(f, s, m); }
void x_entraEstado(Obj *o, Obj *a, V_UnityEngine_AnimatorStateInfo i, int32_t c) { PUBLICO("Vita.Estados", "VitaPuente", "Entra") logica<void>(f, o, a, i, c); }
void x_saleEstado(Obj *o, Obj *a, V_UnityEngine_AnimatorStateInfo i, int32_t c) { PUBLICO("Vita.Estados", "VitaPuente", "Sale") logica<void>(f, o, a, i, c); }
int32_t x_bot(int32_t a, int32_t b) { PUBLICO("Vita.Bot", "VitaBot", "Paso") return logica<int32_t>(f, a, b); return -1; }
