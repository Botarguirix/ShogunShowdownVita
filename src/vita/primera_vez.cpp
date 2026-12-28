// Pantalla de carga (en todos los arranques) y primera vez, cuando la propia Vita prepara el sonido y las imagenes
// desde la copia del usuario. Dibuja a mano, antes de encender vitaGL. Imagen: recursos/carga.pal (tools/haz_livearea.py).
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <zlib.h>

#include "mods/mods.h"
#include "prepara/prepara.h"

void anota(const char *f, ...);
static constexpr int AN = 960, AL = 544;
static uint32_t *px; static SceUID mem = -1; static std::string base; static bool foto;
static void caja(int x, int y, int w, int h, uint32_t c) { for (int j = std::max(0, y); j < std::min(AL, y + h); j++) for (int i = std::max(0, x); i < std::min(AN, x + w); i++) px[j * AN + i] = c; }
static uint32_t mezcla(uint32_t a, uint32_t b, int k) { uint32_t r = 0xff000000u; for (int s = 0; s < 24; s += 8) r |= (((a >> s & 255) * (255 - k) + (b >> s & 255) * k) / 255) << s; return r; }
static std::vector<uint8_t> imagen;   // 256 colores y los puntos
static void leeImagen() {
    FILE *f = fopen("app0:carga.pal", "rb"); if (!f) return;
    std::vector<uint8_t> z(400000), o(768 + AN * AL); z.resize(fread(z.data(), 1, z.size(), f)); fclose(f);
    uLongf n = o.size(); if (uncompress(o.data(), &n, z.data(), z.size()) == Z_OK && n == o.size()) imagen = std::move(o);
}
static uint32_t fondo(int x, int y) {  // sin imagen: sol rojo sobre noche
    if (!imagen.empty()) { const uint8_t *c = &imagen[imagen[768 + y * AN + x] * 3]; return 0xff000000u | c[2] << 16 | c[1] << 8 | c[0]; }
    const int dx = x - 730, dy = y - 200, d = dx * dx + dy * dy; if (d < 150 * 150 && !(y > 230 && (y - 230) % 24 < (y - 230) / 14)) return 0xff3a34c8u;
    return 0xff000000u | (0x30 - y / 24) << 16 | (0x14 + y / 60) << 8 | (0x16 + y / 24);
}
static void limpia(int y, int h) { for (int j = y; j < y + h; j++) for (int i = 0; i < AN; i++) px[j * AN + i] = fondo(i, j); }
static void letra(const std::string &t, int x, int y, int tam, uint32_t col) {  // y: linea base
    const float e = (float)kLetraGrande / tam;
    for (size_t i = 0; i < t.size();) {
        uint32_t c = (uint8_t)t[i++]; if (c >= 0xc0 && i < t.size()) c = (c & 31) << 6 | ((uint8_t)t[i++] & 63);
        LetraGrande l; if (c != ' ' && ttfLetra(c, l)) {
            const int an = (int)(l.w / e) + 1, al = (int)(l.h / e) + 1;
            for (int j = 0; j < al; j++) for (int k = 0; k < an; k++) {
                int s = 0, n = 0; for (int v = (int)(j * e); v < (int)((j + 1) * e); v++) for (int u = (int)(k * e); u < (int)((k + 1) * e); u++) { n++; if (u < l.w && v < l.h) s += l.a[v * l.w + u]; }
                const int X = x + (int)(l.izq / e) + k, Y = y - (int)(l.arriba / e) + j; if (n && s && X >= 0 && X < AN && Y >= 0 && Y < AL) px[Y * AN + X] = mezcla(px[Y * AN + X], col, s / n);
            }
        }
        x += tam * 54 / 100;
    }
}
static void letras(const std::string &t, int x, int y, int tam, uint32_t col) { letra(t, x + 2, y + 2, tam, 0xff140a10u); letra(t, x, y, tam, col); }
static void guardaFoto() {
    FILE *f = fopen((base + "/foto_carga.bmp").c_str(), "wb"); if (!f) return;
    uint8_t h[54] = {'B', 'M'}; auto p = [&](int o, uint32_t v) { memcpy(h + o, &v, 4); }; p(2, 54 + AN * AL * 4); p(10, 54); p(14, 40); p(18, AN); p(22, (uint32_t)-AL); h[26] = 1; h[28] = 32; p(34, AN * AL * 4); fwrite(h, 1, 54, f);
    std::vector<uint32_t> l(AN); for (int y = 0; y < AL; y++) { for (int x = 0; x < AN; x++) { const uint32_t v = px[y * AN + x]; l[x] = (v & 0xff00ff00u) | (v & 255) << 16 | (v >> 16 & 255); } fwrite(l.data(), 4, AN, f); }
    fclose(f);
}
static void avance(const char *paso, float parte) {
    static SceUInt64 antes = 0; const SceUInt64 ya = sceKernelGetProcessTimeWide(); if (parte < 1 && ya - antes < 150000) return;
    antes = ya; sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
    limpia(380, 90); char b[64]; snprintf(b, sizeof b, "%s  %d %%", paso, (int)(parte * 100));
    letras(b, 60, 412, 28, 0xffffffffu); caja(60, 430, 840, 22, 0xff60504cu); caja(63, 433, (int)(834 * parte), 16, 0xff3a34c8u);
    if (foto && parte > 0.4f) { foto = false; guardaFoto(); }
}
static std::string version;
static void portada() {
    limpia(0, AL); if (imagen.empty()) letras("Shogun Showdown", 60, 90, 52, 0xffffffffu);
#define TXT_(x) #x
#define TXT(x) TXT_(x)
    letras(version + "  -  port " TXT(VERSION_PORT), 60, 526, 20, 0xffd8d0d0u);
}

static bool ensena() {
    void *d = nullptr; if (mem < 0 || sceKernelGetMemBlockBase(mem, &d) < 0) return false;
    SceDisplayFrameBuf f{}; f.size = sizeof f; f.base = d; f.pitch = f.width = AN; f.height = AL; f.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
    const int r = sceDisplaySetFrameBuf(&f, SCE_DISPLAY_SETBUF_NEXTFRAME); if (r < 0) anota("carga: la pantalla no acepta la memoria (%x)", r);
    return r >= 0;
}
// vitaGL ensena su logo unos segundos desde un hilo suyo. Cuando la pantalla deja de cambiar, vuelve la imagen de carga,
// hasta justo antes del primer cuadro del juego (primeraVezJuego).
static volatile bool jugando = false; static SceUID vigila = -1;
static int hiloVuelve(SceSize, void *) {
    void *mia = nullptr, *antes = nullptr; sceKernelGetMemBlockBase(mem, &mia);
    for (int quieta = 0; !jugando; sceKernelDelayThread(20000)) {
        SceDisplayFrameBuf f{}; f.size = sizeof f; if (sceDisplayGetFrameBuf(&f, SCE_DISPLAY_SETBUF_NEXTFRAME) < 0) continue;
        quieta = f.base == antes ? quieta + 1 : 0; antes = f.base;
        if (f.base != mia && quieta >= 15) { ensena(); anota("carga: vuelve la imagen"); quieta = 0; }
    }
    return 0;
}
void primeraVezVuelve() { vigila = sceKernelCreateThread("carga", hiloVuelve, 100, 16 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_1, nullptr); if (vigila >= 0) sceKernelStartThread(vigila, 0, nullptr); }
void primeraVezJuego() { if (vigila < 0) return; jugando = true; sceKernelWaitThreadEnd(vigila, nullptr, nullptr); sceKernelDeleteThread(vigila); vigila = -1; }
void primeraVezSuelta() { if (mem >= 0) { sceKernelFreeMemBlock(mem); mem = -1; } }
// Falso si no se puede seguir (faltan archivos): lo explica en pantalla y espera a START.
bool primeraVez(const std::string &b, bool conFoto) {
    const std::string datos = b + "/ShogunShowdown_Data";
#ifdef MAQUINA
    const std::string logica = prepara::revisaLogica(datos);
#else
    const std::string logica;
#endif
    const bool falta = prepara::falta(datos);
    base = b; version = prepara::version(datos); leeImagen(); foto = conFoto;
    // La consola solo ensena memoria seguida (PHYCONT o la de video); con la normal la pantalla queda negra, aunque Vita3K la acepte.
    int visto = -1;
    for (const auto &z : {std::pair<SceKernelMemBlockType, SceSize>{SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW, 0x100000}, {SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 0x40000}}) {
        void *d = nullptr; mem = sceKernelAllocMemBlock("carga", z.first, (AN * AL * 4 + z.second - 1) & ~(z.second - 1), nullptr);
        if (mem < 0 || sceKernelGetMemBlockBase(mem, &d) < 0) { anota("carga: sin memoria %x (%x)", (unsigned)z.first, mem); continue; }
        memset(d, 0, AN * AL * 4); px = (uint32_t *)d;
        if ((visto = ensena() ? 0 : -1) >= 0) break;
        sceKernelFreeMemBlock(mem); mem = -1;
    }
    if (visto < 0) { anota("ERROR: sin memoria para la pantalla de carga"); return false; }
    ttfAbre("app0:fuentes/Share_Tech_Mono.ttf"); portada();
    std::string e = falta ? prepara::revisa(b, datos) : ""; if (e.empty()) e = logica;
    if (e.empty() && !falta) { letras("Cargando...", 60, 480, 28, 0xffffffffu); if (foto) guardaFoto(); }
    else if (e.empty()) {
        letras("Preparando los datos de tu copia del juego", 60, 366, 28, 0xffffffffu);
        letras("Solo la primera vez. No cierres la aplicaci\xc3\xb3n.", 60, 486, 22, 0xffc0b0b0u);
        const SceUInt64 t = sceKernelGetProcessTimeWide(); e = prepara::haz(b, datos, avance);
        anota("primera vez: %s, %.1f s", e.empty() ? "datos preparados" : e.c_str(), (sceKernelGetProcessTimeWide() - t) / 1e6);
    } else anota("primera vez: %s", e.c_str());
    if (!e.empty()) {
        portada(); letras(e, 60, 350, std::max(16, std::min(26, 840 * 100 / 54 / (int)std::max<size_t>(1, e.size()))), 0xff90d0ffu);  // que quepa
        letras("Copia el contenido de la carpeta \"Shogun Showdown\" de Steam en", 60, 390, 24, 0xffffffffu); letras("ux0:data/shogunshowdown/", 60, 422, 24, 0xffffffffu);
        letras("START: salir", 60, 480, 22, 0xffc0b0b0u); if (foto) guardaFoto();
        for (;;) { SceCtrlData c{}; sceCtrlPeekBufferPositive(0, &c, 1); if (c.buttons & SCE_CTRL_START) break; sceKernelDelayThread(50000); }
    }
    ttfCierra(); px = nullptr; std::vector<uint8_t>().swap(imagen);  // se sigue viendo hasta el primer cuadro del juego; entonces, primeraVezSuelta()
    return e.empty();
}
