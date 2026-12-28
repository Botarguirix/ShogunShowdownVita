// Nucleo: memoria, textos, tipos, excepciones y las funciones internas de la biblioteca .NET.
#include <cstdio>
#include <cstdlib>
#include <cstddef>
#include <map>
#include <set>
#include <vector>

#include "tipos.h"

#ifdef MAQUINA
namespace vm { void llamaCctor(void *f); void marcaEstaticos(); void completa(Clase *k); void **vacio(); void iniciaVM(); }
#else
extern const uint16_t lit_texto[]; extern const uint32_t lit_pos[];
extern const Raices raices[]; extern const int raices_n;
#endif
Obj *crea_exc(int c, Obj *m);

static_assert(offsetof(O_System_String, f__firstChar) == offsetof(Cad, c), "disposicion de textos");
static_assert(sizeof(O_System_Array) == sizeof(Arr), "disposicion de listas");
static_assert(offsetof(O_System_Delegate, est) == offsetof(Deleg, est), "disposicion de delegados");
static_assert(sizeof(Obj) % 8 == 0, "cabecera");

Marco *cima_exc;
Obj *exc_act;
Memoria memoria;
static std::vector<Obj *> todos, pila;
static bool barriendo;
static size_t leido, escrito;  // por donde va la limpieza a trozos

// ---- creacion ----
static Obj *aparta(Clase *k, size_t n, bool fijo = false) {
    Obj *o = (Obj *)calloc(1, n);
    if (!o) { anota("[RAM-bound] sin memoria para %s (%u bytes)", k->nombre, (unsigned)n); abort(); }
    o->k = k;
    if (fijo) o->marca = 1;  // permanente: ni se recorre ni se libera
    else if (barriendo) { o->marca = 1; todos.push_back(o); memoria.objetos++; memoria.bytes += n; memoria.desde += n; }  // nace a mitad de una limpieza: se queda
    else { todos.push_back(o); memoria.objetos++; memoria.bytes += n; memoria.desde += n; }
    return o;
}
Obj *nuevo(Clase *k) { return aparta(k, k->tam + (k->flags & 1 ? sizeof(Obj) : 0)); }
static size_t tamElem(Clase *k) { return k->elem->flags & 1 ? k->elem->tam : sizeof(Obj *); }
Obj *nuevo_arr(Clase *k, iptr n) {
    if (n < 0) lanza(E_DESBORDE);
    Arr *a = (Arr *)aparta(k, Arr::kCab + n * tamElem(k));
    a->n = (int32_t)n;
    return a;
}
Obj *nuevo_md(Clase *k, const int32_t *n, int dims) {
    size_t t = 1;
    for (int i = 0; i < dims; i++) { if (n[i] < 0) lanza(E_DESBORDE); t *= n[i]; }
    Arr *a = (Arr *)aparta(k, Arr::kCab + ((dims * 4 + 7) & ~7) + t * tamElem(k));
    a->n = (int32_t)t; a->dims = dims;
    memcpy(a->largos(), n, dims * 4);
    return a;
}
void *indice_md(Obj *o, const int32_t *i, int n, size_t tam) {
    Arr *a = (Arr *)nn(o);
    size_t p = 0;
    for (int j = 0; j < n; j++) { if ((uint32_t)i[j] >= (uint32_t)a->largos()[j]) lanza(E_INDICE); p = p * a->largos()[j] + i[j]; }
    return a->d() + p * tam;
}
Obj *nuevo_deleg(Clase *k, Obj *o, void *f, int est) { Deleg *d = (Deleg *)nuevo(k); d->f = f; d->obj = o; d->est = est; return d; }
Obj *en_caja(Clase *k, const void *v) { Obj *o = nuevo(k); memcpy(caja(o), v, k->tam); return o; }
void *saca_caja(Obj *o, Clase *k) {
    nn(o);
    auto base = [](Clase *c) { return c->flags & 4 ? c->elem : c; };
    if (o->k != k && base(o->k) != base(k)) lanza(E_MOLDE, k->nombre);
    return caja(o);
}

// ---- textos ----
static Obj *cadCon(int n, bool fijo) { Cad *c = (Cad *)aparta(&K_System_String, offsetof(Cad, c) + (n + 1) * 2, fijo); c->n = n; return c; }
Obj *nueva_cad(int n) { if (n < 0) lanza(E_RANGO); return cadCon(n, false); }
Obj *cad_de(const char *s) {  // UTF-8 a UTF-16
    std::vector<uint16_t> v;
    for (const uint8_t *p = (const uint8_t *)s; *p;) {
        uint32_t c = *p++;
        int m = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
        if (m) c &= 0x3f >> m;
        while (m-- && (*p & 0xc0) == 0x80) c = c << 6 | (*p++ & 0x3f);
        if (c > 0xffff) { c -= 0x10000; v.push_back(0xd800 | c >> 10); v.push_back(0xdc00 | (c & 0x3ff)); } else v.push_back((uint16_t)c);
    }
    Cad *r = (Cad *)nueva_cad((int)v.size());
    if (!v.empty()) memcpy(r->c, v.data(), v.size() * 2);
    return r;
}
std::string texto_de(Obj *o) {
    std::string s;
    if (!o) return s;
    Cad *c = (Cad *)o;
    for (int i = 0; i < c->n; i++) {
        uint32_t u = c->c[i];
        if (u >= 0xd800 && u < 0xdc00 && i + 1 < c->n) u = 0x10000 + ((u & 0x3ff) << 10 | (c->c[++i] & 0x3ff));
        if (u < 0x80) s += (char)u;
        else if (u < 0x800) { s += (char)(0xc0 | u >> 6); s += (char)(0x80 | (u & 63)); }
        else if (u < 0x10000) { s += (char)(0xe0 | u >> 12); s += (char)(0x80 | (u >> 6 & 63)); s += (char)(0x80 | (u & 63)); }
        else { s += (char)(0xf0 | u >> 18); s += (char)(0x80 | (u >> 12 & 63)); s += (char)(0x80 | (u >> 6 & 63)); s += (char)(0x80 | (u & 63)); }
    }
    return s;
}
#ifdef MAQUINA
namespace vm { Obj *cadFijaDe(const uint16_t *s, int n) { Cad *c = (Cad *)cadCon(n, true); memcpy(c->c, s, n * 2); return c; } }
void iniTextos() { vm::iniciaVM(); *vm::vacio() = cadCon(0, true); }
void ini_clase(Clase *k) { k->ini = 1; if (k->cctor) vm::llamaCctor((void *)k->cctor); }
#else
Obj *literal(int i) {
    const uint16_t *p = lit_texto + lit_pos[i];
    int n = p[0] | p[1] << 16;
    Cad *c = (Cad *)cadCon(n, true);
    memcpy(c->c, p + 2, n * 2);
    return lit_obj[i] = c;
}
void iniTextos() { E_System_String.f_Empty_4080 = cadCon(0, true); }  // string.Empty: en .NET lo pone la maquina virtual, no el codigo
void ini_clase(Clase *k) { k->ini = 1; if (k->cctor) k->cctor(); }
#endif

// ---- tipos ----
static bool varia(Clase *x, Clase *a);
void *const *itf(Clase *k, Clase *i) {
    static struct { Clase *k, *i; void *const *t; } memo[256];
    auto &m = memo[((uptr)k >> 4 ^ (uptr)i >> 3) & 255];
    if (m.k == k && m.i == i) return m.t;
    void *const *t = nullptr;
    for (int j = 0; j < k->nitf && !t; j++) if (k->itf[j].k == i) t = k->itf[j].t;
    for (int j = 0; j < k->nitf && !t && i->nargs; j++) if (varia(k->itf[j].k, i)) t = k->itf[j].t;
    if (!t) { anota("falta la interfaz %s en %s", i->nombre, k->nombre); lanza(E_MOLDE, i->nombre); }
    m = {k, i, t};
    return t;
}
static bool varia(Clase *x, Clase *a) {  // interfaz generica con argumentos compatibles
    if (x->nargs != a->nargs || strcmp(x->gen, a->gen)) return false;
    for (int j = 0; j < a->nargs; j++) if (x->args[j] != a->args[j] && ((x->args[j]->flags | a->args[j]->flags) & 1 || !asignable(x->args[j], a->args[j]))) return false;
    return true;
}
bool asignable(Clase *de, Clase *a) {
    if (de == a) return true;
    if (a->flags & 8 && de->flags & 8) return de->elem == a->elem || (!(de->elem->flags & 1) && !(a->elem->flags & 1) && asignable(de->elem, a->elem));
    if (!(a->flags & 2)) { for (Clase *k = de->padre; k; k = k->padre) if (k == a) return true; return a == &K_System_Object; }
#ifdef MAQUINA
    vm::completa(de);
#endif
    for (int i = 0; i < de->nitf; i++) if (de->itf[i].k == a) return true;
    if (!a->nargs) return false;
    if (varia(de, a)) return true;
    for (int i = 0; i < de->nitf; i++) if (varia(de->itf[i].k, a)) return true;
    return false;
}
Obj *tipo_de(Clase *k) {
    if (!k->tipo) { k->tipo = aparta(&K_System_RuntimeType, K_System_RuntimeType.tam, true); ((TipoObj *)k->tipo)->c = k; }
    return k->tipo;
}
static Clase *kt(Obj *t) { return ((TipoObj *)nn(t))->c; }

// ---- excepciones ----
void relanza(Obj *o) {
    exc_act = o;
    if (!cima_exc) { anota("excepcion sin capturar: %s", o->k->nombre); abort(); }
    longjmp(cima_exc->jb, 1);
}
void (*alLanzar)(Obj *);  // para que PC pueda decir donde nace una excepcion
void lanza_obj(Obj *o) { nn(o); if (alLanzar) alLanzar(o); relanza(o); }
void lanza(int c, const char *t) { Obj *o = crea_exc(c, t ? cad_de(t) : nullptr); if (alLanzar) alLanzar(o); relanza(o); }
void *sin_hacer(const char *n) {
    static std::set<const char *> dicho;
    alignas(16) static char cero[512];
    memset(cero, 0, sizeof cero);
    if (dicho.insert(n).second) anota("SIN HACER: %s", n);
    return cero;
}

// ---- limpieza ----
void marca(Obj *o) { if (o && !o->marca) { o->marca = 1; pila.push_back(o); } }
static void refsDe(Clase *k, char *b) { for (int i = 0; i < k->nrefs; i++) marca(*(Obj **)(b + k->refs[i])); }
// Tira lo que nadie usa, como mucho n objetos por cuadro para que no se note. Devuelve si ya acabo.
bool barreMemoria(size_t n) {
    if (!barriendo) return true;
    for (; n && leido < todos.size(); n--) {
        Obj *o = todos[leido++];
        if (o->marca) { o->marca = 0; todos[escrito++] = o; continue; }
        Clase *k = o->k;
        size_t t = k == &K_System_String ? offsetof(Cad, c) + (((Cad *)o)->n + 1) * 2 : k->flags & 8 ? ((Arr *)o)->d() - (char *)o + ((Arr *)o)->n * tamElem(k) : k->tam + (k->flags & 1 ? sizeof(Obj) : 0);
        memoria.bytes -= t; memoria.objetos--;
        free(o);
    }
    if (leido < todos.size()) return false;
    todos.resize(escrito); barriendo = false; memoria.limpiezas++;
    return true;
}
// Marca lo que sigue en uso y empieza a tirar el resto (todo de golpe solo si se pide).
void limpia(void (*raicesMotor)(), bool entera) {
    barreMemoria(~(size_t)0);
#ifdef MAQUINA
    vm::marcaEstaticos();
#else
    for (int i = 0; i < raices_n; i++) for (int j = 0; j < raices[i].n; j++) marca(*(Obj **)((char *)raices[i].base + raices[i].refs[j]));
#endif
    marca(exc_act);
    raicesMotor();
    while (!pila.empty()) {
        Obj *o = pila.back(); pila.pop_back();
        Clase *k = o->k;
        if (k->flags & 8) {
            Arr *a = (Arr *)o;
            if (!(k->elem->flags & 1)) for (int i = 0; i < a->n; i++) marca(a->o()[i]);
            else if (k->elem->nrefs) for (int i = 0; i < a->n; i++) refsDe(k->elem, a->d() + (size_t)i * k->elem->tam);
        } else refsDe(k, (char *)o + (k->flags & 1 ? sizeof(Obj) : 0));
    }
    memoria.desde = 0; barriendo = true; leido = escrito = 0;
    if (entera) barreMemoria(~(size_t)0);
}

// ==== funciones internas de .NET ====
// Datos de una lista: el original la mira como si fuera otra clase; la nuestra tiene su propia cabecera.
iptr n_System_Array_GetRawSzArrayData(Obj *o) { return (iptr)((Arr *)nn(o))->d(); }
// "Metodo" de un aviso: un objeto fijo por funcion, suficiente para compararlos.
Obj *n_System_Delegate_get_Method(Obj *o) {
    static std::map<void *, Obj *> m;
    Deleg *d = (Deleg *)nn(o);
    if (d->lista) d = (Deleg *)((Arr *)d->lista)->o()[((Arr *)d->lista)->n - 1];
    Obj *&r = m[(void *)d->f];
    if (!r) r = aparta(&K_System_Object, K_System_Object.tam, true);
    return r;
}
Obj *n_System_Object_GetType(Obj *o) { return tipo_de(nn(o)->k); }
Obj *n_System_Object_MemberwiseClone(Obj *o) {
    Clase *k = nn(o)->k;
    if (k->flags & 8) { Arr *a = (Arr *)o, *b = (Arr *)(a->dims ? nuevo_md(k, a->largos(), a->dims) : nuevo_arr(k, a->n)); memcpy(b->d(), a->d(), a->n * tamElem(k)); return b; }
    Obj *r = nuevo(k);
    memcpy(r + 1, o + 1, k->flags & 1 ? k->tam : k->tam - sizeof(Obj));
    return r;
}
Obj *n_System_String_FastAllocateString(int32_t n) { return nueva_cad(n); }
int32_t n_System_Runtime_CompilerServices_RuntimeHelpers_get_OffsetToStringData() { return offsetof(Cad, c); }
int32_t n_System_Runtime_CompilerServices_RuntimeHelpers_GetHashCode(Obj *o) { return (int32_t)((uptr)o >> 3); }
#ifdef HAY_System_RuntimeFieldHandle
void n_System_Runtime_CompilerServices_RuntimeHelpers_InitializeArray(Obj *o, V_System_RuntimeFieldHandle h) { Arr *a = (Arr *)nn(o); memcpy(a->d(), (void *)h.f_value, a->n * tamElem(a->k)); }
#endif

Obj *n_System_Type_GetTypeFromHandle(V_System_RuntimeTypeHandle h) { return tipo_de((Clase *)h.f_value); }
uint8_t n_System_Type_op_Equality(Obj *a, Obj *b) { return a == b; }
uint8_t n_System_Type_op_Inequality(Obj *a, Obj *b) { return a != b; }
uint8_t n_System_Type_get_IsInterface(Obj *t) { return (kt(t)->flags & 2) != 0; }
uint8_t n_System_Type_get_IsValueType(Obj *t) { return kt(t)->flags & 1; }
Obj *n_System_RuntimeType_GetElementType(Obj *t) { Clase *k = kt(t); return k->flags & 8 ? tipo_de(k->elem) : nullptr; }
uint8_t n_System_RuntimeType_IsAssignableFrom(Obj *t, Obj *u) { return u && asignable(kt(u), kt(t)); }
Obj *n_System_RuntimeType_ToString(Obj *t) { Clase *k = kt(t); return cad_de(k->ns[0] ? (std::string(k->ns) + "." + k->nombre).c_str() : k->nombre); }
Obj *n_System_RuntimeType_get_Name(Obj *t) { return cad_de(kt(t)->nombre); }
Obj *n_System_RuntimeType_get_FullName(Obj *t) { return n_System_RuntimeType_ToString(t); }
Obj *n_System_RuntimeType_get_AssemblyQualifiedName(Obj *t) { return n_System_RuntimeType_ToString(t); }

int32_t n_System_Array_GetRank(Obj *o) { int d = ((Arr *)nn(o))->dims; return d ? d : 1; }
int32_t n_System_Array_GetLowerBound(Obj *o, int32_t) { nn(o); return 0; }
int32_t n_System_Array_GetLength(Obj *o, int32_t i) { Arr *a = (Arr *)nn(o); if (i < 0 || i >= (a->dims ? a->dims : 1)) lanza(E_INDICE); return a->dims ? a->largos()[i] : a->n; }
Obj *n_System_Array_GetValueImpl(Obj *o, int32_t i) { Arr *a = (Arr *)nn(o); Clase *e = a->k->elem; return e->flags & 1 ? en_caja(e, a->d() + (size_t)i * e->tam) : a->o()[i]; }
void n_System_Array_SetValueImpl(Obj *o, Obj *v, int32_t i) {
    Arr *a = (Arr *)nn(o); Clase *e = a->k->elem;
    if (!(e->flags & 1)) a->o()[i] = castea(v, e);
    else if (v) memcpy(a->d() + (size_t)i * e->tam, saca_caja(v, e), e->tam);
    else memset(a->d() + (size_t)i * e->tam, 0, e->tam);
}
uint8_t n_System_Array_FastCopy(Obj *s, int32_t si, Obj *d, int32_t di, int32_t n) {
    Arr *a = (Arr *)nn(s), *b = (Arr *)nn(d);
    if (a->k->elem != b->k->elem && ((a->k->elem->flags | b->k->elem->flags) & 1 || !asignable(a->k->elem, b->k->elem))) return 0;
    if (si < 0 || di < 0 || n < 0 || si > a->n - n || di > b->n - n) return 0;
    size_t t = tamElem(a->k);
    memmove(b->d() + di * t, a->d() + si * t, n * t);
    return 1;
}
void n_System_Array_ClearInternal(Obj *o, int32_t i, int32_t n) { Arr *a = (Arr *)nn(o); size_t t = tamElem(a->k); memset(a->d() + i * t, 0, n * t); }

void n_System_Buffer_InternalMemcpy(iptr d, iptr s, int32_t n) { memcpy((void *)d, (void *)s, n); }
void n_System_Runtime_RuntimeImports_Memmove(iptr d, iptr s, uint32_t n) { memmove((void *)d, (void *)s, n); }
iptr n_System_Runtime_InteropServices_MemoryMarshal_GetReference(V_System_ReadOnlySpan_1_char s, Clase *) { return *(iptr *)&s; }
#ifdef HAY_System_Span_1_char
iptr n_System_Runtime_InteropServices_MemoryMarshal_GetReference(V_System_Span_1_char s, Clase *) { return *(iptr *)&s; }
#endif
#ifdef HAY_System_Span_1_u1
iptr n_System_Runtime_InteropServices_MemoryMarshal_GetReference(V_System_Span_1_u1 s, Clase *) { return *(iptr *)&s; }
#endif
#ifdef HAY_System_ReadOnlySpan_1_u1
iptr n_System_Runtime_InteropServices_MemoryMarshal_GetReference(V_System_ReadOnlySpan_1_u1 s, Clase *) { return *(iptr *)&s; }
#endif

Obj *n_System_Delegate_Combine(Obj *a, Obj *b) {
    if (!a) return b;
    if (!b) return a;
    std::vector<Obj *> v;
    for (Obj *x : {a, b}) { Arr *l = (Arr *)((Deleg *)x)->lista; if (l) v.insert(v.end(), l->o(), l->o() + l->n); else v.push_back(x); }
    Arr *l = (Arr *)nuevo_arr(&K_object_arr, (iptr)v.size());
    memcpy(l->o(), v.data(), v.size() * sizeof(Obj *));
    Deleg *d = (Deleg *)nuevo(a->k); d->lista = l;
    return d;
}
static bool mismoDeleg(Obj *a, Obj *b) { Deleg *x = (Deleg *)a, *y = (Deleg *)b; return x->k == y->k && x->f == y->f && x->obj == y->obj; }
Obj *n_System_Delegate_Remove(Obj *a, Obj *b) {
    if (!a || !b) return a;
    auto partes = [](Obj *x) { Arr *l = (Arr *)((Deleg *)x)->lista; return l ? std::vector<Obj *>(l->o(), l->o() + l->n) : std::vector<Obj *>{x}; };
    auto v = partes(a), w = partes(b);
    for (int i = (int)v.size() - (int)w.size(); i >= 0; i--) {
        size_t j = 0;
        while (j < w.size() && mismoDeleg(v[i + j], w[j])) j++;
        if (j < w.size()) continue;
        v.erase(v.begin() + i, v.begin() + i + w.size());
        if (v.empty()) return nullptr;
        if (v.size() == 1) return v[0];
        Arr *l = (Arr *)nuevo_arr(&K_object_arr, (iptr)v.size());
        memcpy(l->o(), v.data(), v.size() * sizeof(Obj *));
        Deleg *d = (Deleg *)nuevo(a->k); d->lista = l;
        return d;
    }
    return a;
}
// Un solo hilo de logica: no hace falta bloqueo.
static Obj *cambia(iptr p, Obj *v, Obj *c) { Obj *x = *(Obj **)p; if (x == c) *(Obj **)p = v; return x; }
Obj *n_System_Threading_Interlocked_CompareExchange(iptr p, Obj *v, Obj *c) { return cambia(p, v, c); }
Obj *n_System_Threading_Interlocked_CompareExchange(iptr p, Obj *v, Obj *c, Clase *) { return cambia(p, v, c); }

float n_System_Math_Abs__r4(float v) { return std::fabs(v); }
double n_System_Math_Abs__r8(double v) { return std::fabs(v); }
double n_System_Math_Sqrt(double v) { return std::sqrt(v); }
double n_System_Math_Sin(double v) { return std::sin(v); }
double n_System_Math_Cos(double v) { return std::cos(v); }
double n_System_Math_Tan(double v) { return std::tan(v); }
double n_System_Math_Asin(double v) { return std::asin(v); }
double n_System_Math_Acos(double v) { return std::acos(v); }
double n_System_Math_Atan(double v) { return std::atan(v); }
double n_System_Math_Atan2(double y, double x) { return std::atan2(y, x); }
double n_System_Math_Pow(double a, double b) { return std::pow(a, b); }
double n_System_Math_Exp(double v) { return std::exp(v); }
double n_System_Math_Log(double v) { return std::log(v); }
double n_System_Math_Log10(double v) { return std::log10(v); }
double n_System_Math_Floor(double v) { return std::floor(v); }
double n_System_Math_Ceiling(double v) { return std::ceil(v); }

Obj *n_System_Enum_ToString(Obj *o) {
    Clase *k = nn(o)->k; long long v = 0; int t = k->tam;
    memcpy(&v, caja(o), t);
    for (int i = 0; i < k->nen; i++) if (!memcmp(&k->en[i].v, &v, t)) return cad_de(k->en[i].nombre);
    if (t < 8) v = v << (64 - 8 * t) >> (64 - 8 * t);
    char b[32]; snprintf(b, sizeof b, "%lld", v);
    return cad_de(b);
}
Obj *n_System_Enum_ToString(Obj *o, Obj *, Obj *) { return n_System_Enum_ToString(o); }
Obj *n_System_Environment_GetResourceString(Obj *k) { return k; }
Obj *n_System_Environment_GetResourceString(Obj *k, Obj *) { return k; }
Obj *n_System_Environment_GetStackTrace(Obj *, uint8_t) { return nullptr; }
Obj *n_System_Environment_get_NewLine() { return cad_de("\n"); }
Obj *n_System_Globalization_CultureInfo_get_InvariantCulture() { return nullptr; }
Obj *n_System_Globalization_NumberFormatInfo_GetInstance(Obj *) { return nullptr; }
Obj *n_System_Globalization_NumberFormatInfo_get_CurrentInfo() { return nullptr; }
void n_System_Runtime_Serialization_SafeSerializationManager__ctor(Obj *) {}
// ByReference<T>: una direccion guardada tal cual.
void n_System_ByReference_1__ctor(iptr o, iptr v, Clase *) { *(iptr *)o = v; }
iptr n_System_ByReference_1_get_Value(iptr o, Clase *) { return *(iptr *)o; }
