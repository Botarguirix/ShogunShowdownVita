#include "mods/mods.h"

#include <dirent.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

void anota(const char *f, ...);
Mods mods;
float modsFps = 0;
bool (*sistemaAbre)(int) = nullptr;
bool (*sistemaLetra)(uint32_t, LetraGrande &) = nullptr;
static Mundo *W;
static std::string casa;  // donde vive mods.ini

// ---- lista de fuentes ----
struct Opcion { std::string nombre, ruta; int sistema; };
static std::vector<Opcion> fuentes;
static void busca(const std::string &d) {
    DIR *x = opendir(d.c_str()); if (!x) return;
    while (dirent *e = readdir(x)) {
        std::string n = e->d_name; if (n.size() < 5 || n[0] == '.') continue;
        std::string fin = n.substr(n.size() - 4); for (char &c : fin) c = (char)tolower(c);
        if (fin != ".ttf") continue;
        std::string v = n.substr(0, n.size() - 4); std::replace(v.begin(), v.end(), '_', ' ');
        fuentes.push_back({v, d + "/" + n, 0});
    }
    closedir(x);
}

// ---- mods.ini ----
static void lee() {
    FILE *f = casa.empty() ? nullptr : fopen((casa + "/mods.ini").c_str(), "r"); if (!f) return;
    char l[256]; std::string nombre;
    while (fgets(l, sizeof l, f)) {
        char *v = strchr(l, '='); if (!v) continue;
        *v++ = 0; v[strcspn(v, "\r\n")] = 0; const int n = atoi(v);
        if (!strcmp(l, "font")) mods.fuente = n >= 0 && n <= 99 && n < (int)fuentes.size() ? n : 0;
        else if (!strcmp(l, "fontname")) nombre = v;
        else if (!strcmp(l, "particles")) mods.particulas = std::clamp(n, 0, 2);
        else if (!strcmp(l, "trails")) mods.estelas = n != 0;
        else if (!strcmp(l, "glow")) mods.brillo = n != 0;
        else if (!strcmp(l, "vignette")) mods.bordes = n != 0;
        else if (!strcmp(l, "airlight")) mods.aire = n != 0;
        else if (!strcmp(l, "touch")) mods.toque = n != 0;
        else if (!strcmp(l, "fps")) mods.fps = n != 0;
    }
    fclose(f);
    // Si se anaden o quitan fuentes cambia el numero: manda el nombre.
    if (!nombre.empty() && (mods.fuente >= (int)fuentes.size() || fuentes[mods.fuente].nombre != nombre)) { mods.fuente = 0; for (size_t i = 0; i < fuentes.size(); i++) if (fuentes[i].nombre == nombre) mods.fuente = (int)i; }
}
static void guarda() {
    FILE *f = casa.empty() ? nullptr : fopen((casa + "/mods.ini").c_str(), "w"); if (!f) return;
    fprintf(f, "font=%d\nfontname=%s\nparticles=%d\ntrails=%d\nglow=%d\nvignette=%d\nairlight=%d\ntouch=%d\nfps=%d\n", mods.fuente, fuentes[mods.fuente].nombre.c_str(), mods.particulas, mods.estelas, mods.brillo, mods.bordes, mods.aire, mods.toque, mods.fps);
    fclose(f);
}

// ---- letras del juego ----
struct Letra { float w, h, x, y, avance; int r[4]; };  // medidas y hueco en su lamina, con la fila 0 abajo
struct Alfabeto { std::map<uint32_t, Letra> l; const Textura *tex = nullptr; };
// Tabla de una fuente (TMP_FontAsset): que letra va en que hueco.
static bool alfabeto(const Textura &t, Alfabeto &a) {
    const std::string n = t.nombre.substr(0, t.nombre.size() - 6); const Suelto *s = nullptr;
    W->recursos([&](Cosa *c) { if (c->clase == 114 && !s) if (auto *x = dynamic_cast<const Suelto *>(c)) if (x->guion == "TMP_FontAsset") { Lector r = x->de->lector(x->datos); r.salta(28); if (r.cadena() == n) s = x; } });
    if (!s) return false;
    Lector r = s->de->lector(s->datos); r.salta(28); r.cadena(); r.i32(); r.ref(); r.i32(); r.cadena(); r.cadena(); r.ref(); r.i32(); r.i32(); r.cadena(); r.cadena(); r.salta(72);
    std::map<uint32_t, Letra> g;
    for (int i = r.cuenta(52); i > 0; i--) { uint32_t k = r.lee<uint32_t>(); Letra l; l.w = r.f(); l.h = r.f(); l.x = r.f(); l.y = r.f(); l.avance = r.f(); for (int &v : l.r) v = r.i32(); r.salta(12); g[k] = l; }
    for (int i = r.cuenta(16); i > 0; i--) { r.i32(); uint32_t c = r.lee<uint32_t>(), k = r.lee<uint32_t>(); r.f(); auto it = g.find(k); if (it != g.end()) a.l[c] = it->second; }
    a.tex = &t; return !r.mal && !a.l.empty();
}
static bool esLamina(const Textura &t) { return t.nombre.size() > 6 && t.nombre.compare(t.nombre.size() - 6, 6, " Atlas") == 0 && t.nombre.find("SDF") == std::string::npos; }

static int abierta = 0, fallida = 0;  // fuente lista para dibujar y la ultima que no se pudo abrir
static std::map<uint32_t, LetraGrande> grandes;
static const LetraGrande *grande(uint32_t c) {
    auto it = grandes.find(c);
    if (it == grandes.end()) { LetraGrande l; const Opcion &o = fuentes[mods.fuente]; if (!(o.sistema ? sistemaLetra && sistemaLetra(c, l) : ttfLetra(c, l))) l.w = 0;
        // Solo la parte con tinta.
        int x0 = l.w, x1 = -1, y0 = l.h, y1 = -1; for (int y = 0; y < l.h; y++) for (int x = 0; x < l.w; x++) if (l.a[(size_t)y * l.w + x] > 24) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
        if (x1 < 0) l = {}; else { LetraGrande q; q.w = x1 - x0 + 1; q.h = y1 - y0 + 1; q.izq = l.izq + x0; q.arriba = l.arriba - y0; q.a.resize((size_t)q.w * q.h); for (int y = 0; y < q.h; y++) memcpy(&q.a[(size_t)y * q.w], &l.a[(size_t)(y + y0) * l.w + x0], q.w); l = std::move(q); }
        it = grandes.emplace(c, std::move(l)).first; }
    return it->second.w ? &it->second : nullptr;
}
static bool preparaFuente() {
    if (!mods.fuente) return false;
    if (abierta == mods.fuente) return true;
    grandes.clear(); abierta = 0; const Opcion &o = fuentes[mods.fuente];
    if (!(o.sistema ? sistemaAbre && sistemaAbre(o.sistema) : ttfAbre(o.ruta))) { if (fallida != mods.fuente) anota("AVISO fuente sin abrir: %s", o.nombre.c_str()); fallida = mods.fuente; return false; }
    abierta = mods.fuente; return true;
}
// Al leer una lamina de letras: cada letra se redibuja dentro de su propio hueco, asi que medidas y textos no se mueven.
// Las laminas pequenas pasan al doble de detalle (en pantalla cada punto del juego son dos). Las letras que falten se quedan como estaban.
static int retoca(const Textura &t, int bits, std::vector<uint8_t> &d) {
    t.mult = 1; if (!esLamina(t) || !preparaFuente()) return bits;
    Alfabeto a; if (!alfabeto(t, a)) return bits;
    const int w = t.ancho, h = t.alto, m = w <= 1024 && h <= 1024 ? 2 : 1, W2 = w * m, H2 = h * m;
    auto op = [&](size_t i) -> int { return bits == 32 ? d[i * 4 + 3] >> 4 : bits == 8 ? d[d[1024 + i] * 4 + 3] >> 4 : d[(d[64 + i / 2] >> (i & 1 ? 4 : 0) & 15) * 4 + 3] >> 4; };
    std::vector<uint8_t> s(64 + (size_t)W2 * H2 / 2);
    for (int i = 0; i < 16; i++) { s[i * 4] = s[i * 4 + 1] = s[i * 4 + 2] = 255; s[i * 4 + 3] = (uint8_t)(i * 17); }
    auto pon = [&](int x, int y, int v) { const size_t i = (size_t)y * W2 + x; uint8_t &b = s[64 + i / 2]; b = i & 1 ? (uint8_t)((b & 15) | v << 4) : (uint8_t)((b & 240) | v); };
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (const int v = op((size_t)y * w + x)) for (int j = 0; j < m; j++) for (int i = 0; i < m; i++) pon(x * m + i, y * m + j, v);
    // Alto de la H y ancho de la n (o de la H, si solo hay mayusculas).
    const uint32_t ref = a.l.count('n') ? 'n' : 'H'; const LetraGrande *H = grande('H'), *N = grande(ref);
    if (H && N && a.l.count('H') && a.l.count(ref)) {
        const float ey = a.l['H'].r[3] * m / (float)H->h, ex = std::clamp(a.l[ref].r[2] * m / (float)N->w, ey * 0.55f, ey * 1.3f);
        for (auto &[c, l] : a.l) {
            if (c <= 32 || (c >= 0x500 && (c < 0x2010 || c > 0x20AC)) || l.r[2] <= 0 || l.r[3] <= 0 || l.r[0] < 0 || l.r[1] < 0 || l.r[0] + l.r[2] > w || l.r[1] + l.r[3] > h) continue;
            const LetraGrande *g = grande(c); if (!g) continue;
            const int cw = l.r[2] * m, ch = l.r[3] * m;
            const float an = std::min((float)cw, std::max(1.f, g->w * ex)), al = std::min((float)ch, std::max(1.f, g->h * ey));
            const float x0 = (cw - an) / 2, sube = l.y * m, y0 = std::clamp(sube - g->arriba * ey, 0.f, ch - al);  // y0: del borde de arriba del hueco
            const float kx = g->w / an, ky = g->h / al;
            for (int y = 0; y < ch; y++) for (int x = 0; x < cw; x++) {  // media de lo que cae en cada punto
                const float a0 = std::max(0.f, (x - x0) * kx), a1 = std::min((float)g->w, (x + 1 - x0) * kx), b0 = std::max(0.f, (y - y0) * ky), b1 = std::min((float)g->h, (y + 1 - y0) * ky); float q = 0;
                if (a1 > a0 && b1 > b0) for (int j = (int)b0; j < b1; j++) { const float fj = std::min(b1, j + 1.f) - std::max(b0, (float)j); for (int i = (int)a0; i < a1; i++) q += g->a[(size_t)j * g->w + i] * fj * (std::min(a1, i + 1.f) - std::max(a0, (float)i)); }
                q = std::pow(std::min(1.f, q / (255 * kx * ky)), 0.75f);  // algo mas de cuerpo: en pequeno, las finas se perdian
                pon(l.r[0] * m + x, (l.r[1] + l.r[3]) * m - 1 - y, (int)(q * 15 + .5f));
            }
        }
    }
    t.mult = m; t.opaca = 0;
    if (bits != 32) { d = std::move(s); return 4; }
    d.resize((size_t)W2 * H2 * 4); for (size_t i = 0; i < (size_t)W2 * H2; i++) memcpy(&d[i * 4], &s[(s[64 + i / 2] >> (i & 1 ? 4 : 0) & 15) * 4], 4);
    return 32;
}
static void cambiaFuente() { W->recursos([](Cosa *c) { if (c->clase == 28 && esLamina(*(Textura *)c)) ((Textura *)c)->version++; }); }

void modsInicia(Mundo &w, const std::string &guardado, const std::string &propias) {
    W = &w; casa = guardado; fuentes = {{"Original", "", 0}, {"Vita (negrita / bold)", "", 1}, {"Vita (normal / regular)", "", 2}, {"Vita (estrecha / narrow)", "", 3}, {"Vita (con remates / serif)", "", 4}};
    if (!propias.empty()) busca(propias);
    if (!casa.empty()) busca(casa + "/fuentes");
    std::stable_sort(fuentes.begin() + 5, fuentes.end(), [](const Opcion &a, const Opcion &b) { return a.nombre < b.nombre; });
    fuentes.erase(std::unique(fuentes.begin() + 5, fuentes.end(), [](const Opcion &a, const Opcion &b) { return a.nombre == b.nombre; }), fuentes.end());
    if (fuentes.size() > 100) fuentes.resize(100);
    lee(); retocaTextura = retoca;
    anota("mods: %d fuentes, elegida %s", (int)fuentes.size(), fuentes[mods.fuente].nombre.c_str());
}
bool modsMota(const Mota &m, size_t n) {  // las que quedan se eligen por su numero propio, para que no parpadeen
    if (!mods.particulas) return true;
    return mods.particulas == 1 && (n <= 32 || ((int)(m.az * 4096) & (n > 64 ? 3 : 1)) == 0);
}

// ---- menu ----
enum { F_FUENTE, F_POLVO, F_ESTELA, F_BRILLO, F_BORDE, F_AIRE, F_TOQUE, F_FPS, F_ORIGINAL, FILAS };
static bool abierto = false, traga = false;
static int fila = 0, selDesde = -1, selSuelta = 0; static long reloj = 0;
static Alfabeto letras;
static bool hayLetras() {
    if (letras.tex) return true;
    const Textura *t = nullptr; W->recursos([&](Cosa *c) { if (c->clase == 28 && c->nombre == "DPComic Atlas") t = (const Textura *)c; });
    return t && alfabeto(*t, letras);
}
static void mueve(int d) {
    auto da = [](bool &b) { b = !b; };
    switch (fila) {
        case F_FUENTE: mods.fuente = (mods.fuente + d + (int)fuentes.size()) % (int)fuentes.size(); cambiaFuente(); break;
        case F_POLVO: mods.particulas = (mods.particulas + d + 3) % 3; break;
        case F_ESTELA: da(mods.estelas); break;
        case F_BRILLO: da(mods.brillo); break;
        case F_BORDE: da(mods.bordes); break;
        case F_AIRE: da(mods.aire); break;
        case F_TOQUE: da(mods.toque); break;
        case F_FPS: da(mods.fps); break;
        default: break;
    }
}
bool modsCuadro(const float *e, float *s) {
    reloj++; memcpy(s, e, 28 * sizeof(float));
    auto on = [&](int i) { return e[i] >= 0.5f; };
    static bool antes[6]; static long desde[6];
    const bool ya[6] = {on(4) || on(16), on(5) || on(17), on(6) || on(18), on(7) || on(19), on(0), on(1) || on(12)};
    bool pulsa[6]; for (int i = 0; i < 6; i++) { if (ya[i] && !antes[i]) desde[i] = reloj; const long t = reloj - desde[i]; pulsa[i] = ya[i] && (!antes[i] || (i < 4 && t >= 24 && t % 6 == 0)); antes[i] = ya[i]; }
    if (abierto) {
        memset(s, 0, 28 * sizeof(float));
        if (traga) { if (!on(12) && !on(13)) traga = false; return true; }  // los botones que lo abrieron
        if (pulsa[0]) fila = (fila + FILAS - 1) % FILAS;
        if (pulsa[1]) fila = (fila + 1) % FILAS;
        if (fila == F_ORIGINAL) { if (pulsa[4]) { const bool f = mods.fuente != 0; mods = Mods(); if (f) cambiaFuente(); } }
        else if (pulsa[2]) mueve(-1); else if (pulsa[3] || pulsa[4]) mueve(1);
        if (pulsa[5]) { abierto = false; traga = true; guarda(); grandes.clear(); if (!mods.fuente) { ttfCierra(); abierta = 0; } }
        return true;
    }
    if (!mods.toque) s[26] = s[27] = 0;
    if (traga) {  // hasta soltarlo todo, el juego no ve nada
        for (int i = 0; i < 28; i++) if (on(i)) { memset(s, 0, 28 * sizeof(float)); return false; }
        traga = false;
    }
    // SELECT + START abre el menu. SELECT solo sigue siendo el mapa: un toque corto llega al soltarlo; mantenido, a los 0,2 s.
    s[13] = 0;
    if (on(13)) {
        if (selDesde < 0) selDesde = (int)reloj;
        if (on(12) && hayLetras()) { abierto = traga = true; selDesde = -1; selSuelta = 0; memset(s, 0, 28 * sizeof(float)); return true; }
        if (reloj - selDesde >= 12) s[13] = 1;
    } else if (selDesde >= 0) { selSuelta = reloj - selDesde < 12 ? 4 : 0; selDesde = -1; }
    if (selSuelta > 0) { selSuelta--; s[13] = 1; }
    return false;
}

// ---- dibujo ----
static void cuadro(Lamina &l, const Textura *t, float x, float y, float w, float h, const float *uv, const float *c) {
    if (l.t.empty() || l.t.back().tex != t || l.t.back().cambio || l.t.back().forma >= 0 || l.t.back().suma) l.t.push_back({t, nullptr, -1, (int)l.p.size(), 0, false});
    const float X[4] = {x, x + w, x + w, x}, Y[4] = {y, y, y + h, y + h}, U[4] = {uv[0], uv[2], uv[2], uv[0]}, V[4] = {uv[1], uv[1], uv[3], uv[3]};
    for (int i : {0, 1, 2, 0, 2, 3}) l.p.push_back({X[i], Y[i], U[i], V[i], 1 - 2.f / kLuzA, 1 - 2.f / kLuzB, {c[0], c[1], c[2], c[3]}});
    l.t.back().n += 6;
}
static void caja(Lamina &l, float x, float y, float w, float h, float r, float g, float b, float a) { const float uv[4] = {.5f, .5f, .5f, .5f}, c[4] = {r, g, b, a}; cuadro(l, W->blanca(), x, y, w, h, uv, c); }
static uint32_t signo(const char *&s) { uint32_t c = (uint8_t)*s++; int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0; if (n) c &= 0x3F >> n; while (n-- && *s) c = c << 6 | (*s++ & 0x3F); return c; }
static float escribe(Lamina *l, float x, float y, const char *s, const float *c) {  // y: linea base. Sin lamina, solo mide
    for (; *s;) {
        auto it = letras.l.find(signo(s)); if (it == letras.l.end()) it = letras.l.find('?'); if (it == letras.l.end()) continue;
        const Letra &q = it->second; const float w = (float)letras.tex->ancho, h = (float)letras.tex->alto;
        if (l && q.r[2] > 0) { const float uv[4] = {q.r[0] / w, (q.r[1] + q.r[3]) / h, (q.r[0] + q.r[2]) / w, q.r[1] / h}; cuadro(*l, letras.tex, x + q.x * 2, y - q.y * 2, q.r[2] * 2.f, q.r[3] * 2.f, uv, c); }
        x += q.avance * 2;
    }
    return x;
}
void modsPinta(Pintura &p) {
    if (!abierto && !mods.fps) return;
    if (!hayLetras()) return;
    Lamina &l = p.alta; static const float blanco[4] = {1, 1, 1, 1}, gris[4] = {.62f, .6f, .66f, 1}, oro[4] = {1, .8f, .35f, 1};
    if (mods.fps && modsFps > 0) { char b[16]; snprintf(b, sizeof b, "%.0f FPS", modsFps); caja(l, 6, 6, escribe(nullptr, 0, 0, b, blanco) + 10, 26, 0, 0, 0, .7f); escribe(&l, 11, 28, b, blanco); }
    if (!abierto) return;
    static const char *const kNombre[FILAS] = {"Fuente / Font", "Partículas / Particles", "Estelas / Trails", "Resplandor / Glow", "Bordes oscuros / Vignette", "Rayos de luz / Light rays", "Táctil / Touch", "Ver FPS / Show FPS", "Dejar todo original / Reset all"};
    static const char *const kPolvo[3] = {"Original", "Menos / Less", "Ninguna / None"};
    const bool si[FILAS] = {false, false, mods.estelas, mods.brillo, mods.bordes, mods.aire, mods.toque, mods.fps, false};
    const float x = 90, y = 44, w = 780, h = 456;
    caja(l, 0, 0, kAncho, kAlto, 0, 0, 0, .55f); caja(l, x - 4, y - 4, w + 8, h + 8, .75f, .55f, .25f, 1); caja(l, x, y, w, h, .07f, .06f, .1f, 1);
    caja(l, x + 16, y + 28 + fila * 36 + 34, w - 32, 32, .3f, .16f, .2f, 1);
    escribe(&l, x + (w - escribe(nullptr, 0, 0, "MODS", oro)) / 2, y + 40, "MODS", oro);
    for (int i = 0; i < FILAS; i++) {
        const float *c = i == fila ? blanco : gris, by = y + 28 + i * 36 + 58; escribe(&l, x + 30, by, kNombre[i], c);
        if (i == F_ORIGINAL) continue;
        std::string v = i == F_FUENTE ? fuentes[mods.fuente].nombre : i == F_POLVO ? kPolvo[mods.particulas] : si[i] ? i == F_FPS || i == F_TOQUE ? "Sí / On" : "Original" : "No / Off";
        if (i == F_FUENTE && mods.fuente && fallida == mods.fuente) v += " (?)";
        v = "< " + v + " >"; escribe(&l, x + w - 30 - escribe(nullptr, 0, 0, v.c_str(), c), by, v.c_str(), c);
    }
    escribe(&l, x + 30, y + h - 46, "ÁÉÍÓÚ áéíóú Ññ ¿Qué? ¡Sí! 0123456789", oro);
    escribe(&l, x + 30, y + h - 14, "Círculo o START: guardar y volver / Circle: save", gris);
}
