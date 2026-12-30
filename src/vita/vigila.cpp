// Solo para buscar parones (compilar con -DVIGILA -DVMPILA): otro hilo mira si un cuadro se alarga y apunta en vigila.txt que se esta haciendo,
// con lo que tarda pedir y soltar memoria. No entra en las versiones normales.
#ifdef VIGILA
#include <psp2/types.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
extern "C" { int sceIoOpen(const char *, int, int); int sceIoWrite(int, const void *, unsigned); int sceIoClose(int); }
namespace vm { int diMedias(char *b, int n); }
volatile uint64_t vigilaCuadro = 0;   // cuando empezo el cuadro
static SceUID principal; static uint32_t suelo, techo;
struct Cuenta { volatile uint32_t n, us, max, tam; }; static Cuenta cu[2];   // pedir, soltar
static volatile uint32_t arN[8], arUs[8], arMax[8], arEn, arDesde; static const char *const kAr[8] = {"", "abrir", "escribir", "leer", "cerrar", "borrar", "renombrar", "mirar"};
static volatile uint32_t dentro, dentroTam, dentroDesde;
static uint32_t ya() { return (uint32_t)sceKernelGetProcessTimeWide(); }
static bool mia() { uint32_t s; __asm__ volatile("mov %0, sp" : "=r"(s)); return s >= suelo && s < techo; }
struct Mide {
    int q; uint32_t t, tam; bool m;
    Mide(int q, uint32_t tam) : q(q), tam(tam), m(mia() && !dentro) { if (m) { t = ya(); dentroTam = tam; dentroDesde = t; dentro = q + 1; } }
    ~Mide() { if (m) { const uint32_t d = ya() - t; dentro = 0; Cuenta &c = cu[q]; c.n = c.n + 1; c.us = c.us + d; if (d > c.max) { c.max = d; c.tam = tam; } } }
};
extern "C" {
void *__real__malloc_r(struct _reent *, size_t); void __real__free_r(struct _reent *, void *);
void *__wrap__malloc_r(struct _reent *r, size_t n) { Mide m(0, n); return __real__malloc_r(r, n); }
void __wrap__free_r(struct _reent *r, void *p) { Mide m(1, p ? ((uint32_t *)p)[-1] & ~3u : 0); __real__free_r(r, p); }
extern uint32_t __malloc_av_[];
}
struct Ar { int q; uint32_t t; bool m; Ar(int q) : q(q), m(mia()) { if (m) { t = ya(); arDesde = t; arEn = q; } } ~Ar() { if (m) { const uint32_t d = ya() - t; arEn = 0; arN[q] = arN[q] + 1; arUs[q] = arUs[q] + d; if (d > arMax[q]) arMax[q] = d; } } };
extern "C" {
#define ENVUELVE(f, q, par, arg) int __real_##f par; int __wrap_##f par { Ar a(q); return __real_##f arg; }
ENVUELVE(sceIoOpen, 1, (const char *a1, int b1, int c1), (a1, b1, c1))
ENVUELVE(sceIoWrite, 2, (int a1, const void *b1, unsigned c1), (a1, b1, c1))
ENVUELVE(sceIoRead, 3, (int a1, void *b1, unsigned c1), (a1, b1, c1))
ENVUELVE(sceIoClose, 4, (int a1), (a1))
ENVUELVE(sceIoRemove, 5, (const char *a1), (a1))
ENVUELVE(sceIoRename, 6, (const char *a1, const char *b1), (a1, b1))
ENVUELVE(sceIoGetstat, 7, (const char *a1, void *b1), (a1, b1))
}
static int archivos(char *b, int n) { int u = snprintf(b, n, " archivos:"); for (int i = 1; i < 8; i++) if (arN[i]) u += snprintf(b + u, n - u, " %s %u en %u us (max %u)", kAr[i], (unsigned)arN[i], (unsigned)arUs[i], (unsigned)arMax[i]); if (arEn) u += snprintf(b + u, n - u, " | AHORA %s, hace %u us", kAr[arEn], (unsigned)(ya() - arDesde)); u += snprintf(b + u, n - u, "\n"); return u; }
static void di(const char *s, int n) { SceUID f = sceIoOpen("ux0:data/shogunshowdown/vigila.txt", 0x0002 | 0x0200 | 0x0100, 0777); if (f >= 0) { sceIoWrite(f, s, n); sceIoClose(f); } }
static int hilo(SceSize, void *) {
    static char b[6000];
    for (;;) {
        sceKernelDelayThread(700000); const uint64_t c = vigilaCuadro, t = sceKernelGetProcessTimeWide(); if (!c || t - c < 4000000) continue;
        SceKernelThreadInfo i; memset(&i, 0, sizeof i); i.size = sizeof i; sceKernelGetThreadInfo(principal, &i);
        int n = snprintf(b, sizeof b, "PARON %u ms: estado %d espera %d | pedir %u veces %u us max %u (%u B) | soltar %u veces %u us max %u (%u B) | dentro %u de %u B hace %u us\n", (unsigned)((t - c) / 1000), (int)i.status, (int)i.waitType,
            (unsigned)cu[0].n, (unsigned)cu[0].us, (unsigned)cu[0].max, (unsigned)cu[0].tam, (unsigned)cu[1].n, (unsigned)cu[1].us, (unsigned)cu[1].max, (unsigned)cu[1].tam, (unsigned)dentro, (unsigned)dentroTam, (unsigned)(dentro ? (uint32_t)t - dentroDesde : 0));
        n += archivos(b + n, (int)sizeof b - n); n += vm::diMedias(b + n, (int)sizeof b - n); di(b, n);
    }
}
void vigilaEmpieza() { uint32_t s; __asm__ volatile("mov %0, sp" : "=r"(s)); techo = s + 0x1000; suelo = s - 0x1000000; principal = sceKernelGetThreadId(); SceUID h = sceKernelCreateThread("vigila", hilo, 64, 64 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_1, nullptr); sceKernelStartThread(h, 0, nullptr); }
void vigilaFin(int cuadro) {   // en el hilo principal, al acabar cada cuadro
    static char b[3000]; const uint32_t us = (uint32_t)(sceKernelGetProcessTimeWide() - vigilaCuadro);
    if (us > 250000) {
        int n = snprintf(b, sizeof b, "cuadro %d: %u ms, pedir %u en %u us max %u (%u B), soltar %u en %u us max %u (%u B); huecos:", cuadro, (unsigned)us / 1000, (unsigned)cu[0].n, (unsigned)cu[0].us, (unsigned)cu[0].max, (unsigned)cu[0].tam, (unsigned)cu[1].n, (unsigned)cu[1].us, (unsigned)cu[1].max, (unsigned)cu[1].tam);
        for (int k = 1; k < 128 && n < 2800; k++) { uint32_t cab = (uint32_t)&__malloc_av_[k * 2], p = ((uint32_t *)cab)[2]; int c = 0; for (; p != cab && c < 2000000; c++) p = ((uint32_t *)p)[2]; if (c > 150) n += snprintf(b + n, sizeof b - n, " %d:%d", k, c); }
        n += archivos(b + n, (int)sizeof b - n); di(b, n);
    }
    for (int i = 0; i < 8; i++) arN[i] = arUs[i] = arMax[i] = 0;
    for (auto &c : cu) c.n = c.us = c.max = c.tam = 0;
}
#endif
