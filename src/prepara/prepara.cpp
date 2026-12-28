#include "prepara/prepara.h"

#include <dirent.h>
#include <sys/stat.h>
#include <zlib.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <vector>

#include "unity/archivo.h"

namespace prepara {
using Bytes = std::vector<uint8_t>;
static uint32_t u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t u64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static uint32_t crc(const void *d, size_t n) { return (uint32_t)crc32(0, (const Bytef *)d, (uInt)n); }
static bool hay(const std::string &r) { return tamArchivo(r) > 0; }

bool falta(const std::string &d) { return !hay(d + "/cabeceras.bin") || !hay(d + "/texturas.bin"); }

// Versiones admitidas: para admitir otra, una fila mas (y sus tamanos en revisa y revisaLogica).
static const struct { const char *numero, *build; int64_t gestor; } kVersiones[] = {{"1.0.2.1", "20620547", 666716}};
static std::string numero(const std::string &d) {  // el numero que lleva escrito el propio juego (a.b.c.d)
    Bytes b; const std::string f = d + "/globalgamemanagers"; const int64_t t = tamArchivo(f); if (t < 64 || !leeTrozo(f, 0, (size_t)std::min<int64_t>(t, 65536), b)) return "";
    for (size_t i = 0; i + 24 < b.size(); i += 4) {
        const uint32_t n = b[i] | b[i + 1] << 8 | b[i + 2] << 16 | (uint32_t)b[i + 3] << 24; if (n < 7 || n > 15) continue;
        size_t puntos = 0, cifras = 0; for (size_t k = 0; k < n; k++) { const char c = (char)b[i + 4 + k]; puntos += c == '.'; cifras += c >= '0' && c <= '9'; }
        if (puntos == 3 && cifras + 3 == n) return std::string((const char *)&b[i + 4], n);
    }
    return "";
}
std::string version(const std::string &d) {
    const std::string n = numero(d); if (n.empty()) return "Steam, sin leer la version";
    for (auto &v : kVersiones) if (n == v.numero && tamArchivo(d + "/globalgamemanagers") == v.gestor) return "Steam " + n + " (build " + v.build + ")";
    return "Steam " + n;
}
static std::string otra(const std::string &d) { const std::string n = numero(d); return n.empty() || n == kVersiones[0].numero ? " no es de la 1.0.2.1 o se copio a medias" : ": hace falta la 1.0.2.1 y la tuya es la " + n; }
std::string revisaLogica(const std::string &d) {
    static const struct { const char *n; int64_t t; } pide[] = {{"Assembly-CSharp", 811008}, {"mscorlib", 4631552}, {"UnityEngine.CoreModule", 1275584}, {"Assembly-CSharp-firstpass", 110080}, {"Unity.TextMeshPro", 370688}, {"UnityEngine.UI", 247808},
        {"System", 2639360}, {"System.Core", 1113088}, {"netstandard", 90112}, {"UnityEngine.IMGUIModule", 0}, {"UnityEngine.UIModule", 0}, {"UnityEngine.TextCoreFontEngineModule", 0}, {"UnityEngine.TextRenderingModule", 0},
        {"UnityEngine.ParticleSystemModule", 0}, {"UnityEngine.Physics2DModule", 0}, {"UnityEngine.PhysicsModule", 0}, {"UnityEngine.AnimationModule", 0}, {"UnityEngine.AudioModule", 0}, {"UnityEngine.JSONSerializeModule", 0},
        {"Unity.Addressables", 0}, {"com.rlabrecque.steamworks.net", 0}};
    for (auto &x : pide) {
        const int64_t t = tamArchivo(d + "/Managed/" + x.n + ".dll");
        if (t <= 0) return std::string("Falta Managed/") + x.n + ".dll";
        if (x.t && t != x.t) return std::string(x.n) + ".dll" + otra(d);
    }
    return "";
}
std::string revisa(const std::string &juego, const std::string &d) {
    // Tamanos de la version 1.0.2.1 (build 20620547), la unica probada.
    static const struct { const char *n; int64_t t; } pide[] = {
        {"level0", 12744}, {"level0.resS", 131232}, {"level1", 453212}, {"level1.resS", 131232}, {"level2", 966556}, {"level2.resS", 131232}, {"level3", 76428}, {"level3.resS", 131232},
        {"level4", 32520}, {"level4.resS", 131232}, {"level5", 4888}, {"level5.resS", 131232}, {"globalgamemanagers", 666716}, {"globalgamemanagers.assets", 721416}, {"globalgamemanagers.assets.resS", 3948032},
        {"resources.assets", 9196776}, {"resources.assets.resS", 64886128}, {"sharedassets0.assets", 52576}, {"sharedassets0.resource", 69409248}, {"sharedassets1.assets", 341124}, {"sharedassets1.assets.resS", 19430560},
        {"sharedassets2.assets", 6675064}, {"sharedassets2.assets.resS", 175032768}, {"sharedassets3.assets", 7673}, {"sharedassets4.assets", 167252}, {"sharedassets4.assets.resS", 4106240}, {"sharedassets5.assets", 4157}};
    for (auto &x : pide) {
        const int64_t t = tamArchivo(d + "/" + x.n);
        if (t < 0) return std::string("Falta ShogunShowdown_Data/") + x.n;
        if (t != x.t) return x.n + otra(d);
    }
    const int64_t t = tamArchivo(juego + "/UnityPlayer.dll");
    if (t < 0) return "Falta UnityPlayer.dll";
    return t == 29420976 ? std::string() : "UnityPlayer.dll" + otra(d);
}

// Escribe con otro nombre y solo al final le pone el bueno: si se corta la luz, no queda un archivo a medias que parezca entero.
struct Sal {
    std::string ruta; FILE *f; bool bien; std::vector<char> tampon;
    explicit Sal(const std::string &r) : ruta(r), f(fopen((r + ".tmp").c_str(), "wb")), bien(f != nullptr), tampon(256 * 1024) { if (f) setvbuf(f, tampon.data(), _IOFBF, tampon.size()); }
    void pon(const void *d, size_t n) { if (bien && n && fwrite(d, 1, n, f) != n) bien = false; }
    bool cierra() {
        if (!f) return false;
        if (fclose(f)) bien = false;
        f = nullptr; const std::string t = ruta + ".tmp";
        if (bien) { remove(ruta.c_str()); bien = rename(t.c_str(), ruta.c_str()) == 0; }
        if (!bien) remove(t.c_str());
        return bien;
    }
    ~Sal() { if (f) { bien = false; cierra(); } }
};

// Cabeceras de sonido que lleva UnityPlayer.dll: {direccion, largo, crc, comun, corte, trozo}
static bool cabeceras(const std::string &dll, const std::string &sal, Avance av) {
    Bytes d; const int64_t tam = tamArchivo(dll);
    if (tam < 4096 || !leeTrozo(dll, 0, (size_t)tam, d)) return false;
    const size_t N = d.size(), pe = u32(&d[60]);
    if (pe + 24 > N) return false;
    const int ns = d[pe + 6] | d[pe + 7] << 8; const size_t op = d[pe + 20] | d[pe + 21] << 8;
    if (pe + 24 + op + 40 * (size_t)ns > N) return false;
    const uint64_t base = u64(&d[pe + 48]);
    struct Sec { uint32_t va, n, o; }; std::vector<Sec> sec;
    for (int i = 0; i < ns; i++) { const uint8_t *q = &d[pe + 24 + op + 40 * i]; sec.push_back({u32(q + 12), u32(q + 16), u32(q + 20)}); }
    auto pos = [&](uint64_t v) -> size_t { for (auto &s : sec) if (v >= base + s.va && v < base + s.va + s.n) return (size_t)(v - base - s.va + s.o); return 0; };
    auto cabe = [&](size_t p, size_t n) { return p <= N && n <= N - p; };
    std::map<uint32_t, Bytes> r;
    for (auto &s : sec) {
        const size_t fin = std::min<size_t>((size_t)s.o + s.n, N);
        for (size_t p = s.o & ~7u; p + 32 < fin; p += 4) {
            if (!(p & 0xfffff) && av) av("Sonido", (float)p / N);
            const uint32_t largo = u32(&d[p + 8]), c = u32(&d[p + 12]);
            if (largo <= 1000 || largo >= 9000 || !c) continue;
            const size_t q = pos(u64(&d[p])); if (!q) continue;
            const uint64_t w = u64(&d[p + 16]); const uint32_t corte = u32(&d[p + 24]), medio = u32(&d[p + 28]);
            if (w && medio > 0 && medio < 256 && corte < largo && corte + medio <= largo) {  // repartida: comun + trozo propio + comun
                const size_t k = pos(w);
                if (k && cabe(k, largo) && cabe(q, medio)) for (int j = 0; j < 2; j++) {
                    Bytes h(d.begin() + k, d.begin() + k + corte); h.insert(h.end(), d.begin() + q, d.begin() + q + medio);
                    const size_t s2 = k + corte + (j ? medio : 0); h.insert(h.end(), d.begin() + s2, d.begin() + s2 + (largo - corte - medio));
                    if (crc(h.data(), h.size()) == c) r[c] = std::move(h);
                }
            }
            if (cabe(q, largo) && !memcmp(&d[q], "\x05vorbis", 7) && crc(&d[q], largo) == c) r[c] = Bytes(d.begin() + q, d.begin() + q + largo);
        }
    }
    if (r.empty()) return false;
    Sal f(sal);
    for (auto &[k, v] : r) { const uint32_t h[2] = {k, (uint32_t)v.size()}; f.pon(h, 8); f.pon(v.data(), v.size()); }
    return f.cierra();
}

struct Imagen { std::string archivo; int64_t lugar; int an, al, formato; bool entera; };
static void imagenes(const Archivo &a, std::vector<Imagen> &sal, std::set<std::pair<std::string, int64_t>> &vistas) {
    std::vector<const Objeto *> v;
    for (auto &o : a.objetos) if (o.second.clase == 28) v.push_back(&o.second);
    std::sort(v.begin(), v.end(), [](auto *x, auto *y) { return x->desp < y->desp; });
    for (auto *o : v) {
        Lector l = a.lector(*o); const std::string nom = l.cadena();
        l.salta(6); l.alinea();
        const int an = l.i32(), al = l.i32(); l.i32(); l.i32(); const int f = l.i32(); l.i32();
        l.salta(4 + 12 + 24 + 8); l.salta(l.cuenta(1)); l.alinea();
        if (l.i32()) continue;
        const int64_t d = l.lee<int64_t>(); const uint32_t t = l.lee<uint32_t>(); const std::string arch = l.cadena();
        const int bpp = f == 1 ? 1 : f == 3 ? 3 : f == 4 || f == 5 ? 4 : 0;
        if (l.mal || !bpp || an <= 0 || al <= 0 || t < (uint64_t)an * al * bpp || arch.empty() || !vistas.insert({arch, d}).second) continue;
        sal.push_back({arch, d, an, al, f, nom == "GamepadGlyphs"});
    }
}
static inline uint32_t punto(const uint8_t *b, size_t i, int f) {
    if (f == 4) return u32(b + i * 4);
    if (f == 5) { const uint8_t *p = b + i * 4; return p[1] | p[2] << 8 | p[3] << 16 | (uint32_t)p[0] << 24; }
    if (f == 1) return 0xffffffu | (uint32_t)b[i] << 24;  // letras: solo transparencia
    const uint8_t *p = b + i * 3; return p[0] | p[1] << 8 | p[2] << 16 | 0xff000000u;
}
struct Colores {  // hasta 256 distintos
    uint32_t c[1024]; int16_t n[1024]; int cuantos = 0;
    Colores() { memset(n, -1, sizeof n); }
    int busca(uint32_t v) const { uint32_t k = (v * 2654435761u) >> 22; while (n[k] >= 0 && c[k] != v) k = (k + 1) & 1023; return (int)k; }
    bool mete(uint32_t v) { const int k = busca(v); if (n[k] >= 0) return true; if (cuantos == 256) return false; c[k] = v; n[k] = 0; cuantos++; return true; }
};
static bool texturas(const std::string &datos, const std::string &sal, Avance av, std::string &pega) {
    std::vector<std::string> l;
    if (DIR *q = opendir(datos.c_str())) { while (dirent *e = readdir(q)) {
        const std::string s = e->d_name; const bool as = s.size() > 7 && !s.compare(s.size() - 7, 7, ".assets");
        if (as || (s.find('.') == std::string::npos && (!s.rfind("level", 0) || !s.rfind("globalgamemanagers", 0)))) l.push_back(s);
    } closedir(q); }
    std::sort(l.begin(), l.end());
    std::vector<Imagen> im; std::set<std::pair<std::string, int64_t>> vistas;
    for (auto &s : l) { Archivo a; if (!a.abrir(datos, s)) { pega = "No se pudo leer " + s; return false; } imagenes(a, im, vistas); }
    if (im.empty()) { pega = "No se encontraron imagenes"; return false; }
    double todo = 0, van = 0; for (auto &i : im) todo += (double)i.an * i.al;
    Sal f(sal); const uint32_t n = (uint32_t)im.size();
    Bytes tabla(8 + 32 * (size_t)n); memcpy(&tabla[0], "SHTX", 4); memcpy(&tabla[4], &n, 4); f.pon(tabla.data(), tabla.size());
    uint32_t p = (uint32_t)tabla.size(); Bytes b, crudo, z; uint32_t ult = 0;
    for (uint32_t k = 0; k < n; k++) {
        const Imagen &i = im[k]; const size_t m = (size_t)i.an * i.al; const int bpp = i.formato == 1 ? 1 : i.formato == 3 ? 3 : 4;
        if (av) av("Im\xc3\xa1genes", (float)(van / todo));
        if (!leeTrozo(datos + "/" + i.archivo, i.lugar, m * bpp, b)) { pega = "No se pudo leer " + i.archivo; return false; }
        Colores c; bool pocos = !i.entera;
        for (size_t j = 0; pocos && j < m; j++) { const uint32_t v = punto(b.data(), j, i.formato); if (j && v == ult) continue; ult = v; pocos = c.mete(v); }
        int bits = 32;
        if (!pocos) { crudo.resize(m * 4); for (size_t j = 0; j < m; j++) { const uint32_t v = punto(b.data(), j, i.formato); memcpy(&crudo[j * 4], &v, 4); } }
        else {
            bits = c.cuantos <= 16 && i.an % 2 == 0 ? 4 : 8;
            uint32_t pal[256] = {}; int q = 0; for (int j = 0; j < 1024; j++) if (c.n[j] >= 0) pal[q++] = c.c[j];
            std::sort(pal, pal + q); for (int j = 0; j < q; j++) c.n[c.busca(pal[j])] = (int16_t)j;
            const size_t cab = (size_t)4 << bits; crudo.assign(cab + m * bits / 8, 0); memcpy(crudo.data(), pal, cab);
            uint8_t *d = &crudo[cab]; int num = 0;
            for (size_t j = 0; j < m; j++) {
                const uint32_t v = punto(b.data(), j, i.formato); if (!j || v != ult) { ult = v; num = c.n[c.busca(v)]; }
                if (bits == 8) d[j] = (uint8_t)num; else d[j / 2] |= (uint8_t)(j & 1 ? num << 4 : num);
            }
        }
        b = {};
        uLongf t = compressBound((uLong)crudo.size()); z.resize(t);
        if (compress2(z.data(), &t, crudo.data(), (uLong)crudo.size(), 6) != Z_OK) { pega = "No se pudo comprimir una imagen"; return false; }
        f.pon(z.data(), t);
        uint8_t *e = &tabla[8 + 32 * (size_t)k]; const uint32_t v[2] = {crc(i.archivo.data(), i.archivo.size()), p}, w[4] = {(uint32_t)i.an, (uint32_t)i.al, (uint32_t)bits, (uint32_t)t};
        memcpy(e, v, 8); memcpy(e + 8, &i.lugar, 8); memcpy(e + 16, w, 16); p += (uint32_t)t; van += m;
        if (crudo.capacity() > 8u << 20) { crudo = {}; z = {}; }
    }
    if (f.bien && fseek(f.f, 0, SEEK_SET)) f.bien = false;
    f.pon(tabla.data(), tabla.size());
    if (!f.cierra()) { pega = "No se pudo escribir texturas.bin (puede faltar espacio)"; return false; }
    return true;
}

std::string haz(const std::string &juego, const std::string &d, Avance av) {
    if (!hay(d + "/cabeceras.bin") && !cabeceras(juego + "/UnityPlayer.dll", d + "/cabeceras.bin", av)) return "No se pudo preparar el sonido (puede faltar espacio)";
    std::string pega;
    if (!hay(d + "/texturas.bin") && !texturas(d, d + "/texturas.bin", av, pega)) return pega;
    if (av) av("Listo", 1);
    return "";
}
}
