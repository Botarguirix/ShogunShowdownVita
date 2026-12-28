// Mas funciones internas de .NET: numeros, textos, fechas, archivos de partida y JsonUtility.
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cinttypes>
#include <cstddef>
#include <ctime>
#include <map>

#include "rt/motor_int.h"

using Tramo = V_System_ReadOnlySpan_1_char;
static std::string deTramo(const Tramo &t) { std::string s; const uint16_t *p = *(uint16_t *const *)&t; for (int i = 0; i < t.f__length; i++) s += p[i] < 128 ? (char)p[i] : '?'; return s; }

// ---- clases de lista que la logica no nombro por adelantado ----
#ifdef MAQUINA
Clase *claseLista(Clase *e) { return vm::claseLista(e); }
#else
extern Clase *const clases_todas[];
Clase *claseLista(Clase *e) {
    static std::map<Clase *, Clase *> m;
    if (m.empty()) for (Clase *const *k = clases_todas; *k; k++) if ((*k)->flags & 8 && (*k)->nvt) m.insert({(*k)->elem, *k});
    auto it = m.find(e);
    if (it != m.end()) return it->second;
    Clase *k = new Clase(*m[e->flags & 1 ? K_i4_arr.elem : K_object_arr.elem]);
    k->elem = e; k->tipo = nullptr; k->nitf = 0;
    if (!(e->flags & 4)) anota("SIN HACER: lista de %s sin preparar por el traductor", e->nombre);
    return m[e] = k;
}
#endif

// ---- numeros ----
static std::string conMiles(std::string s) { size_t p = s.find('.'); if (p == std::string::npos) p = s.size(); size_t i = s[0] == '-'; while (p > i + 3) { p -= 3; s.insert(p, ","); } return s; }
static std::string entero(uint64_t v, bool neg, const std::string &f, int bits) {
    char b[96]; int p = f.size() > 1 ? atoi(f.c_str() + 1) : -1; const char *s = neg ? "-" : "";
    switch (f.empty() ? 'G' : f[0] & ~32) {
        case 'D': snprintf(b, sizeof b, "%s%0*" PRIu64, s, std::max(p, 1), v); return b;
        case 'X': { uint64_t x = neg ? (0 - v) & (bits < 64 ? (1ull << bits) - 1 : ~0ull) : v; snprintf(b, sizeof b, f[0] == 'X' ? "%0*" PRIX64 : "%0*" PRIx64, std::max(p, 1), x); return b; }
        case 'F': case 'N': { snprintf(b, sizeof b, "%s%" PRIu64, s, v); std::string r = b; if (p) r += "." + std::string(p < 0 ? 2 : p, '0'); return (f[0] & ~32) == 'N' ? conMiles(r) : r; }
        case 'G': break;
        default: { static std::map<std::string, bool> d; if (!d[f]) { d[f] = true; anota("SIN HACER: formato de entero '%s'", f.c_str()); } }
    }
    snprintf(b, sizeof b, "%s%" PRIu64, s, v); return b;
}
static std::string conSigno(int64_t v, const std::string &f, int bits) { return entero(v < 0 ? 0 - (uint64_t)v : (uint64_t)v, v < 0, f, bits); }
static std::string decimal(double v, const std::string &f, int cifras) {
    if (std::isnan(v)) return "NaN";
    if (std::isinf(v)) return v > 0 ? "Infinity" : "-Infinity";
    char b[400]; int p = f.size() > 1 && isdigit(f[1]) ? atoi(f.c_str() + 1) : -1;
    if (f.size() && strchr("0#", f[0])) {  // "0", "0.0", "0.##", "#.0"
        size_t q = f.find('.'); int mn = 0, mx = 0;
        if (q != std::string::npos) for (size_t i = q + 1; i < f.size(); i++) { if (f[i] == '0') mn = ++mx; else if (f[i] == '#') mx++; }
        snprintf(b, sizeof b, "%.*f", mx, std::copysign(std::floor(std::fabs(v) * std::pow(10, mx) + 0.5) / std::pow(10, mx), v));
        std::string s = b; for (int i = mx; i > mn && s.back() == '0'; i--) s.pop_back();
        if (s.back() == '.') s.pop_back();
        return s;
    }
    switch (f.empty() ? 'G' : f[0] & ~32) {
        case 'F': snprintf(b, sizeof b, "%.*f", p < 0 ? 2 : p, v); return b;
        case 'N': snprintf(b, sizeof b, "%.*f", p < 0 ? 2 : p, v); return conMiles(b);
        case 'P': snprintf(b, sizeof b, "%.*f", p < 0 ? 2 : p, v * 100); return conMiles(b) + " %";
        case 'R': cifras = cifras == 7 ? 9 : 17; break;
        case 'G': if (p > 0) cifras = p; break;
        default: { static std::map<std::string, bool> d; if (!d[f]) { d[f] = true; anota("SIN HACER: formato decimal '%s'", f.c_str()); } }
    }
    snprintf(b, sizeof b, "%.*g", cifras, v);
    if (char *e = strchr(b, 'e')) *e = 'E';
    return b;
}
static double deDecimal(const V_System_Decimal &d) { const uint32_t *p = (const uint32_t *)&d; double v = (p[1] * 4294967296.0 + p[3]) * 4294967296.0 + p[2]; v /= std::pow(10, p[0] >> 16 & 255); return p[0] >> 31 ? -v : v; }
static uint8_t copia(const std::string &s, V_System_Span_1_char d, iptr n) {
    if ((int)s.size() > d.f__length) { *(int32_t *)n = 0; return 0; }
    uint16_t *p = *(uint16_t **)&d; for (size_t i = 0; i < s.size(); i++) p[i] = (uint8_t)s[i];
    *(int32_t *)n = (int)s.size(); return 1;
}
static Obj *cad(const std::string &s) { return cad_de(s.c_str()); }
Obj *n_System_Number_FormatInt32(int32_t v, Tramo f, Obj *) { return cad(conSigno(v, deTramo(f), 32)); }
Obj *n_System_Number_FormatInt64(int64_t v, Tramo f, Obj *) { return cad(conSigno(v, deTramo(f), 64)); }
Obj *n_System_Number_FormatUInt32(uint32_t v, Tramo f, Obj *) { return cad(entero(v, false, deTramo(f), 32)); }
Obj *n_System_Number_FormatUInt64(uint64_t v, Tramo f, Obj *) { return cad(entero(v, false, deTramo(f), 64)); }
Obj *n_System_Number_FormatSingle(float v, Obj *f, Obj *) { return cad(decimal(v, texto_de(f), 7)); }
Obj *n_System_Number_FormatDouble(double v, Obj *f, Obj *) { return cad(decimal(v, texto_de(f), 15)); }
Obj *n_System_Number_FormatDecimal(V_System_Decimal v, Tramo f, Obj *) { return cad(decimal(deDecimal(v), deTramo(f), 15)); }
using Sitio16 = V_System_Span_1_char;
uint8_t n_System_Number_TryFormatInt32(int32_t v, Tramo f, Obj *, Sitio16 d, iptr n) { return copia(conSigno(v, deTramo(f), 32), d, n); }
uint8_t n_System_Number_TryFormatInt64(int64_t v, Tramo f, Obj *, Sitio16 d, iptr n) { return copia(conSigno(v, deTramo(f), 64), d, n); }
uint8_t n_System_Number_TryFormatUInt32(uint32_t v, Tramo f, Obj *, Sitio16 d, iptr n) { return copia(entero(v, false, deTramo(f), 32), d, n); }
uint8_t n_System_Number_TryFormatUInt64(uint64_t v, Tramo f, Obj *, Sitio16 d, iptr n) { return copia(entero(v, false, deTramo(f), 64), d, n); }
uint8_t n_System_Number_TryFormatSingle(float v, Tramo f, Obj *, Sitio16 d, iptr n) { return copia(decimal(v, deTramo(f), 7), d, n); }
uint8_t n_System_Number_TryFormatDouble(double v, Tramo f, Obj *, Sitio16 d, iptr n) { return copia(decimal(v, deTramo(f), 15), d, n); }
uint8_t n_System_Number_TryFormatDecimal(V_System_Decimal v, Tramo f, Obj *, Sitio16 d, iptr n) { return copia(decimal(deDecimal(v), deTramo(f), 15), d, n); }
uint8_t n_System_Number_TryParseInt32(Tramo t, int32_t estilo, Obj *, iptr r) {
    std::string s = deTramo(t); *(int32_t *)r = 0;
    while (!s.empty() && isspace((uint8_t)s.back())) s.pop_back();
    size_t i = 0; while (i < s.size() && isspace((uint8_t)s[i])) i++;
    int base = estilo & 0x200 ? 16 : 10; bool neg = false;
    if (base == 10 && i < s.size() && (s[i] == '-' || s[i] == '+')) neg = s[i++] == '-';
    if (i >= s.size()) return 0;
    int64_t v = 0;
    for (; i < s.size(); i++) { int d = isdigit((uint8_t)s[i]) ? s[i] - '0' : base == 16 && isxdigit((uint8_t)s[i]) ? (s[i] | 32) - 'a' + 10 : -1; if (d < 0) return 0; v = v * base + d; if (v > 0xffffffffll) return 0; }
    if (base == 10) { if (neg) v = -v; if (v > INT32_MAX || v < INT32_MIN) return 0; }
    *(int32_t *)r = (int32_t)v; return 1;
}
int64_t n_System_ParseNumbers_StringToLong(Tramo t, int32_t base, int32_t, iptr pos) {
    std::string s = deTramo(t); int i = pos ? *(int32_t *)pos : 0; int64_t v = 0; bool neg = false; int n = 0;
    if (i < (int)s.size() && (s[i] == '-' || s[i] == '+')) neg = s[i++] == '-';
    if (base == 16 && s.compare(i, 2, "0x") == 0) i += 2;
    for (; i < (int)s.size(); i++, n++) { int d = isdigit((uint8_t)s[i]) ? s[i] - '0' : isalpha((uint8_t)s[i]) ? (s[i] | 32) - 'a' + 10 : 99; if (d >= base) break; v = v * base + d; }
    if (!n) lanza(E_ARGUMENTO, "Could not find any recognizable digits.");
    if (pos) *(int32_t *)pos = i;
    return neg ? -v : v;
}
int32_t n_System_ParseNumbers_StringToInt(Tramo t, int32_t base, int32_t f, iptr pos) { return (int32_t)n_System_ParseNumbers_StringToLong(t, base, f, pos); }
double n_System_Math_Round(double v) { return std::nearbyint(v); }

// ---- textos ----
static uint16_t mayus(uint16_t c) { return (c >= 'a' && c <= 'z') || (c >= 0xe0 && c <= 0xfe && c != 0xf7) || (c >= 0x3b1 && c <= 0x3c9) || (c >= 0x430 && c <= 0x44f) ? c - 32 : c >= 0x450 && c <= 0x45f ? c - 80 : (c >= 0x100 && c <= 0x137) || (c >= 0x14a && c <= 0x177) ? c & ~1 : (c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17e) ? c - !(c & 1) : c == 0xff ? 0x178 : c; }
int32_t n_System_Globalization_CompareInfo_CompareOrdinalIgnoreCase(Obj *a, int32_t ia, int32_t na, Obj *b, int32_t ib, int32_t nb) {
    const uint16_t *x = ((Cad *)nn(a))->c + ia, *y = ((Cad *)nn(b))->c + ib;
    for (int i = 0; i < na && i < nb; i++) if (int d = mayus(x[i]) - mayus(y[i])) return d;
    return na - nb;
}
int32_t n_System_Globalization_CompareInfo_IndexOfOrdinal(Obj *, Obj *s, Obj *v, int32_t ini, int32_t n, uint8_t igual) {
    Cad *a = (Cad *)nn(s), *b = (Cad *)nn(v);
    for (int i = ini; i + b->n <= ini + n; i++) { int j = 0; while (j < b->n && (igual ? mayus(a->c[i + j]) == mayus(b->c[j]) : a->c[i + j] == b->c[j])) j++; if (j == b->n) return i; }
    return -1;
}
void n_System_Globalization_CompareInfo__cctor() {}
Obj *n_System_Globalization_CultureInfo_get_CurrentCulture() { return nullptr; }
uint8_t n_System_Globalization_CharUnicodeInfo_IsWhiteSpace(uint16_t c) { return c == 32 || (c >= 9 && c <= 13) || c == 0x85 || c == 0xa0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 || c == 0x202f || c == 0x205f || c == 0x3000; }
int32_t n_System_Globalization_CharUnicodeInfo_GetUnicodeCategory(uint16_t c) {  // aproximado: letras, cifras, espacios y signos
    if (c >= '0' && c <= '9') return 8;
    if (n_System_Globalization_CharUnicodeInfo_IsWhiteSpace(c)) return c < 32 ? 14 : 11;
    if (c < 32) return 14;
    if (mayus(c) != c) return 1;
    if ((c >= 'A' && c <= 'Z') || (c >= 0xc0 && c <= 0xde && c != 0xd7) || (c >= 0x391 && c <= 0x3a9) || (c >= 0x400 && c <= 0x42f)) return 0;
    if (c >= 0xd800 && c < 0xe000) return 16;
    return c >= 0x100 && !(c >= 0x2000 && c < 0x3040) && !(c >= 0xff00 && c < 0xff10) ? 4 : 24;
}
Obj *n_System_Text_Encoding_get_UTF8() { return nuevo(&K_System_Text_UTF8Encoding); }
Obj *n_System_Text_Encoding_GetBytes(Obj *, Obj *s) { std::string t = texto_de(nn(s)); Arr *a = (Arr *)nuevo_arr(claseLista(&K_System_Byte), (iptr)t.size()); memcpy(a->d(), t.data(), t.size()); return a; }
Obj *n_System_Text_Encoding_GetString(Obj *, Obj *b) { Arr *a = (Arr *)nn(b); return cad(std::string(a->d(), a->n)); }

// ---- enumeraciones, tipos y delegados ----
static long long valorEnum(Obj *o) { long long v = 0; memcpy(&v, caja(o), o->k->tam); return v; }
uint8_t n_System_Enum_Equals(Obj *a, Obj *b) { return b && nn(a)->k == b->k && valorEnum(a) == valorEnum(b); }
int32_t n_System_Enum_GetHashCode(Obj *o) { long long v = valorEnum(nn(o)); return (int32_t)(v ^ v >> 32); }
static std::vector<const Valor *> ordenados(Clase *k) {
    std::vector<const Valor *> v; for (int i = 0; i < k->nen; i++) v.push_back(&k->en[i]);
    uint64_t m = k->tam < 8 ? (1ull << 8 * k->tam) - 1 : ~0ull;
    std::stable_sort(v.begin(), v.end(), [&](const Valor *a, const Valor *b) { return ((uint64_t)a->v & m) < ((uint64_t)b->v & m); });
    return v;
}
Obj *n_System_Enum_GetValues(Obj *t) { Clase *k = deTipo(t); auto v = ordenados(k); Arr *a = (Arr *)nuevo_arr(claseLista(k), (iptr)v.size()); for (size_t i = 0; i < v.size(); i++) memcpy(a->d() + i * k->tam, &v[i]->v, k->tam); return a; }
Obj *n_System_Enum_GetNames(Obj *t) { auto v = ordenados(deTipo(t)); Arr *a = (Arr *)nuevo_arr(claseLista(&K_System_String), (iptr)v.size()); for (size_t i = 0; i < v.size(); i++) a->o()[i] = cad_de(v[i]->nombre); return a; }
uint8_t n_System_Enum_IsDefined(Obj *t, Obj *o) {
    Clase *k = deTipo(t);
    if (nn(o)->k == &K_System_String) { std::string s = texto_de(o); for (int i = 0; i < k->nen; i++) if (s == k->en[i].nombre) return 1; return 0; }
    for (int i = 0; i < k->nen; i++) if (!memcmp(&k->en[i].v, caja(o), std::min(k->tam, o->k->tam))) return 1;
    return 0;
}
Obj *n_System_Enum_GetName(Obj *t, Obj *o) { Clase *k = deTipo(t); for (int i = 0; i < k->nen; i++) if (!memcmp(&k->en[i].v, caja(nn(o)), std::min(k->tam, o->k->tam))) return cad_de(k->en[i].nombre); return nullptr; }
Obj *n_System_Enum_Parse(Obj *t, Obj *s) { Clase *k = deTipo(t); std::string x = texto_de(nn(s)); for (int i = 0; i < k->nen; i++) if (x == k->en[i].nombre) return en_caja(k, &k->en[i].v); lanza(E_ARGUMENTO, "nombre de enumeracion desconocido"); }
int32_t n_System_Enum_CompareTo(Obj *a, Obj *b) { long long x = valorEnum(nn(a)), y = valorEnum(nn(b)); return x < y ? -1 : x > y; }
static int32_t revuelve(const void *p, size_t n) { uint32_t h = 2166136261u; for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t *)p)[i]) * 16777619u; return (int32_t)h; }
uint8_t n_System_ValueType_InternalEquals(Obj *a, Obj *b, iptr r) { *(Obj **)r = nullptr; return b && nn(a)->k == b->k && !memcmp(caja(a), caja(b), a->k->tam); }
int32_t n_System_ValueType_InternalGetHashCode(Obj *a, iptr r) { *(Obj **)r = nullptr; return revuelve(caja(nn(a)), a->k->tam); }
int32_t n_System_Object_InternalGetHashCode(Obj *o) { return (int32_t)((uptr)o >> 3); }
uint8_t n_System_RuntimeType_Equals(Obj *a, Obj *b) { return a == b; }
uint8_t n_System_RuntimeType_op_Equality(Obj *a, Obj *b) { return a == b; }
uint8_t n_System_RuntimeType_op_Inequality(Obj *a, Obj *b) { return a != b; }
int32_t n_System_RuntimeType_GetHashCode(Obj *o) { return (int32_t)((uptr)o >> 3); }
V_System_RuntimeTypeHandle n_System_RuntimeType_get_TypeHandle(Obj *t) { V_System_RuntimeTypeHandle h{}; h.f_value = (iptr)deTipo(t); return h; }
iptr n_System_RuntimeTypeHandle_get_Value(iptr h) { return ((V_System_RuntimeTypeHandle *)h)->f_value; }
uint8_t n_System_Type_get_IsPointer(Obj *) { return 0; }
uint8_t n_System_Runtime_CompilerServices_RuntimeHelpers_IsReferenceOrContainsReferences(Clase *k) { return !(k->flags & 1) || k->nrefs; }
void n_System_Runtime_RuntimeImports_Memmove_wbarrier(iptr d, iptr s, uint32_t n, iptr k) { Clase *c = (Clase *)k; memmove((void *)d, (void *)s, n * (c->flags & 1 ? c->tam : sizeof(Obj *))); }
static bool igualDeleg(Obj *a, Obj *b) {
    if (a == b) return true;
    if (!a || !b || a->k != b->k) return false;
    Deleg *x = (Deleg *)a, *y = (Deleg *)b; Arr *l = (Arr *)x->lista, *m = (Arr *)y->lista;
    if (!l || !m) return !l && !m && x->f == y->f && x->obj == y->obj;
    if (l->n != m->n) return false;
    for (int i = 0; i < l->n; i++) if (!igualDeleg(l->o()[i], m->o()[i])) return false;
    return true;
}
uint8_t n_System_Delegate_op_Equality(Obj *a, Obj *b) { return igualDeleg(a, b); }
uint8_t n_System_Delegate_op_Inequality(Obj *a, Obj *b) { return !igualDeleg(a, b); }
uint8_t n_System_MulticastDelegate_Equals(Obj *a, Obj *b) { return igualDeleg(nn(a), b); }
int32_t n_System_MulticastDelegate_GetHashCode(Obj *a) { Deleg *d = (Deleg *)nn(a); return (int32_t)((uptr)d->f >> 2 ^ (uptr)d->obj >> 3); }
Obj *n_System_Delegate_get_Target(Obj *o) { Deleg *d = (Deleg *)nn(o); if (d->lista) d = (Deleg *)((Arr *)d->lista)->o()[((Arr *)d->lista)->n - 1]; return d->est ? nullptr : d->obj; }
void n_System_Threading_Monitor_Enter(Obj *, iptr r) { if (r) *(uint8_t *)r = 1; }
void n_System_Threading_Monitor_Exit(Obj *) {}
void n_System_GC_KeepAlive(Obj *) {}
int32_t n_System_Environment_get_CurrentManagedThreadId() { return 1; }

// ---- fechas ----
int64_t n_System_DateTime_GetSystemTimeAsFileTime() { return (int64_t)hora() * 10000000 + 116444736000000000ll; }
V_System_TimeSpan n_System_TimeZoneInfo_GetDateTimeNowUtcOffsetFromUtc(V_System_DateTime, iptr r) {
    if (r) *(uint8_t *)r = 0;
    time_t t = hora(); struct tm g = *gmtime(&t), l = *localtime(&t); g.tm_isdst = l.tm_isdst;
    V_System_TimeSpan s{}; s.f__ticks = (int64_t)difftime(mktime(&l), mktime(&g)) * 10000000; return s;
}
Obj *n_System_DateTimeFormat_Format(V_System_DateTime d, Obj *f, Obj *) {
    int64_t s = (int64_t)(d.f__dateData & 0x3fffffffffffffffull) / 10000000, dia = s / 86400, r = s % 86400;
    int64_t z = dia + 306, era = z / 146097, doe = z % 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int D = (int)(doy - (153 * mp + 2) / 5 + 1), M = (int)(mp < 10 ? mp + 3 : mp - 9), Y = (int)(yoe + era * 400 + (M <= 2));
    std::string p = texto_de(f), o; char b[16];
    if (p.size() < 2) p = "yyyy-MM-dd HH:mm:ss";
    for (size_t i = 0; i < p.size();) {
        size_t j = i; while (j < p.size() && p[j] == p[i]) j++;
        int n = (int)(j - i), v = p[i] == 'y' ? Y : p[i] == 'M' ? M : p[i] == 'd' ? D : p[i] == 'H' ? (int)(r / 3600) : p[i] == 'm' ? (int)(r / 60 % 60) : p[i] == 's' ? (int)(r % 60) : -1;
        if (v < 0) o.append(p, i, n); else { snprintf(b, sizeof b, "%0*d", n, n == 2 && p[i] == 'y' ? v % 100 : v); o += b; }
        i = j;
    }
    return cad(o);
}

// ---- archivos: el juego solo toca su carpeta de partida ----
Obj *n_System_IO_Path_Combine(Obj *a, Obj *b) { return cad(texto_de(nn(a)) + "/" + texto_de(nn(b))); }
uint8_t n_System_IO_File_Exists(Obj *r) { return tamArchivo(texto_de(r)) >= 0; }
Obj *n_System_IO_File_ReadAllText(Obj *r) {
    std::string p = texto_de(nn(r)); int64_t t = tamArchivo(p); std::vector<uint8_t> v;
    if (t < 0 || (t > 0 && !leeTrozo(p, 0, (size_t)t, v))) lanza(E_OPERACION, "no se pudo leer el archivo");
    return cad(std::string(v.begin(), v.end()));
}
static void escribeA(const std::string &p, const void *d, size_t n) {  // primero a un archivo aparte: un corte no deja la partida a medias
    std::string t = p + ".tmp";
    FILE *f = fopen(t.c_str(), "wb");
    bool ok = f && fwrite(d, 1, n, f) == n;
    if (f && fclose(f)) ok = false;
    if (ok) { remove(p.c_str()); ok = rename(t.c_str(), p.c_str()) == 0; }
    if (!ok) lanza(E_OPERACION, "no se pudo escribir el archivo");
}
void n_System_IO_File_WriteAllText(Obj *r, Obj *s) { std::string t = texto_de(s); escribeA(texto_de(nn(r)), t.data(), t.size()); }
void n_System_IO_File_Delete(Obj *r) { remove(texto_de(nn(r)).c_str()); }
void n_System_IO_File_Copy(Obj *a, Obj *b, uint8_t) { std::string p = texto_de(nn(a)); int64_t t = tamArchivo(p); std::vector<uint8_t> v; if (t < 0 || (t && !leeTrozo(p, 0, (size_t)t, v))) lanza(E_OPERACION, "no se pudo copiar"); escribeA(texto_de(nn(b)), v.data(), v.size()); }

// ---- JsonUtility ----
#ifdef MAQUINA
static const ClaseSer *ser(Clase *k) { return vm::ser(k); }
#else
extern const ClaseSer json_clases[];
static const ClaseSer *ser(Clase *k) { for (const ClaseSer *c = json_clases; c->k; c++) if (c->k == k) return c; return nullptr; }
#endif
static void escTexto(Obj *o, std::string &s) {
    s += '"';
    for (char c : texto_de(o)) { if (c == '"' || c == '\\') { s += '\\'; s += c; } else if (c == '\n') s += "\\n"; else if (c == '\r') s += "\\r"; else if (c == '\t') s += "\\t"; else if ((uint8_t)c < 32) { char b[8]; snprintf(b, 8, "\\u%04x", c); s += b; } else s += c; }
    s += '"';
}
static void escObj(Clase *k, const char *base, std::string &s);
static void escValor(int t, Clase *k, const char *p, std::string &s) {
    char b[40];
    switch (t) {
        case 1: s += *(uint8_t *)p ? "true" : "false"; break;
        case 2: snprintf(b, 40, "%d", (int)*(int32_t *)p); s += b; break;
        case 3: snprintf(b, 40, "%" PRId64, *(int64_t *)p); s += b; break;
        case 4: case 5: { snprintf(b, 40, "%.17g", t == 4 ? *(float *)p : *(double *)p); s += b; if (!strpbrk(b, ".en")) s += ".0"; break; }
        case 6: escTexto(*(Obj **)p, s); break;
        case 7: { Obj *o = *(Obj **)p; if (o) escObj(k, (char *)o, s); else { Obj *x = nuevo(k); construye(k, x); escObj(k, (char *)x, s); } break; }
        case 8: escObj(k, p, s); break;
    }
}
static size_t tamDe(int t, Clase *k) { return t == 1 ? 1 : t == 2 || t == 4 ? 4 : t == 3 || t == 5 ? 8 : t == 8 ? k->tam : sizeof(Obj *); }
static void escObj(Clase *k, const char *base, std::string &s) {
    const ClaseSer *c = ser(k); s += '{';
    for (int i = 0; c && i < c->n; i++) {
        const CampoSer &f = c->c[i]; const char *p = base + f.pos;
        if (i) s += ',';
        s += '"'; s += f.nombre; s += "\":";
        if (f.tipo < 9) { escValor(f.tipo, f.k, p, s); continue; }
        Obj *l = *(Obj **)p; Arr *a = (Arr *)l; int n = a ? a->n : 0;
        if (l && f.tipo == 10) { a = (Arr *)((Lista *)l)->datos; n = ((Lista *)l)->n; }
        s += '[';
        for (int j = 0; j < n; j++) { if (j) s += ','; escValor(f.elem, f.k, a->d() + j * tamDe(f.elem, f.k), s); }
        s += ']';
    }
    s += '}';
}
struct Json {
    const char *p, *f; bool mal = false;
    void sp() { while (p < f && isspace((uint8_t)*p)) p++; }
    bool come(char c) { sp(); if (p < f && *p == c) { p++; return true; } return false; }
    std::string texto() {
        std::string s; if (!come('"')) { mal = true; return s; }
        while (p < f && *p != '"') {
            if (*p != '\\') { s += *p++; continue; }
            if (++p >= f) break;
            char c = *p++;
            if (c == 'u' && f - p >= 4) { uint32_t u = (uint32_t)strtoul(std::string(p, 4).c_str(), nullptr, 16); p += 4; if (u >= 0xd800 && u < 0xdc00 && f - p >= 6 && p[0] == '\\' && p[1] == 'u') { u = 0x10000 + ((u & 0x3ff) << 10 | (strtoul(std::string(p + 2, 4).c_str(), nullptr, 16) & 0x3ff)); p += 6; }
                if (u < 0x80) s += (char)u; else if (u < 0x800) { s += (char)(0xc0 | u >> 6); s += (char)(0x80 | (u & 63)); } else { if (u < 0x10000) s += (char)(0xe0 | u >> 12); else { s += (char)(0xf0 | u >> 18); s += (char)(0x80 | (u >> 12 & 63)); } s += (char)(0x80 | (u >> 6 & 63)); s += (char)(0x80 | (u & 63)); } }
            else s += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c;
        }
        if (p >= f) mal = true; else p++;
        return s;
    }
    std::string palabra() { sp(); std::string s; while (p < f && !strchr(",]}: \n\r\t", *p)) s += *p++; if (s.empty()) mal = true; return s; }
    void salta(int h = 0) {
        sp(); if (p >= f || h > 64) { mal = true; return; }
        if (*p == '"') texto();
        else if (*p == '{') { p++; if (!come('}')) do { texto(); if (!come(':')) mal = true; salta(h + 1); } while (!mal && come(',')); if (p[-1] != '}' && !come('}')) mal = true; }
        else if (*p == '[') { p++; if (!come(']')) do salta(h + 1); while (!mal && come(',')); if (p[-1] != ']' && !come(']')) mal = true; }
        else palabra();
    }
};
static void leeObj(Json &j, Clase *k, char *base);
static void leeValor(Json &j, int t, Clase *k, char *p) {
    j.sp();
    if (j.p < j.f && *j.p == 'n') { j.palabra(); if (t >= 6 && t < 8) *(Obj **)p = nullptr; return; }
    if (t == 6) { *(Obj **)p = cad(j.texto()); return; }
    if (t == 7) { Obj *o = *(Obj **)p; if (!o) { *(Obj **)p = o = nuevo(k); construye(k, o); } leeObj(j, k, (char *)o); return; }
    if (t == 8) { leeObj(j, k, p); return; }
    if (j.p < j.f && strchr("{[\"", *j.p)) { j.salta(); return; }  // tipo distinto del esperado: se conserva lo que habia
    std::string s = j.palabra();
    if (t == 1) *(uint8_t *)p = s == "true" || s == "1";
    else if (t == 2) *(int32_t *)p = (int32_t)strtoll(s.c_str(), nullptr, 10);
    else if (t == 3) *(int64_t *)p = strtoll(s.c_str(), nullptr, 10);
    else if (t == 4) *(float *)p = strtof(s.c_str(), nullptr);
    else *(double *)p = strtod(s.c_str(), nullptr);
}
static void leeObj(Json &j, Clase *k, char *base) {
    const ClaseSer *c = ser(k);
    if (!j.come('{')) { j.salta(); return; }
    if (j.come('}')) return;
    do {
        std::string n = j.texto();
        if (!j.come(':')) { j.mal = true; return; }
        const CampoSer *f = nullptr;
        for (int i = 0; c && i < c->n; i++) if (n == c->c[i].nombre) f = &c->c[i];
        if (!f) { j.salta(); continue; }
        if (f->tipo < 9) { leeValor(j, f->tipo, f->k, base + f->pos); continue; }
        if (!j.come('[')) { j.salta(); continue; }
        size_t t = tamDe(f->elem, f->k); std::vector<char> v; int cn = 0;
        // La limpieza de memoria solo ocurre al final del cuadro: estos temporales estan a salvo.
        if (!j.come(']')) { do { std::vector<char> x(t + 8, 0); leeValor(j, f->elem, f->k, x.data()); v.insert(v.end(), x.begin(), x.begin() + t); cn++; } while (!j.mal && j.come(',')); if (!j.come(']')) j.mal = true; }
        Arr *a = (Arr *)nuevo_arr(f->arr, cn);
        if (cn) memcpy(a->d(), v.data(), v.size());
        if (f->tipo == 9) *(Obj **)(base + f->pos) = a;
        else { Lista *l = (Lista *)nuevo(f->lista); l->datos = a; l->n = cn; *(Obj **)(base + f->pos) = l; }
    } while (!j.mal && j.come(','));
    if (!j.come('}')) j.mal = true;
}
Obj *n_UnityEngine_JsonUtility_ToJsonInternal(Obj *o, uint8_t) { std::string s; if (!ser(nn(o)->k)) anota("SIN HACER: ToJson de %s", o->k->nombre); escObj(o->k, (char *)o, s); return cad(s); }
Obj *n_UnityEngine_JsonUtility_FromJsonInternal(Obj *t, Obj *o, Obj *tipo) {
    std::string s = texto_de(t); Json j{s.data(), s.data() + s.size()};
    if (!o) { Clase *k = deTipo(tipo); o = nuevo(k); construye(k, o); }
    leeObj(j, o->k, (char *)o);
    if (j.mal) lanza(E_ARGUMENTO, "JSON parse error");
    return o;
}

// ---- comparaciones de texto: sin reglas por idioma, letra a letra ----
static Obj *cambiaLetras(Obj *o, bool may) {
    Cad *a = (Cad *)nn(o), *b = (Cad *)nueva_cad(a->n);
    for (int i = 0; i < a->n; i++) { uint16_t c = a->c[i]; if (may) c = mayus(c); else if (mayus(c) == c && c > 32) for (int d : {32, 80, 1}) if (mayus((uint16_t)(c + d)) == c && c + d < 0x500) { c = (uint16_t)(c + d); break; } b->c[i] = c; }
    return b;
}
Obj *n_System_String_ToLower(Obj *o) { return cambiaLetras(o, false); }
Obj *n_System_String_ToUpper(Obj *o) { return cambiaLetras(o, true); }
Obj *n_System_String_ToLowerInvariant(Obj *o) { return cambiaLetras(o, false); }
Obj *n_System_String_ToUpperInvariant(Obj *o) { return cambiaLetras(o, true); }
uint8_t n_System_String_StartsWith__string(Obj *o, Obj *s) { Cad *a = (Cad *)nn(o), *b = (Cad *)nn(s); return a->n >= b->n && !memcmp(a->c, b->c, b->n * 2); }
uint8_t n_System_String_EndsWith__string(Obj *o, Obj *s) { Cad *a = (Cad *)nn(o), *b = (Cad *)nn(s); return a->n >= b->n && !memcmp(a->c + a->n - b->n, b->c, b->n * 2); }
int32_t n_System_String_IndexOf__string(Obj *o, Obj *s) { return n_System_Globalization_CompareInfo_IndexOfOrdinal(nullptr, o, s, 0, ((Cad *)nn(o))->n, 0); }
int32_t n_System_String_Compare__string_string(Obj *a, Obj *b) { if (!a || !b) return (a != nullptr) - (b != nullptr); return n_System_Globalization_CompareInfo_CompareOrdinalIgnoreCase(a, 0, ((Cad *)a)->n, b, 0, ((Cad *)b)->n); }
int32_t n_System_String_CompareTo__string(Obj *a, Obj *b) { return n_System_String_Compare__string_string(nn(a), b); }
uint16_t n_System_Char_ToUpper(uint16_t c) { return mayus(c); }
uint16_t n_System_Char_ToUpperInvariant(uint16_t c) { return mayus(c); }
uint16_t n_System_Char_ToLower(uint16_t c) { Cad *s = (Cad *)nueva_cad(1); s->c[0] = c; return ((Cad *)cambiaLetras(s, false))->c[0]; }
uint16_t n_System_Char_ToLowerInvariant(uint16_t c) { return n_System_Char_ToLower(c); }
// Con regla de comparacion: las impares no distinguen mayusculas.
static int buscaTexto(Obj *o, Obj *v, int ini, int n, int regla) { return n_System_Globalization_CompareInfo_IndexOfOrdinal(nullptr, o, v, ini, n, regla & 1); }
static int comparaTexto(Obj *a, Obj *b, int regla) {
    if (!a || !b) return (a != nullptr) - (b != nullptr);
    if (regla & 1) return n_System_Globalization_CompareInfo_CompareOrdinalIgnoreCase(a, 0, ((Cad *)a)->n, b, 0, ((Cad *)b)->n);
    Cad *x = (Cad *)a, *y = (Cad *)b;
    for (int i = 0; i < x->n && i < y->n; i++) if (int d = x->c[i] - y->c[i]) return d;
    return x->n - y->n;
}
int32_t n_System_String_IndexOf__string_i4_i4_StringComparison(Obj *o, Obj *v, int32_t i, int32_t n, int32_t r) { return buscaTexto(o, v, i, n, r); }
int32_t n_System_String_IndexOf__string_StringComparison(Obj *o, Obj *v, int32_t r) { return buscaTexto(o, v, 0, ((Cad *)nn(o))->n, r); }
int32_t n_System_String_LastIndexOf__string_i4_i4_StringComparison(Obj *o, Obj *v, int32_t ini, int32_t n, int32_t r) {
    int L = ((Cad *)nn(o))->n, m = ((Cad *)nn(v))->n; ini = ini < L ? ini : L - 1;
    for (int i = ini - m + 1; i >= 0 && i > ini - n; i--) if (buscaTexto(o, v, i, m, r) == i) return i;
    return -1;
}
uint8_t n_System_String_StartsWith__string_StringComparison(Obj *o, Obj *v, int32_t r) { int n = ((Cad *)nn(v))->n; return ((Cad *)nn(o))->n >= n && buscaTexto(o, v, 0, n, r) == 0; }
uint8_t n_System_String_EndsWith__string_StringComparison(Obj *o, Obj *v, int32_t r) { int n = ((Cad *)nn(v))->n, i = ((Cad *)nn(o))->n - n; return i >= 0 && buscaTexto(o, v, i, n, r) == i; }
uint8_t n_System_String_Equals__string_StringComparison(Obj *o, Obj *v, int32_t r) { return comparaTexto(nn(o), v, r) == 0; }
uint8_t n_System_String_Equals__string_string_StringComparison(Obj *a, Obj *b, int32_t r) { return comparaTexto(a, b, r) == 0; }
int32_t n_System_String_Compare__string_string_StringComparison(Obj *a, Obj *b, int32_t r) { return comparaTexto(a, b, r); }
int32_t n_System_String_Compare__string_string_bool(Obj *a, Obj *b, uint8_t sin) { return comparaTexto(a, b, sin ? 5 : 4); }
V_System_TimeSpan n_System_Text_RegularExpressions_Regex_InitDefaultMatchTimeout() { V_System_TimeSpan t{}; t.f__ticks = -10000; return t; }  // sin limite
#ifdef MAQUINA
void n_System_Threading_Timeout__cctor() { *(int64_t *)vm::campoClase("System.Threading.Timeout", "InfiniteTimeSpan") = -10000; }
#else
void n_System_Threading_Timeout__cctor() { E_System_Threading_Timeout.f_InfiniteTimeSpan_6735.f__ticks = -10000; }
#endif
