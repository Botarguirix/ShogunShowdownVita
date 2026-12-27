// Fuentes que ya trae la consola (scePvf). No se reparte ningun archivo de fuente del sistema.
#include <psp2/pvf.h>

#include <cmath>
#include <cstdlib>

#include "mods/mods.h"

void anota(const char *f, ...);
static ScePvfLibId lib = nullptr; static ScePvfFontId fuente = nullptr;
static ScePvfPointer pide(ScePvfPointer, ScePvfU32 n) { return malloc(n); }
static ScePvfPointer agranda(ScePvfPointer, ScePvfPointer p, ScePvfU32 n) { return realloc(p, n); }
static void suelta(ScePvfPointer, ScePvfPointer p) { free(p); }
static bool abre(int estilo) {
    if (fuente) { scePvfClose(fuente); fuente = nullptr; }
    if (lib) { scePvfDoneLib(lib); lib = nullptr; }
    ScePvfInitRec i{}; i.maxNumFonts = 4; i.allocFunc = pide; i.reallocFunc = agranda; i.freeFunc = suelta;
    ScePvfError e = 0; lib = scePvfNewLib(&i, &e); if (!lib) { anota("AVISO scePvfNewLib: %x", (unsigned)e); return false; }
    scePvfSetResolution(lib, 72.f, 72.f);  // un punto = un pixel
    ScePvfFontStyleInfo s{}; s.languageCode = SCE_PVF_LANGUAGE_LATIN; s.familyCode = estilo == 4 ? SCE_PVF_FAMILY_SERIF : SCE_PVF_FAMILY_SANSERIF;
    s.style = estilo == 1 ? SCE_PVF_STYLE_BOLD : estilo == 3 ? SCE_PVF_STYLE_NARROW : SCE_PVF_STYLE_REGULAR;
    const ScePvfFontIndex n = scePvfFindOptimumFont(lib, &s, &e);
    if (n >= 0) fuente = scePvfOpen(lib, n, SCE_PVF_FILEBASEDSTREAM, &e);
    if (!fuente) fuente = scePvfOpenDefaultLatinFontOnSharedMemory(lib, &e);
    anota("fuente del sistema %d: indice %d, %s", estilo, (int)n, fuente ? "bien" : "ERROR"); if (!fuente) return false;
    scePvfSetCharSize(fuente, kLetraGrande, kLetraGrande); return true;
}
static bool letra(uint32_t c, LetraGrande &l) {
    if (!fuente || c > 0xFFFF || !scePvfIsElement(fuente, (ScePvfCharCode)c)) return false;
    ScePvfCharInfo q{}; if (scePvfGetCharInfo(fuente, (ScePvfCharCode)c, &q) < 0) return false;
    const auto &m = q.glyphMetrics; if (!m.width64 || !m.height64) return false;  // los campos bitmap* salen vacios en la consola: valen las metricas
    l.izq = (int)std::floor(m.horizontalBearingX64 / 64.f) - 1; l.arriba = (int)std::ceil(m.horizontalBearingY64 / 64.f) + 1;
    l.w = (int)std::ceil(m.width64 / 64.f) + 3; l.h = (int)std::ceil(m.height64 / 64.f) + 3; if (l.w <= 0 || l.h <= 0 || l.w > 256 || l.h > 256) return false;
    l.a.assign((size_t)l.w * l.h, 0);
    ScePvfUserImageBufferRec b{}; b.pixelFormat = SCE_PVF_USERIMAGE_DIRECT8; b.xPos64 = -l.izq * 64; b.yPos64 = l.arriba * 64;
    b.rect.width = (ScePvfU16)l.w; b.rect.height = (ScePvfU16)l.h; b.bytesPerLine = (ScePvfU16)l.w; b.buffer = l.a.data();
    return scePvfGetCharGlyphImage(fuente, (ScePvfCharCode)c, &b) >= 0;
}
void letrasVita() { sistemaAbre = abre; sistemaLetra = letra; }
