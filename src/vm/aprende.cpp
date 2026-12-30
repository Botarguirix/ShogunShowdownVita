// Prepara por adelantado las funciones que se usaron otras veces, en los huecos libres de cada cuadro, para que la primera vez no de tirones.
// La lista son solo numeros de fila en las librerias del usuario: aqui no hay nombres ni codigo del juego. Con otra version de una libreria, sus lineas no se usan.
#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "vm/vm.h"

namespace vm {
void (*alPreparar)(Fun *) = nullptr;   // la llama prepara()
static std::vector<Fun *> nuevas; static bool adelantando = false, escribe = false; static std::string archivo;

static uint32_t huella(Asm *a) { uint32_t h = 2166136261u ^ (uint32_t)a->b.size(); for (size_t i = 0; i < a->b.size(); i += 61) h = (h ^ a->b[i]) * 16777619u; return h; }

// ---- leer ----
namespace {
struct Lector {
    const char *p; const std::vector<Asm *> *l;
    bool num(uint32_t &v) { char *e; v = (uint32_t)strtoul(p, &e, 10); if (e == p) return false; p = e; return true; }
    Def *def() { uint32_t i, f; if (!num(i) || *p++ != '.' || !num(f) || i >= l->size() || !(*l)[i] || !f || f >= (*l)[i]->tipos.size()) return nullptr; return (*l)[i]->tipos[f]; }
    T *tipo(int hondo = 0) {
        while (*p == ' ') p++;
        if (hondo > 12) return nullptr;
        const char c = *p ? *p++ : 0; uint32_t n; T *e;
        switch (c) {
            case 'p': return num(n) && n < P_N ? prim((Prim)n) : nullptr;
            case 's': e = tipo(hondo + 1); return e ? hazDe(F_SZ, e) : nullptr;
            case 'q': e = tipo(hondo + 1); return e ? hazDe(F_PTR, e) : nullptr;
            case 'r': e = tipo(hondo + 1); return e ? hazDe(F_REF, e) : nullptr;
            case 'm': if (!num(n)) return nullptr; e = tipo(hondo + 1); return e ? hazDe(F_MD, e, (int)n) : nullptr;
            case 'c': { Def *d = def(); if (!d) return nullptr; if (!d->ngen) return simple(d); Ts a; for (int i = 0; i < d->ngen; i++) { T *x = tipo(hondo + 1); if (!x) return nullptr; a.push_back(x); } return hazClase(d, a); }
        }
        return nullptr;
    }
};
}
// Las listas se leen linea a linea segun se avanza, para no alargar el arranque.
struct Lista { std::string s; size_t i = 0; std::vector<Asm *> l; bool vale = true, propia = false; };
static std::vector<Lista> listas;
static void abre(const std::string &ruta, bool propia) {
    FILE *f = ruta.empty() ? nullptr : fopen(ruta.c_str(), "rb"); if (!f) return;
    listas.emplace_back(); Lista &x = listas.back(); x.propia = propia; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) x.s.append(b, n);
    fclose(f);
}
static Fun *una(Lista &x) {   // lee una linea; nulo si no nombra una funcion que valga
    const size_t j = x.s.find('\n', x.i); if (j == std::string::npos) { x.i = x.s.size(); return nullptr; }   // una linea a medio escribir no cuenta
    x.s[j] = 0; const char *q = &x.s[x.i]; x.i = j + 1;
    if (*q == 'N') x.l.clear();
    else if (*q == 'A') { char nom[128]; unsigned h; Asm *a = nullptr; if (sscanf(q + 1, "%127s %u", nom, &h) == 2 && !strpbrk(nom, "/\\:")) { a = carga(nom); if (a && huella(a) != h) { a = nullptr; x.vale = false; } } x.l.push_back(a); }
    else if (*q == 'F') {
        Lector r{q + 1, &x.l}; uint32_t o, met, nm; T *t; Def *d;
        if (!r.num(o) || !(t = r.tipo()) || t->abierto) return nullptr;
        while (*r.p == ' ') r.p++;
        if (!(d = r.def()) || *r.p++ != '.' || !r.num(met) || !r.num(nm)) return nullptr;
        d->carga(); if (met >= d->met.size() || nm != d->met[met].ngen) return nullptr;
        Ts ma; for (uint32_t k = 0; k < nm; k++) { T *z = r.tipo(); if (!z || z->abierto) return nullptr; ma.push_back(z); }
        return usa(t, &d->met[met], ma, o != 0);
    }
    return nullptr;
}

// ---- apuntar ----
static std::vector<Asm *> escritas;
static int indice(Asm *a, std::string &cab) {
    for (size_t i = 0; i < escritas.size(); i++) if (escritas[i] == a) return (int)i;
    char b[200]; snprintf(b, sizeof b, "A %s %u\n", a->nombre.c_str(), (unsigned)huella(a)); cab += b; escritas.push_back(a); return (int)escritas.size() - 1;
}
static bool pon(std::string &s, std::string &cab, T *t) {
    switch (t->f) {
        case F_PRIM: s += " p" + std::to_string(t->prim); return true;
        case F_CLASE: s += " c" + std::to_string(indice(t->d->a, cab)) + "." + std::to_string(t->d->fila); for (T *x : t->a) if (!pon(s, cab, x)) return false; return true;
        case F_SZ: s += " s"; return pon(s, cab, t->e);
        case F_PTR: s += " q"; return pon(s, cab, t->e);
        case F_REF: s += " r"; return pon(s, cab, t->e);
        case F_MD: s += " m" + std::to_string(t->n); return pon(s, cab, t->e);
        default: return false;
    }
}
static void apunta(Fun *f) { if (!adelantando && !f->enLista) nuevas.push_back(f); }
int guardaAprendidas() {
    if (!escribe || !listas.empty()) return 0;   // hasta leer las listas enteras no se sabe cuales son nuevas
    nuevas.erase(std::remove_if(nuevas.begin(), nuevas.end(), [](Fun *f) { return f->enLista; }), nuevas.end()); if (nuevas.empty()) return 0;
    std::string s = escritas.empty() ? "N\n" : ""; int n = 0;
    for (Fun *f : nuevas) {
        f->enLista = true;
        std::string l = "F" + std::to_string((int)f->original), cab; Def *d = f->m->de; const bool bien = pon(l, cab, f->t);
        l += " " + std::to_string(indice(d->a, cab)) + "." + std::to_string(d->fila) + "." + std::to_string(f->m - d->met.data()) + " " + std::to_string(f->ma.size());
        bool b2 = bien; for (T *x : f->ma) b2 = b2 && pon(l, cab, x);
        s += cab; if (b2) { s += l + "\n"; n++; }
    }
    nuevas.clear();
    if (FILE *f = fopen(archivo.c_str(), "ab")) { fwrite(s.data(), 1, s.size(), f); fclose(f); }
    return n;
}
void iniciaAprendidas(const std::string &defabrica, const std::string &propio) {
    abre(defabrica, false); abre(propio, true);
    if (!propio.empty()) { archivo = propio; escribe = true; alPreparar = apunta; }
}
int adelanta(uint64_t (*reloj)(), uint64_t us) {   // devuelve cuantas ha preparado; para al pasar de us
    if (listas.empty()) return 0;
    const uint64_t t = reloj(); int n = 0; adelantando = true;
    do {
        Lista &x = listas.front();
        if (x.i >= x.s.size()) { if (x.propia && !x.vale) remove(archivo.c_str()); listas.erase(listas.begin()); continue; }   // de otra version: se empieza de nuevo
        if (Fun *f = una(x)) { f->enLista = true; if (f->tipo == F_SIN) { prepara(f); n++; } }
    } while (!listas.empty() && reloj() - t < us);
    adelantando = false; return n;
}
}
