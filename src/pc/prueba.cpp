// Solo PC: ejecuta los calculos traducidos con los mismos datos que el codigo original y compara bit a bit.
#ifdef PRUEBA
#include <cstdio>
#include <map>
#include <sstream>
#include <fstream>
#include "rt/rt.h"
struct Prueba { const char *asm_; uint32_t ficha; const char *nombre; int (*f)(const uint32_t *, uint32_t *); };
extern const Prueba pruebas[];
CON_CAPTURA static bool prueba1(const Prueba *p, const uint32_t *a, uint32_t *r, int *n) {
    Marco x0; MARCO(0);
    if (SJ(x0.jb)) { cima_exc = x0.prev; return false; }
    *n = p->f(a, r);
    cima_exc = x0.prev;
    return true;
}
// linea: ensamblado ficha | entradas en hex | resultado en hex, o E si el original lanza una excepcion
int pruebaEstaticos(const char *ent, const char *sal) {
    std::ifstream f(ent); std::ofstream o(sal); std::string l;
    iniTextos();
    std::map<std::string, const Prueba *> m;
    for (const Prueba *p = pruebas; p->f; p++) m[std::string(p->asm_) + " " + std::to_string(p->ficha)] = p;
    int casos = 0, igual = 0, ulp = 0, mal = 0; std::map<std::string, int> por, malos;
    while (std::getline(f, l)) {
        size_t a = l.find('|'), b = l.find('|', a + 1);
        const Prueba *p = m[l.substr(0, a)];
        if (!p) { o << "falta " << l << "\n"; mal++; continue; }
        uint32_t en[32] = {}, r[16] = {}, e[16] = {}; int ne = 0, n = 0, k = 0;
        std::istringstream si(l.substr(a + 1, b - a - 1)), se(l.substr(b + 1)); si >> std::hex; se >> std::hex;
        while (k < 32 && si >> en[k]) k++;
        bool ex = l[b + 1] == 'E';
        if (!ex) while (ne < 16 && se >> e[ne]) ne++;
        bool ok = prueba1(p, en, r, &n); casos++; por[p->nombre]++;
        bool bien = ok != ex, cerca = bien;
        if (bien && ok) for (int i = 0; i < ne; i++) if (r[i] != e[i]) {
            float x = f_bits(r[i]), y = f_bits(e[i]);
            if (x != x && y != y) continue;
            bien = false;
            if (!(std::fabs(x - y) <= 2e-6f * std::fmax(1.f, std::fabs(y)))) cerca = false;
        }
        if (bien) igual++; else if (cerca) ulp++; else { mal++; malos[p->nombre]++; if (mal < 200) { o << p->nombre << " " << l << " -> " << (ok ? "" : "E"); for (int i = 0; i < ne; i++) o << " " << std::hex << r[i]; o << "\n"; } }
    }
    printf("%zu funciones, %d casos: %d identicos bit a bit, %d en el ultimo decimal, %d distintos\n", por.size(), casos, igual, ulp, mal);
    for (auto &x : malos) printf("  distinto: %s (%d)\n", x.first.c_str(), x.second);
    return mal ? 1 : 0;
}
#endif
