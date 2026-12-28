// Solo PC: comprueba la maquina. Ejecuta los calculos de work/casos.txt y los compara con lo que dio el juego original.
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

#include "vm/vm.h"

void anota(const char *f, ...) { va_list v; va_start(v, f); vprintf(f, v); va_end(v); puts(""); }
static __attribute__((noinline)) bool uno(vm::Fun *f, uint64_t *F) { Marco x; x.prev = cima_exc; cima_exc = &x; if (SJ(x.jb)) { cima_exc = x.prev; return false; } vm::corre(f, F); cima_exc = x.prev; return true; }
extern "C" { extern char __ImageBase; void *__stdcall SetUnhandledExceptionFilter(void *); }
static long __stdcall cae(void **e) { const char *x = (const char *)e[1]; unsigned long long ip = *(unsigned long long *)(x + 0xF8), *sp = *(unsigned long long **)(x + 0x98), b = (unsigned long long)&__ImageBase; printf("CAIDA %lx\nPILA %llx", *(unsigned long *)e[0], ip - b + 0x140000000ull); for (int i = 0, n = 0; i < 400 && n < 24; i++) if (sp[i] > b && sp[i] < b + 0x400000) { printf(" %llx", sp[i] - b + 0x140000000ull); n++; } puts(""); fflush(stdout); _Exit(3); }
extern void (*alLanzar)(Obj *);
namespace vm { void pilaDe(Obj *); }
int main(int c, char **v) {
    SetUnhandledExceptionFilter((void *)cae);
#ifdef VMPILA
    if (getenv("PILA")) alLanzar = vm::pilaDe;
#endif
    if (c < 4) { puts("uso: prueba_vm <librerias propias> <Managed> <casos.txt> [repeticiones]"); return 2; }
    vm::carpetas = {v[1], v[2]}; const auto t0 = std::chrono::steady_clock::now(); vm::carga("mscorlib"); iniTextos();
    if (vm::carga("Ensayo")) {   // nuestro ensayo: "caso n resultado"
        vm::Asm *a = vm::carga("Ensayo"); vm::Def *d = a->busca("Ensayo"); vm::Fun *f = vm::usa(vm::simple(d), d->metodo("Caso"), {}); std::ifstream e(v[3]); std::string l; int bien = 0, mal = 0; const int solo = c > 4 ? atoi(v[4]) : -1;
        while (std::getline(e, l)) {
            std::istringstream s(l); int q, n; std::string r; s >> q >> n >> r; if (solo >= 0 && q != solo) continue;
            uint64_t *F = vm::entra(); F[0] = (uint32_t)q; F[1] = (uint32_t)n; const bool ok = uno(f, F); int64_t x; memcpy(&x, F, 8); vm::sale(F); const std::string y = ok ? std::to_string(x) : "E";
            if (y == r) bien++; else { mal++; printf("distinto caso %d n %d: %s, original %s%s%s\n", q, n, y.c_str(), r.c_str(), ok ? "" : " ", ok ? "" : exc_act->k->nombre); }
        }
        printf("ensayo: %d iguales, %d distintos\n", bien, mal); return mal != 0;
    }
    std::ifstream e(v[3]); std::string l; int casos = 0, igual = 0, cerca = 0, mal = 0; std::map<std::string, int> por; const int rep = c > 4 ? atoi(v[4]) : 1; double t = 0;
    while (std::getline(e, l)) {
        const size_t a = l.find('|'), b = l.find('|', a + 1), z = l.find(' '); vm::Asm *as = vm::carga(l.substr(0, z)); const vm::RefMet &r = as->metodo((uint32_t)std::stoul(l.substr(z + 1, a - z - 1)));
        vm::Fun *f = vm::usa(r.t, r.m, {}); uint32_t en[32] = {}, re[32] = {}; int n = 0, ne = 0; std::istringstream si(l.substr(a + 1, b - a - 1)), se(l.substr(b + 1)); si >> std::hex; se >> std::hex;
        while (n < 32 && si >> en[n]) n++;
        const bool ex = l[b + 1] == 'E'; if (!ex) while (ne < 32 && se >> re[ne]) ne++;
        uint64_t *F = vm::entra(); bool ok = false; const auto h = std::chrono::steady_clock::now();
        for (int i = 0; i < rep; i++) { uint32_t s = 0; int k = 0; for (vm::T *p : r.m->pars) { const uint32_t w = (vm::info(p)->tam + 3) / 4; F[s] = 0; memcpy(F + s, en + k, w * 4); k += (int)w; s += vm::casillas(p); } ok = uno(f, F); vm::sale(F); }
        t += std::chrono::duration<double>(std::chrono::steady_clock::now() - h).count(); casos++; por[vm::nombreMet(r.m)]++;
        bool bien = ok != ex && f->tipo != vm::F_CEROS, casi = bien; const uint32_t *q = (uint32_t *)F;
        if (bien && ok) for (int i = 0; i < ne; i++) if (q[i] != re[i]) { const float x = f_bits(q[i]), y = f_bits(re[i]); if (x != x && y != y) continue; bien = false; if (!(std::fabs(x - y) <= 2e-6f * std::fmax(1.f, std::fabs(y)))) casi = false; }
        if (bien) igual++; else if (casi) cerca++; else if (mal++ < 20) printf("distinto %s: %s -> %s %x %x\n", vm::nombreMet(r.m).c_str(), l.c_str(), ok ? "" : "E", q[0], q[1]);
    }
    printf("%zu funciones, %d casos: %d identicos, %d en el ultimo decimal, %d distintos | %d preparadas, %d operaciones | %.3f s de ejecucion, %.3f s en total\n", por.size(), casos, igual, cerca, mal, vm::funciones, vm::operaciones, t, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    return mal ? 1 : 0;
}
