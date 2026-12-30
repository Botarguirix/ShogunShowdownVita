// Version de PC sin ventana: ejecuta el juego un numero de cuadros y guarda capturas BMP.
#include <atomic>
#include <thread>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "rt/guardado.h"
#ifdef MAQUINA
#include "rt/guardado.h"
#include "rt/rt.h"
#include "vm/cil.h"
#include "vm/vm.h"
namespace vm { void pilaDe(Obj *); }
#endif
#include "audio/audio.h"
#include "pc/pinta_pc.h"
#include "prepara/prepara.h"
#include "mods/mods.h"
#include "rt/motor.h"

void anota(const char *f, ...) { va_list v; va_start(v, f); vprintf(f, v); va_end(v); putchar('\n'); fflush(stdout); }

// PILA=1: camino hasta cada excepcion, para resolver con tools/pila.sh
extern "C" { extern char __ImageBase; unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long, unsigned long, void **, unsigned long *); }
struct Obj; extern void (*alLanzar)(Obj *);
extern "C" void *__stdcall SetUnhandledExceptionFilter(void *);
static void pila(Obj *);
static long __stdcall caida(void **e) { printf("CAIDA %lx\n", *(unsigned long *)e[0]); const char *cx = (const char *)e[1]; unsigned long long ip = *(unsigned long long *)(cx + 0xF8), *sp = *(unsigned long long **)(cx + 0x98), b = (unsigned long long)&__ImageBase;
    printf("PILA %llx", ip - b + 0x140000000ull); for (int i = 0, n = 0; i < 1500 && n < 40; i++) if (sp[i] > b + 0x1000 && sp[i] < b + 0x3000000) { n++; printf(" %llx", sp[i] - b + 0x140000000ull - 1); } puts(""); fflush(stdout); _exit(3); }
static void pila(Obj *) { void *p[40]; int n = RtlCaptureStackBackTrace(1, 40, p, nullptr); printf("PILA"); for (int i = 0; i < n; i++) printf(" %llx", (unsigned long long)((char *)p[i] - &__ImageBase) + 0x140000000ull - 1); puts(""); }

static void miraRama(Nodo *n, int k) {  // MIRA=nombre: arbol del objeto al terminar
    const float *m = n->mundo.m; std::string s;
    for (auto &c : n->comps) { s += " " + std::to_string(c->clase) + (c->enc ? "" : "(no)"); if (c->clase == 114) s += c->nombre; if (c->clase == 95) { Animador *a = (Animador *)c.get(); s += "[estado " + std::to_string(a->estado) + ">" + std::to_string(a->sig) + "]"; } if (c->clase == 212) { auto *d = (Dibujable *)c.get(); char b[90]; snprintf(b, 90, "[%s %.2f,%.2f,%.2f,%.2f capa %d ord %d masc %d]", d->img ? d->img->nombre.c_str() : "-", d->color[0], d->color[1], d->color[2], d->color[3], d->capaOrden, d->orden, d->mascara); s += b; } }
    printf("%*s%s%s%s en %.2f %.2f %.2f esc %.2f capa %d:%s\n", k * 2, "", n->nombre.c_str(), n->activo ? "" : " (apagado)", n->visible ? "" : " (no se ve)", m[3], m[7], m[11], m[0], n->capa, s.c_str());
    for (Sitio *h : n->sitio->hijos) miraRama(h->nodo, k + 1);
}
static bool captura(Mundo &w, const char *ruta, bool cuenta) {
    w.prepara();
    if (const char *q = getenv("HOJA")) w.recursos([&](Cosa *c) {  // HOJA=nombre: guarda la textura en crudo (ancho_alto) y dice donde esta cada imagen
        if (c->clase == 28 && ((Textura *)c)->nombre == q) { Textura *t = (Textura *)c; std::vector<uint8_t> b; w.pixeles(*t, b); std::string r = "build/tmp/hoja_" + std::to_string(t->ancho) + "_" + std::to_string(t->alto) + ".raw"; if (FILE *f = fopen(r.c_str(), "wb")) { fwrite(b.data(), 1, b.size(), f); fclose(f); } }
        if (c->clase == 213) { Imagen *i = (Imagen *)c; if (i->nombre.rfind(q, 0) == 0) printf("IMAGEN %s en %s %.0f %.0f %.0f %.0f\n", i->nombre.c_str(), i->tex ? i->tex->nombre.c_str() : "-", i->trect[0], i->trect[1], i->trect[2], i->trect[3]); }
    });
    if (getenv("POLVOS")) for (auto *v : {&w.nodos, &w.moldes}) for (auto &n : *v) for (auto &c : n->comps) if (c->clase == 198 || c->clase == 96) { std::string s = n->nombre; for (Sitio *q = n->sitio->padre; q; q = q->padre) s = q->nodo->nombre + "/" + s; printf("%s %s\n", c->clase == 96 ? "ESTELA" : "POLVO", s.c_str()); }
    if (getenv("MASCARAS")) {
        std::map<std::string, int> r;
        for (auto &n : w.nodos) if (n->visible) for (auto &c : n->comps) if (c->enc && (c->clase == 331 || c->clase == 212 || c->clase == 199 || c->clase == 96)) {
            Pinta *p = (Pinta *)c.get(); char b[300];
            if (c->clase == 331) { Mascara *m = (Mascara *)p; auto &q = n->mundo.m; snprintf(b, sizeof b, "MASCARA %s %s en %.2f %.2f esc %.2f %.2f rango %d capas %d..%d orden %d..%d", n->nombre.c_str(), m->img ? m->img->nombre.c_str() : "-", q[3], q[7], q[0], q[5], m->rango, m->capaB, m->capaA, m->ordenB, m->ordenA); r[b]++; }
            else { snprintf(b, sizeof b, "pinta clase %d mascara %d capa %d material %s", c->clase, p->mascara, p->capaOrden, p->mat ? p->mat->nombre.c_str() : "-"); r[b]++; }
        }
        for (auto &n : w.nodos) for (auto &c : n->comps) if (c->clase == 331) if (auto *im = ((Mascara *)c.get())->img) {
            static std::map<const Imagen *, bool> v; if (v[im]) continue; v[im] = true;
            std::vector<uint8_t> q; w.pixeles(*im->tex, q); int W = im->tex->ancho, H = im->tex->alto;
            printf("FORMA %s trect %.0f %.0f %.0f %.0f desp %.1f %.1f rect %.0fx%.0f pivote %.2f %.2f tex %dx%d\n", im->nombre.c_str(), im->trect[0], im->trect[1], im->trect[2], im->trect[3], im->tdesp[0], im->tdesp[1], im->rect[2], im->rect[3], im->pivote[0], im->pivote[1], W, H);
            for (int y = (int)(im->trect[1] + im->trect[3]) - 1; y >= im->trect[1]; y -= y > im->trect[1] + im->trect[3] - 8 || y < im->trect[1] + 8 ? 1 : 24) { int a = 0, b = 0, h = 0; for (int x = (int)im->trect[0]; x < im->trect[0] + im->trect[2]; x++) if (q[(y * W + x) * 4 + 3] > 100) { if (!h++) a = x; b = x; } printf("  y%d: %d..%d (%d)\n", y, a, b, h); }
        }
        printf("== %s\n", ruta); for (auto &x : r) printf("%5d %s\n", x.second, x.first.c_str());
    }
    if (const char *q = cuenta ? getenv("MIRA") : nullptr) for (auto &n : w.nodos) if (n->nombre == q) miraRama(n.get(), 0);
    static Pintura p; juntaLuces(p); juntaEfectos(p); p.compone(w); modsPinta(p);
    if (cuenta) { printf("dibujo: luces %zu tandas %zu puntos, baja %zu/%zu, alta %zu/%zu\n", p.luces.t.size(), p.luces.p.size(), p.baja.t.size(), p.baja.p.size(), p.alta.t.size(), p.alta.p.size());
        for (auto *e : {&p.efBaja, &p.efAlta}) printf("efectos: brillo %.2f umbral %.2f expo %.2f contraste %.1f filtro %.2f %.2f %.2f satura %.1f borde %.2f cromo %.2f grano %.2f\n", e->brillo, e->umbral, e->expo, e->contraste, e->filtro[0], e->filtro[1], e->filtro[2], e->satura, e->vFuerza, e->cromo, e->grano); }
    if (getenv("TANDAS")) for (auto *l : {&p.luces, &p.baja, &p.alta}) { printf("== lamina\n"); for (const Tanda &t : l->t) {  // que se pinta y cuanto ocupa
        double ar = 0; float am = 9, aM = 0, ma = 0; for (int i = t.ini; i + 2 < t.ini + t.n; i += 3) { const Punto *q = &l->p[i]; ar += std::fabs((q[1].x - q[0].x) * (q[2].y - q[0].y) - (q[2].x - q[0].x) * (q[1].y - q[0].y)) / 2; for (int j = 0; j < 3; j++) { am = std::min(am, q[j].c[3]); aM = std::max(aM, q[j].c[3]); ma = std::max({ma, q[j].c[0], q[j].c[1], q[j].c[2]}); } }
        printf("%-34s %5d puntos area %8.0f alfa %.3f-%.3f color max %.2f suma %d forma %d cambio %d\n", t.tex->nombre.c_str(), t.n, ar, am, aM, ma, t.suma, t.forma, t.cambio != nullptr); } }
    Lienzo2 lz(kAncho, kAlto); pintaFinal(w, p, lz); const std::vector<float> &img = lz.p;
    FILE *f = fopen(ruta, "wb"); if (!f) return false;
    uint32_t n = kAncho * kAlto * 3; uint8_t h[54] = {'B', 'M'};
    auto p32 = [&](int o, uint32_t v) { for (int i = 0; i < 4; i++) h[o + i] = v >> (8 * i); };
    p32(2, 54 + n); p32(10, 54); p32(14, 40); p32(18, kAncho); p32(22, kAlto); h[26] = 1; h[28] = 24; p32(34, n);
    std::vector<uint8_t> b; b.reserve(n);
    for (int y = kAlto - 1; y >= 0; y--) for (int x = 0; x < kAncho; x++) for (int i = 2; i >= 0; i--) b.push_back((uint8_t)(std::clamp(img[(y * kAncho + x) * 3 + i], 0.f, 1.f) * 255 + .5f));
    fwrite(h, 1, 54, f); fwrite(b.data(), 1, n, f);
    return fclose(f) == 0;
}

void perfila();
#ifdef VMPERF
namespace vm { void costesDe(bool ver); }
#endif
int main(int argc, char **argv) {
    if (getenv("PERFIL")) perfila();
    if (getenv("PINTA")) pintaQue = atoi(getenv("PINTA"));
#ifdef PRUEBA
    if (argc == 4 && !strcmp(argv[1], "--prueba")) return pruebaEstaticos(argv[2], argv[3]);
#endif
    if (argc == 4 && !strcmp(argv[1], "--prepara")) {  // lo mismo que hace la Vita la primera vez
        std::string e = prepara::revisa(argv[2], argv[3]); if (e.empty()) e = prepara::haz(argv[2], argv[3], nullptr);
        puts(e.empty() ? "datos preparados" : e.c_str()); return e.empty() ? 0 : 1;
    }
    if (argc < 4) { puts("uso: shogun_pc <carpeta _Data> <escena> <captura.bmp> [cuadros a avanzar]\n  PARTIDA=carpeta BOTONES=archivo IDIOMA=es TRAZA=1 LIMPIA_SIEMPRE=1 FOTOS=100,200 (captura_100.bmp...)"); return 2; }
    if (const char *e = getenv("PARTIDA")) motorPartida = e;
    if (const char *e = getenv("AZAR")) motorHoraFija = atoll(e);
    if (const char *e = getenv("IDIOMA")) motorIdioma = e;
    if (const char *e = getenv("BOTONES")) if (!motorBotones(e)) { puts("no se pudo leer BOTONES"); return 1; }
    if (getenv("PILA")) {
        alLanzar = pila; SetUnhandledExceptionFilter((void *)caida);
#ifdef VMPILA
        alLanzar = vm::pilaDe;
#endif
    }
#ifdef MAQUINA
    vm::carpetas = {getenv("PROPIAS") ? getenv("PROPIAS") : "build/cs", std::string(argv[1]) + "/Managed"};  // la logica se lee de las librerias del juego
    if (getenv("FUNCIONES") || getenv("APRENDE")) vm::iniciaAprendidas(getenv("FUNCIONES") ? getenv("FUNCIONES") : "", getenv("APRENDE") ? getenv("APRENDE") : "");  // ADELANTA=us por cuadro
    if (getenv("LIBRERIAS")) atexit([] { std::string l; const size_t n = vm::bytesLibrerias(&l); printf("librerias: %.1f MiB, %d funciones, %d operaciones: %s\n", n / 1048576.0, vm::funciones, vm::operaciones, l.c_str()); });
#endif
    Mundo w(argv[1]);
    modsInicia(w, getenv("MODS") ? getenv("MODS") : "", "recursos/fuentes");  // MODS=carpeta con mods.ini
    if (!w.cargaEscena(argv[2])) { puts("no se pudo cargar la escena"); return 1; }
    if (!audio::abre(argv[1], getenv("CABECERAS") ? getenv("CABECERAS") : "work/datos")) puts("AVISO sin cabeceras.bin: no habra sonido");
    FILE *wav = getenv("SONIDO") ? fopen(getenv("SONIDO"), "wb") : nullptr;
    if (wav) fseek(wav, 44, SEEK_SET);
    long muestras = 0;
    int avance = argc > 4 ? atoi(argv[4]) : 0;
    std::string fotos = std::string(",") + (getenv("FOTOS") ? getenv("FOTOS") : "") + ",", base = argv[3];
    base = base.substr(0, base.rfind('.'));
    if (avance) {
        if (getenv("LIMPIA_SIEMPRE")) motorLimiteMemoria = 0;
        bool traza = getenv("TRAZA") != nullptr;
        std::map<int, std::string> antes;
        guardado::empieza(); std::atomic<bool> acaba{false};   // como en la Vita: guarda un hilo aparte. TARJETA=ms: imita una tarjeta lenta
        std::thread escritor([&] { const int lenta = getenv("TARJETA") ? atoi(getenv("TARJETA")) : 0; while (!acaba) { if (guardado::paso()) std::this_thread::sleep_for(std::chrono::milliseconds(lenta)); else std::this_thread::sleep_for(std::chrono::milliseconds(2)); } });
        motorInicia(w, atoi(argv[2] + 5));
        for (int i = 1; i <= avance && !motorSalir; i++) {
#ifdef MAQUINA
            if (getenv("ADELANTA")) vm::adelanta([]() -> uint64_t { return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }, atoi(getenv("ADELANTA")));
            const int fa = vm::funciones;
#endif
            auto t0 = std::chrono::steady_clock::now();
            motorCuadro(1 / 60.f);
#ifdef MAQUINA
            if (getenv("TIEMPOS") && vm::funciones - fa > 20) printf("cuadro %d: %d funciones nuevas\n", i, vm::funciones - fa);
#endif
            double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            if (getenv("TIEMPOS") && ms > 2) printf("cuadro %d: %.1f ms\n", i, ms);
#ifdef VMPERF
            vm::costesDe(i > 2 && ms > atof(getenv("TIEMPOS")));   // TIEMPOS=ms: desglosa los cuadros mas largos
#endif
            static int16_t son[4096 * 2]; static const int kSon = getenv("RITMO") ? std::min(4096, 44100 / std::max(11, atoi(getenv("RITMO")))) : 735;  // RITMO=40: el sonido avanza como si fuera a 40 FPS
            audio::mezcla(son, kSon);
            if (const char *m = audio::aviso()) printf("AVISO %s (cuadro %d)\n", m, i);
            if (wav) { fwrite(son, 4, kSon, wav); muestras += kSon; }
            if (fotos.find("," + std::to_string(i) + ",") != std::string::npos) captura(w, (base + "_" + std::to_string(i) + ".bmp").c_str(), false);
            if (!traza) continue;
            w.prepara();
            for (const Dibujo &g : w.dibujos) if (const Dibujable *d = dynamic_cast<const Dibujable *>(g.c)) if (antes[d->id] != d->img->nombre) { printf("T %d %s %s\n", i, d->nodo->nombre.c_str(), d->img->nombre.c_str()); antes[d->id] = d->img->nombre; }
        }
        acaba = true; escritor.join(); guardado::vuelca();
        EstadoMotor e = motorEstado();
        printf("logica: %d guiones, %d omitidos, %d corrutinas, %d excepciones, t=%.3f, %.1f KiB en %zu objetos, %d limpiezas%s\n", e.guiones, e.omitidos, e.corrutinas, e.errores, e.tiempo, e.bytes / 1024.0, e.objetos, e.limpiezas, motorSalir ? ", SALIR" : "");
    }
    if (wav) {
        uint32_t d = muestras * 4; uint8_t h[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0};
        auto p = [&](int o, uint32_t v) { for (int i = 0; i < 4; i++) h[o + i] = v >> (8 * i); };
        p(4, d + 36); p(24, 44100); p(28, 176400); h[32] = 4; h[34] = 16; memcpy(h + 36, "data", 4); p(40, d);
        fseek(wav, 0, SEEK_SET); fwrite(h, 1, 44, wav); fclose(wav);
    }
#ifdef MAQUINA
    printf("funciones apuntadas: %d\n", vm::guardaAprendidas());
#endif
    bool ok = captura(w, argv[3], true);
    for (auto &a : w.avisos) printf("AVISO %s\n", a.c_str());
    printf("archivos en memoria: %.1f MiB, avisos: %zu\n", w.bytesArchivos() / 1048576.0, w.avisos.size());
    return ok ? 0 : 1;
}
