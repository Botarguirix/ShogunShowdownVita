// Base sobre la que corre la logica traducida: objetos, textos, listas, excepciones y limpieza de memoria.
#pragma once
#include <setjmp.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>
#include <unordered_map>

#include "unity/archivo.h"

using iptr = intptr_t;
using uptr = uintptr_t;
struct Clase;
struct Des;
struct Cop;
struct Obj { Clase *k; alignas(sizeof(void *)) uint32_t marca; };
struct Itf { Clase *k; void *const *t; };
struct Valor { const char *nombre; long long v; };
struct Mensaje { int tipo; int corrutina; void *f; };
enum { M_AWAKE, M_ENABLE, M_START, M_FIXED, M_UPDATE, M_LATE, M_DISABLE, M_DESTROY, M_ANTES_PADRE, M_PADRE, M_HIJOS, M_TAMANO, M_LIENZO, M_GRUPO, M_ANIMADO };
struct Nombrado { Clase *k; const char *nombre; int pars; void (*f)(Obj *, Obj *); };
// tipo: 1 si/no, 2 entero, 3 entero largo, 4 y 5 decimales, 6 texto, 7 objeto, 8 valor, 9 lista fija, 10 lista
struct CampoSer { const char *nombre; uint16_t pos; uint8_t tipo, elem; Clase *k, *lista, *arr; };
struct ClaseSer { Clase *k; const CampoSer *c; int n; };
struct Clase {
    const char *nombre, *ns;
    Clase *padre, *elem;
    uint32_t tam, flags;  // 1 valor, 2 interfaz, 4 enumeracion, 8 lista, 16 abstracta
    void *const *vt; int nvt;
    const Itf *itf; int nitf;
    const uint16_t *refs; int nrefs;
    const char *gen; Clase *const *args; int nargs;
    const Valor *en; int nen;
    const Mensaje *msg; int nmsg;
    void (*cctor)(); void (*ctor)(Obj *);
    void (*des)(void *, Des &);
    void (*cop)(void *, void *, Cop &);
    int ini; Obj *tipo;
};
struct Arr : Obj {
    int32_t n, dims;  // dims: 0 en listas normales; si no, numero de dimensiones y sus tamanos van delante de los datos
    int32_t *largos() { return (int32_t *)((char *)this + kCab); }
    char *d() { return (char *)this + kCab + ((dims * 4 + 7) & ~7); }
    Obj **o() { return (Obj **)d(); }
    static constexpr int kCab = (sizeof(Obj) + 8 + 7) & ~7;
};
struct Cad : Obj { int32_t n; uint16_t c[1]; };
struct Deleg : Obj { void *f; Obj *obj, *lista; int32_t est; };
struct TipoObj : Obj { Clase *c; };
struct Raices { void *base; const uint16_t *refs; int n; };

// ---- excepciones (sin las de C++: el formato de Vita no admite tantas tablas) ----
struct Marco { Marco *prev; jmp_buf jb; };
extern Marco *cima_exc;
extern Obj *exc_act;
#ifdef _WIN32
#define SJ(b) _setjmp(b, 0)
#else
#define SJ(b) setjmp(b)
#endif
#define MARCO(i) (x##i.prev = cima_exc, cima_exc = &x##i)
#define CON_CAPTURA __attribute__((optimize("O0"), noinline))
enum { E_NULO, E_INDICE, E_MOLDE, E_CERO, E_DESBORDE, E_NOSOPORTADO, E_ARGUMENTO, E_RANGO, E_ARGNULO, E_OPERACION };
[[noreturn]] void lanza(int c, const char *txt = nullptr);
[[noreturn]] void lanza_obj(Obj *o);
[[noreturn]] void relanza(Obj *o);
void *sin_hacer(const char *nombre);  // avisa una vez y devuelve ceros
void anota(const char *f, ...);       // la da cada plataforma

// ---- objetos ----
Obj *nuevo(Clase *k);
Obj *nuevo_arr(Clase *k, iptr n);
Obj *nuevo_md(Clase *k, const int32_t *n, int dims);
Obj *nuevo_deleg(Clase *k, Obj *o, void *f, int est);
Obj *en_caja(Clase *k, const void *v);
Obj *nueva_cad(int n);
Obj *cad_de(const char *s);
std::string texto_de(Obj *s);
Obj *literal(int i);
void iniTextos();  // antes de ejecutar nada traducido
extern Obj *lit_obj[];
#define LIT(i) (lit_obj[i] ? lit_obj[i] : literal(i))
void ini_clase(Clase *k);
#define INI(K) do { if (__builtin_expect(!K.ini, 0)) ini_clase(&K); } while (0)
bool asignable(Clase *de, Clase *a);
void *const *itf(Clase *k, Clase *i);
Obj *tipo_de(Clase *k);
void *saca_caja(Obj *o, Clase *k);
void *indice_md(Obj *a, const int32_t *i, int n, size_t tam);
inline void *caja(Obj *o) { return o + 1; }
inline bool es(Obj *o, Clase *k) { return o && (o->k == k || asignable(o->k, k)); }
inline Obj *si_es(Obj *o, Clase *k) { return es(o, k) ? o : nullptr; }
inline Obj *castea(Obj *o, Clase *k) { if (o && !es(o, k)) lanza(E_MOLDE, k->nombre); return o; }
inline Obj *nn(Obj *o) { if (__builtin_expect(!o, 0)) lanza(E_NULO); return o; }
inline iptr pp(iptr p) { if (__builtin_expect(!p, 0)) lanza(E_NULO); return p; }
template <class T> inline T &elem(Obj *o, iptr i) {
    Arr *a = (Arr *)nn(o);
    if (__builtin_expect((uptr)i >= (uptr)a->n, 0)) lanza(E_INDICE);
    return ((T *)((char *)a + Arr::kCab))[i];
}

// ---- limpieza de memoria: solo al final de un cuadro, cuando no hay logica a medias ----
struct Memoria { size_t bytes, objetos, desde; int limpiezas; };
extern Memoria memoria;
void marca(Obj *o);
void limpia(void (*raicesMotor)(), bool entera);
bool barreMemoria(size_t n);

// ---- numeros con el mismo resultado que en PC ----
inline float f_bits(uint32_t v) { float f; memcpy(&f, &v, 4); return f; }
inline double d_bits(uint64_t v) { double f; memcpy(&f, &v, 8); return f; }
inline int32_t f2i(double v) { return v > -2147483649.0 && v < 2147483648.0 ? (int32_t)v : INT32_MIN; }
inline int64_t f2l(double v) { return v >= -9223372036854775808.0 && v < 9223372036854775808.0 ? (int64_t)v : INT64_MIN; }
inline uint64_t f2ul(double v) { return v < 9223372036854775808.0 ? (uint64_t)f2l(v) : (uint64_t)f2l(v - 9223372036854775808.0) ^ (1ull << 63); }
inline uint32_t f2u(double v) { return (uint32_t)f2l(v); }
template <class C, class A, class B> inline C div_ent(A a, B b) {
    C x = (C)a, y = (C)b;
    if (!y) lanza(E_CERO);
    if (std::is_signed<C>::value && y == (C)-1) { if (x == std::numeric_limits<C>::min()) lanza(E_DESBORDE); return (C)-x; }
    return x / y;
}
template <class C, class A, class B> inline C rem_ent(A a, B b) {
    C x = (C)a, y = (C)b;
    if (!y) lanza(E_CERO);
    return std::is_signed<C>::value && y == (C)-1 ? 0 : x % y;
}
template <class C, class A, class B> inline C ovf_add(A a, B b) { C r; if (__builtin_add_overflow((C)a, (C)b, &r)) lanza(E_DESBORDE); return r; }
template <class C, class A, class B> inline C ovf_sub(A a, B b) { C r; if (__builtin_sub_overflow((C)a, (C)b, &r)) lanza(E_DESBORDE); return r; }
template <class C, class A, class B> inline C ovf_mul(A a, B b) { C r; if (__builtin_mul_overflow((C)a, (C)b, &r)) lanza(E_DESBORDE); return r; }
template <class C, class A> inline C ovf_conv(A a) {
    if constexpr (std::is_floating_point<A>::value) {
        double t = std::trunc((double)a), lo = (double)std::numeric_limits<C>::min(), hi = std::ldexp(1.0, std::numeric_limits<C>::digits);
        if (!(t >= lo && t < hi)) lanza(E_DESBORDE);
        return (C)t;
    } else {
        C r;
        if (__builtin_add_overflow(a, (A)0, &r)) lanza(E_DESBORDE);
        return r;
    }
}

// ---- copia de un objeto vivo (Instantiate): lo que nombra a piezas de la copia cambia de dueno ----
struct Cop { std::unordered_map<void *, void *> m; Obj *ref(Obj *o); Obj *nativo(Obj *o) { return o; } };

// ---- lectura de los datos guardados de cada guion ----
struct Des {
    Lector l; const Archivo *a;
    uint8_t u8() { return l.lee<uint8_t>(); }
    int8_t i8() { return l.lee<int8_t>(); }
    int16_t i16() { return l.lee<int16_t>(); }
    uint16_t u16() { return l.lee<uint16_t>(); }
    void al() { l.alinea(); }
    uint8_t u8a() { auto v = u8(); al(); return v; }
    int8_t i8a() { auto v = i8(); al(); return v; }
    int16_t i16a() { auto v = i16(); al(); return v; }
    uint16_t u16a() { auto v = u16(); al(); return v; }
    int32_t i32() { return l.i32(); }
    int64_t i64() { return l.lee<int64_t>(); }
    float f32() { return l.f(); }
    double f64() { return l.lee<double>(); }
    int cuenta() { return l.cuenta(1); }
    Obj *cad() { return cad_de(l.cadena().c_str()); }
    Obj *ref(Clase *k);
    Obj *curva(Clase *k);
    Obj *gradiente(Clase *k);
    Obj *margen(Clase *k);
};

// ---- paso del motor a la logica: traducida a C++ (por defecto) o ejecutada por src/vm (MAQUINA) ----
#ifdef MAQUINA
namespace vm {
void llama(void *f, const uint64_t *a, int n, uint64_t *r, int nr);
uint32_t posicion(const char *tipo, const char *campo);      // donde esta un campo
void *campoClase(const char *tipo, const char *campo);       // direccion de un campo de la propia clase
Clase *claseUnity(const char *n); Clase *claseGuion(const std::string &esp, const std::string &nom); Clase *claseLista(Clase *e);
bool esGuion(Clase *k); const Nombrado *buscaNombrado(Clase *k, const std::string &n); void llamaNombrado(const Nombrado *n, Obj *o, Obj *a);
const ClaseSer *ser(Clase *k); void lee(Clase *k, void *o, Des &r); void copia(Clase *k, void *o, void *de, Cop &r);
uint64_t *entra(); void sale(uint64_t *);
}
template <class T> inline void aCasilla(uint64_t *&p, T v) { if constexpr (std::is_integral<T>::value && sizeof(T) < 4) { int32_t i = v; memcpy(p, &i, 4); } else memcpy(p, &v, sizeof v); p += (sizeof(T) + 7) / 8; }
template <class R, class... A> inline R logica(void *f, A... a) {
    uint64_t b[(((sizeof(A) + 7) / 8) + ... + 1)] = {}, *p = b; (void)p; (aCasilla(p, a), ...);
    if constexpr (std::is_void<R>::value) vm::llama(f, b, (int)(p - b), nullptr, 0);
    else { uint64_t r[(sizeof(R) + 7) / 8] = {}; vm::llama(f, b, (int)(p - b), r, (int)(sizeof(R) + 7) / 8); R x; memcpy(&x, r, sizeof x); return x; }
}
#define CAMPO(t, clase, tipo, c, o) (*(t *)((char *)(o) + [] { static const uint32_t p = vm::posicion(tipo, #c); return p; }()))
inline bool guardable(Clase *) { return true; }
inline void leeDatos(Clase *k, void *o, Des &r) { vm::lee(k, o, r); }
inline void copiaDatos(Clase *k, void *o, void *de, Cop &r) { vm::copia(k, o, de, r); }
inline void llamaNombrado(const Nombrado *n, Obj *o, Obj *a) { if (n->f) n->f(o, a); else vm::llamaNombrado(n, o, a); }
#else
template <class R, class... A> inline R logica(void *f, A... a) { return ((R (*)(A...))f)(a...); }
#define CAMPO(t, clase, tipo, c, o) (*(t *)&((O_##clase *)(o))->f_##c)
inline bool guardable(Clase *k) { return k->des; }
inline void leeDatos(Clase *k, void *o, Des &r) { k->des(o, r); }
inline void copiaDatos(Clase *k, void *o, void *de, Cop &r) { if (k->cop) k->cop(o, de, r); }
inline void llamaNombrado(const Nombrado *n, Obj *o, Obj *a) { n->f(o, a); }
#endif
inline void construye(Clase *k, Obj *o) { if (k->ctor) logica<void>((void *)k->ctor, o); }
