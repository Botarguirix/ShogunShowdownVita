// Shogun Showdown para PS Vita: arranque, dibujo con vitaGL y bloqueo a 60 FPS.
#include <psp2/apputil.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/audioout.h>
#include <malloc.h>
#include <psp2/system_param.h>
#include <psp2/touch.h>
#include <psp2/power.h>
#include <vitaGL.h>

#include <algorithm>
#include <cstdarg>
#include <cmath>
#include <cstdio>
#include <cstring>

#ifdef MAQUINA
#include "rt/rt.h"
#include "vm/cil.h"
#include "vm/vm.h"
#endif
#include "audio/audio.h"
#include "vita/pinta_vita.h"
#include "mods/mods.h"
#include "rt/motor.h"

int _newlib_heap_size_user = 128 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024;  // la logica traducida anida muchas llamadas
void letrasVita();
bool primeraVez(const std::string &base, bool foto); void primeraVezVuelve(); void primeraVezJuego(); void primeraVezSuelta();
static const char *kBase = "ux0:data/shogunshowdown";
// Archivos de prueba (botones, azar, fotos, ver, opciones): solo los mira el VPK de pruebas, que lleva la marca app0:pruebas.txt.
bool gPruebas = false;
FILE *abrePrueba(const char *n) { return gPruebas ? fopen((std::string(kBase) + "/" + n).c_str(), "r") : nullptr; }

void anota(const char *f, ...) {
    char b[1024];
    va_list v; va_start(v, f); int n = vsnprintf(b, sizeof b - 1, f, v); va_end(v);
    n = std::min(n, (int)sizeof b - 2); b[n++] = '\n';
    static bool primera = true;
    SceUID d = sceIoOpen("ux0:data/shogunshowdown/registro.txt", SCE_O_WRONLY | SCE_O_CREAT | (primera ? SCE_O_TRUNC : SCE_O_APPEND), 0666);
    primera = false;
    if (d >= 0) { sceIoWrite(d, b, n); sceIoClose(d); }
}
#define TXT_(x) #x
#define TXT(x) TXT_(x)
#define VERSION_TXT TXT(VERSION_PORT)
static double mib(size_t n) { return n / 1048576.0; }

// Idioma del menu de la consola, con los codigos que usa el juego.
static const char *idiomaConsola() {
    SceAppUtilInitParam a; SceAppUtilBootParam b; memset(&a, 0, sizeof a); memset(&b, 0, sizeof b);
    sceAppUtilInit(&a, &b);
    int l = -1;
    sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &l);
    switch (l) {
        case SCE_SYSTEM_PARAM_LANG_JAPANESE: return "ja";
        case SCE_SYSTEM_PARAM_LANG_FRENCH: return "fr";
        case SCE_SYSTEM_PARAM_LANG_SPANISH: return "es";
        case SCE_SYSTEM_PARAM_LANG_GERMAN: return "de";
        case SCE_SYSTEM_PARAM_LANG_ITALIAN: return "it";
        case SCE_SYSTEM_PARAM_LANG_PORTUGUESE_PT: case SCE_SYSTEM_PARAM_LANG_PORTUGUESE_BR: return "pt";
        case SCE_SYSTEM_PARAM_LANG_RUSSIAN: return "ru";
        case SCE_SYSTEM_PARAM_LANG_KOREAN: return "ko";
        case SCE_SYSTEM_PARAM_LANG_CHINESE_T: return "zh-Hant";
        case SCE_SYSTEM_PARAM_LANG_CHINESE_S: return "zh-Hans";
        case SCE_SYSTEM_PARAM_LANG_POLISH: return "pl";
        default: return "en";
    }
}
// Botones de la Vita en el orden que espera el juego (X = buttonSouth, circulo = buttonEast...).
static bool verMando = false;   // opciones.txt: mando
static void leeMando() {
    static const unsigned bot[16] = {SCE_CTRL_CROSS, SCE_CTRL_CIRCLE, SCE_CTRL_SQUARE, SCE_CTRL_TRIANGLE, SCE_CTRL_UP, SCE_CTRL_DOWN, SCE_CTRL_LEFT, SCE_CTRL_RIGHT,
        0, 0, 0, 0, SCE_CTRL_START, SCE_CTRL_SELECT, 0, 0};
    SceCtrlData c; memset(&c, 0, sizeof c); c.lx = c.ly = c.rx = c.ry = 128;
    sceCtrlPeekBufferPositive(0, &c, 1);
    float m[28] = {};
    for (int i = 0; i < 16; i++) m[i] = c.buttons & bot[i] ? 1 : 0;
    const uint8_t ejes[2][2] = {{c.lx, c.ly}, {c.rx, c.ry}};
    for (int p = 0; p < 2; p++) {  // zona muerta redonda, como la del original (0,125 a 0,925)
        float x = (ejes[p][0] - 127.5f) / 127.5f, y = (127.5f - ejes[p][1]) / 127.5f, l = std::sqrt(x * x + y * y);
        float k = l > 0.125f ? std::min(1.f, (l - 0.125f) / 0.8f) / l : 0; x *= k; y *= k;
        float *d = m + 16 + p * 4; d[0] = std::max(0.f, y); d[1] = std::max(0.f, -y); d[2] = std::max(0.f, -x); d[3] = std::max(0.f, x);
    }
    // L y R: la lectura normal los da como gatillos; la ampliada, como L1/R1 (asi los mandan tambien las herramientas de prueba).
    SceCtrlData e; memset(&e, 0, sizeof e); sceCtrlPeekBufferPositiveExt2(0, &e, 1);
    m[24] = c.buttons & SCE_CTRL_LTRIGGER || e.buttons & (SCE_CTRL_LTRIGGER | SCE_CTRL_L1) ? 1 : 0;
    m[25] = c.buttons & SCE_CTRL_RTRIGGER || e.buttons & (SCE_CTRL_RTRIGGER | SCE_CTRL_R1) ? 1 : 0;
    static unsigned antes = 0, antesE = 0;
    if (verMando && (c.buttons != antes || e.buttons != antesE)) anota("mando: normal %08x, ampliada %08x", c.buttons, e.buttons);
    antes = c.buttons; antesE = e.buttons;
    SceTouchData t; memset(&t, 0, sizeof t);
    if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1) > 0) for (unsigned i = 0; i < t.reportNum && i < 8; i++) m[t.report[i].x < 960 ? 26 : 27] = 1;
    motorMando(m);
}

// Sonido en el nucleo 1: 1024 muestras (23 ms) por vuelta. Mide cuanto tarda por cada cuadro de 1/60 s.
static volatile SceUInt64 audioUs, audioVueltas; static volatile unsigned audioMax;
// Numeros diminutos a cero: en el sonido no se oyen y frenan mucho las cuentas.
static void sinDiminutos() { uint32_t fp; __asm__ volatile("vmrs %0, fpscr" : "=r"(fp)); fp |= 1u << 24; __asm__ volatile("vmsr fpscr, %0" : : "r"(fp)); }
// Ayudante en el nucleo 2, que estaba libre: descodifica la musica por delante y deja listos los efectos.
static volatile SceUInt64 ayudaUs;
static int hiloAyuda(SceSize, void *) {
    sinDiminutos();
    for (;;) { SceUInt64 a = sceKernelGetProcessTimeWide(); const bool algo = audio::ayuda(); ayudaUs = ayudaUs + (sceKernelGetProcessTimeWide() - a); if (!algo) sceKernelDelayThread(5000); }
}
static int hiloSonido(SceSize, void *) {
    sinDiminutos();
    int p = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, 1024, 44100, SCE_AUDIO_OUT_MODE_STEREO);
    if (p < 0) { anota("ERROR: sin salida de sonido (%x)", p); return 0; }
    static int16_t b[2][2048];
    for (int i = 0;; i ^= 1) {
        SceUInt64 a = sceKernelGetProcessTimeWide();
        audio::mezcla(b[i], 1024);
        unsigned d = (unsigned)(sceKernelGetProcessTimeWide() - a);
        audioUs = audioUs + d; audioVueltas = audioVueltas + 1; if (d > audioMax) audioMax = d;
        sceAudioOutOutput(p, b[i]);
    }
}
// Ocupacion de cada nucleo desde la ultima vez y memoria usada.
static void anotaRecursos() {
    static SceUInt64 antes[4], t; SceKernelSystemInfo s; memset(&s, 0, sizeof s); s.size = sizeof s;
    SceUInt64 ya = sceKernelGetProcessTimeWide(); float c[4] = {-1, -1, -1, -1};
    if (sceKernelGetSystemInfo(&s) >= 0) for (int i = 0; i < 4; i++) { SceUInt64 q = *(SceUInt64 *)&s.cpuInfo[i].idleClock; if (t) c[i] = 100.f - 100.f * (q - antes[i]) / (ya - t); antes[i] = q; }
    const float hace = t ? (float)(ya - t) : 0.f; t = ya;
    SceKernelFreeMemorySizeInfo m; memset(&m, 0, sizeof m); m.size = sizeof m; sceKernelGetFreeMemorySize(&m);
    struct mallinfo h = mallinfo();
    unsigned v = audioVueltas ? (unsigned)(audioUs / audioVueltas) : 0;
    anota("recursos: nucleos %.0f/%.0f/%.0f/%.0f %%, monton %.1f MiB, libre RAM %.1f VRAM %.1f MiB, vgl VRAM libre %.1f, sonido %.2f ms por cuadro (max %.2f) y ayudante %.2f, musica tarde %d veces",
          c[0], c[1], c[2], c[3], mib(h.uordblks), mib(m.size_user), mib(m.size_cdram), mib(vglMemFree(VGL_MEM_VRAM)), v * 0.7178f / 1000, audioMax * 0.7178f / 1000, hace ? ayudaUs * 16.6667f / hace : 0.f, audio::tardes());
    audioUs = audioVueltas = ayudaUs = 0; audioMax = 0;
}

int main() {
    // Mismos decimales que en PC: sin recortar numeros muy pequenos.
    uint32_t fp; __asm__ volatile("vmrs %0, fpscr" : "=r"(fp)); fp &= ~(3u << 24); __asm__ volatile("vmsr fpscr, %0" : : "r"(fp));
    sceIoMkdir(kBase, 0777);
    SceIoStat marca; gPruebas = sceIoGetstat("app0:pruebas.txt", &marca) >= 0;
    anota("[version] port " VERSION_TXT ", VPK de %s", gPruebas ? "pruebas" : "jugar");
    sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_USER_0);
    // Pruebas: opciones.txt con palabras sueltas (medir, corta).
    auto opcion = [](const char *k) { char b[256] = ""; if (FILE *f = abrePrueba("opciones.txt")) { b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f); } return strstr(b, k) != nullptr; };
    verMando = opcion("mando"); pintaMide = opcion("medir"); if (opcion("corta")) vglUseLowPrecision(GL_TRUE);
    if (!primeraVez(kBase, opcion("foto"))) { sceKernelExitProcess(0); return 0; }
    vglInitExtended(0, kAncho, kAlto, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    primeraVezVuelve();
    anota("grafica lista: VRAM %.1f MiB, libre %.1f", mib(vglMemTotal(VGL_MEM_VRAM)), mib(vglMemFree(VGL_MEM_VRAM)));

    SceUInt64 t0 = sceKernelGetProcessTimeWide();
#ifdef MAQUINA
    vm::carpetas = {"app0:logica", std::string(kBase) + "/ShogunShowdown_Data/Managed"};  // la logica se lee de las librerias del usuario
#endif
    Mundo w(std::string(kBase) + "/ShogunShowdown_Data");
    motorPartida = std::string(kBase) + "/partida";
    sceIoMkdir(motorPartida.c_str(), 0777);
    motorIdioma = idiomaConsola();
    if (FILE *f = abrePrueba("azar.txt")) { long long h; if (fscanf(f, "%lld", &h) == 1) motorHoraFija = h; fclose(f); }  // pruebas: partidas repetibles
    if (gPruebas && motorBotones(std::string(kBase) + "/botones.txt")) anota("AVISO: hay pulsaciones de prueba (botones.txt)");
    if (audio::abre(std::string(kBase) + "/ShogunShowdown_Data", std::string(kBase) + "/ShogunShowdown_Data")) {
        audio::ayuda();  // desde ya, la mezcla no descodifica
        SceUID y = sceKernelCreateThread("ayudante", hiloAyuda, 170, 256 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr);
        sceKernelStartThread(y, 0, nullptr);
        SceUID h = sceKernelCreateThread("sonido", hiloSonido, 64, 256 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_1, nullptr);
        sceKernelStartThread(h, 0, nullptr);
    } else anota("AVISO: falta cabeceras.bin; no habra sonido");
    letrasVita(); modsInicia(w, kBase, "app0:fuentes");
    bool ok = w.cargaEscena("level0");
    if (ok) motorInicia(w, 0);
    anota("escena: %s, %d camaras, %.1f MiB de datos, %.0f ms", ok ? "leida" : "ERROR", (int)w.camaras.size(), mib(w.bytesArchivos()), (sceKernelGetProcessTimeWide() - t0) / 1000.0);

    pintaInicia(w); if (opcion("banco")) pintaBanco();
    anota("programas graficos listos, %.0f ms desde el inicio", (sceKernelGetProcessTimeWide() - t0) / 1000.0);
    // Todo lo leido se sube antes de que haga falta; cada escena nueva se revisa al entrar.
    auto subeTodo = [&] {
#ifdef MAQUINA
        anota("maquina: librerias %.1f MiB, %d funciones preparadas, %d operaciones (%.1f MiB)", mib(vm::bytesLibrerias()), vm::funciones, vm::operaciones, mib(vm::operaciones * sizeof(vm::Op)));
#endif
        pintaSube();
        std::vector<audio::Pista> v; w.recursos([&](Cosa *c) { if (c->clase == 83) { const Sonido *s = (const Sonido *)c; v.push_back({s->archivo, s->desp, s->tam, s->hz, s->canales}); } }); audio::prepara(std::move(v));
        for (auto &a : w.avisos) anota("AVISO %s", a.c_str());
        w.avisos.clear();
        anota("texturas: %d, VRAM libre %.1f MiB, %.1f MiB de datos, %.0f ms desde el inicio", pintaEstado().texturas, mib(vglMemFree(VGL_MEM_VRAM)), mib(w.bytesArchivos()), (sceKernelGetProcessTimeWide() - t0) / 1000.0);
    };
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG); sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);

    int ultimo = sceDisplayGetVcount(), n = 0, perdidos = 0;
    SceUInt64 ini = sceKernelGetProcessTimeWide(), cpu = 0, cpuMax = 0, log = 0, logMax = 0, parte[4] = {};
    static Pintura pin;
    int escena = 0;
    while (!motorSalir) {
        leeMando();
        SceUInt64 a = sceKernelGetProcessTimeWide();
        motorCuadro(1 / 60.f);  // paso fijo: 60 FPS exactos
        SceUInt64 m = sceKernelGetProcessTimeWide() - a;
        log += m; logMax = std::max(logMax, m);
        w.prepara();
        if (motorEscena() != escena) { escena = motorEscena(); subeTodo(); }
        SceUInt64 m1 = sceKernelGetProcessTimeWide();
        juntaLuces(pin); juntaEfectos(pin); pin.compone(w); modsPinta(pin);
        SceUInt64 m2 = sceKernelGetProcessTimeWide();
        pintaCuadro(pin);
        SceUInt64 c = sceKernelGetProcessTimeWide() - a;
        parte[0] += m1 - a - m; parte[1] += m2 - m1; parte[2] += a + c - m2;
        cpu += c; cpuMax = std::max(cpuMax, c);
        static int total = 0; pintaFoto(++total);
        SceUInt64 e0 = sceKernelGetProcessTimeWide(); primeraVezJuego(); vglSwapBuffers(GL_FALSE); parte[3] += sceKernelGetProcessTimeWide() - e0;
        if (sceDisplayGetVcount() == ultimo) sceDisplayWaitVblankStart();  // 60 FPS fijos
        int ahora = sceDisplayGetVcount();
        if (ahora - ultimo > 1) perdidos += ahora - ultimo - 1;
        ultimo = ahora;
        if (total == 4) primeraVezSuelta();  // ya se ve el juego
        n++;
        static int nf = 0; static SceUInt64 tf = 0; nf++; if (SceUInt64 f = sceKernelGetProcessTimeWide(); f - tf >= 1000000) { modsFps = tf ? nf * 1e6f / (f - tf) : 0; tf = f; nf = 0; }
        if (SceUInt64 f = sceKernelGetProcessTimeWide(); f - ini > 5000000) {
            EstadoMotor e = motorEstado(); EstadoPinta d = pintaEstado();
            anota("fps %.2f, CPU %.2f ms (max %.2f) de ellos logica %.2f (max %.2f), refrescos perdidos %d, %d tandas y %d puntos | t=%.1f s, %d guiones, %d corrutinas, %d excepciones, %u KiB en %u objetos, %d limpiezas",
                  n * 1e6 / (f - ini), cpu / 1000.0 / n, cpuMax / 1000.0, log / 1000.0 / n, logMax / 1000.0, perdidos, d.tandas, d.puntos, e.tiempo, e.guiones, e.corrutinas, e.errores, (unsigned)(e.bytes / 1024), (unsigned)e.objetos, e.limpiezas);
            anota("partes: prepara %.2f, compone %.2f, pinta %.2f, entrega %.2f ms | relojes CPU %d, bus %d, GPU %d, cruce %d MHz", parte[0] / 1000.0 / n, parte[1] / 1000.0 / n, parte[2] / 1000.0 / n, parte[3] / 1000.0 / n, scePowerGetArmClockFrequency(), scePowerGetBusClockFrequency(), scePowerGetGpuClockFrequency(), scePowerGetGpuXbarClockFrequency());
            // Quien manda: si el procesador solo ya pasa de 16,7 ms, el; si no, y se pierden refrescos, la espera a la grafica.
            const double tc = cpu / 1000.0 / n, te = parte[3] / 1000.0 / n;
            anota("limite: %s%s%s", tc > 16.6 ? "[CPU-bound] hilo principal, casi todo en un nucleo" : "", tc > 16.6 && te > 5 ? " y " : "", te > 5 && perdidos > n / 50 ? "[GPU-bound] se espera a que acabe de pintar" : tc > 16.6 ? "" : perdidos > n / 50 ? "tirones sueltos (cargas)" : "ninguno, llega a tiempo");
            for (auto &x : parte) x = 0;
            if (pintaMide) { std::string t; for (double &x : pintaEtapa) { char b[16]; snprintf(b, sizeof b, " %.2f", x / n); t += b; x = 0; } anota("etapas:%s", t.c_str()); }
            anotaRecursos();
            if (const char *m = audio::aviso()) anota("AVISO %s", m);
            n = perdidos = 0; cpu = cpuMax = log = logMax = 0; ini = sceKernelGetProcessTimeWide();
        }
    }
    anota("fin: el juego pidio salir");
    sceKernelExitProcess(0);
    return 0;
}
