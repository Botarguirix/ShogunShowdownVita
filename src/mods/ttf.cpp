// Lee fuentes .ttf con stb_truetype (dominio publico).
#include "mods/mods.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "terceros/stb_truetype.h"
#pragma GCC diagnostic pop

static std::vector<uint8_t> datos;
static stbtt_fontinfo info;
static float escala;
void ttfCierra() { datos = {}; }
bool ttfAbre(const std::string &ruta) {
    ttfCierra();
    FILE *f = fopen(ruta.c_str(), "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); const long n = ftell(f); rewind(f);
    if (n < 100 || n > 2 * 1024 * 1024) { fclose(f); return false; }
    datos.resize(n); const bool bien = fread(datos.data(), 1, n, f) == (size_t)n; fclose(f);
    const int o = bien ? stbtt_GetFontOffsetForIndex(datos.data(), 0) : -1;
    if (o < 0 || !stbtt_InitFont(&info, datos.data(), o)) { ttfCierra(); return false; }
    escala = stbtt_ScaleForPixelHeight(&info, kLetraGrande);
    return true;
}
bool ttfLetra(uint32_t c, LetraGrande &l) {
    if (datos.empty()) return false;
    const int g = stbtt_FindGlyphIndex(&info, (int)c); if (!g) return false;
    int x0, y0, x1, y1; stbtt_GetGlyphBitmapBox(&info, g, escala, escala, &x0, &y0, &x1, &y1);
    l.w = x1 - x0; l.h = y1 - y0; l.izq = x0; l.arriba = -y0;
    if (l.w <= 0 || l.h <= 0 || l.w > 512 || l.h > 512) return false;
    l.a.assign((size_t)l.w * l.h, 0); stbtt_MakeGlyphBitmap(&info, l.a.data(), l.w, l.h, l.w, escala, escala, g);
    return true;
}
