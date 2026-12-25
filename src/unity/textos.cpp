#include "unity/textos.h"

#include <dirent.h>

#include <algorithm>
#include <cstring>

#include "unity/archivo.h"

static uint64_t grande(const uint8_t *p, int n) { uint64_t v = 0; for (int i = 0; i < n; i++) v = v << 8 | p[i]; return v; }

static bool lz4(const uint8_t *s, size_t ns, uint8_t *d, size_t nd) {
    const uint8_t *fs = s + ns; uint8_t *p = d, *fd = d + nd;
    auto largo = [&](size_t n) { if (n == 15) { uint8_t b; do { if (s >= fs) return (size_t)-1; b = *s++; n += b; } while (b == 255); } return n; };
    while (s < fs) {
        uint8_t t = *s++;
        size_t n = largo(t >> 4);
        if (n > (size_t)(fs - s) || n > (size_t)(fd - p)) return false;
        memcpy(p, s, n); p += n; s += n;
        if (s == fs) break;
        if (fs - s < 2) return false;
        size_t o = s[0] | s[1] << 8; s += 2;
        n = largo(t & 15);
        if (n == (size_t)-1 || !o || o > (size_t)(p - d) || (n += 4) > (size_t)(fd - p)) return false;
        for (; n; n--, p++) *p = p[-(ptrdiff_t)o];
    }
    return p == fd;
}

// Primer archivo de datos dentro de un paquete UnityFS.
static bool paquete(const std::string &ruta, Archivo &a) {
    std::vector<uint8_t> b;
    int64_t t = tamArchivo(ruta);
    if (t < 64 || !leeTrozo(ruta, 0, (size_t)t, b) || memcmp(b.data(), "UnityFS", 8)) return false;
    size_t p = 8;
    uint32_t ver = (uint32_t)grande(&b[p], 4); p += 4;
    for (int i = 0; i < 2; i++) { while (p < b.size() && b[p]) p++; p++; }
    if (p + 20 > b.size()) return false;
    p += 8;
    size_t c = grande(&b[p], 4), u = grande(&b[p + 4], 4); uint32_t fl = (uint32_t)grande(&b[p + 8], 4); p += 12;
    if (ver >= 7) p = (p + 15) & ~(size_t)15;
    size_t ini = fl & 0x80 ? b.size() - c : p;
    if (c > b.size() || ini + c > b.size() || u > 1 << 24) return false;
    std::vector<uint8_t> inf(u);
    int m = fl & 63;
    if (m == 0) memcpy(inf.data(), &b[ini], std::min(c, u)); else if ((m != 2 && m != 3) || !lz4(&b[ini], c, inf.data(), u)) return false;
    if (!(fl & 0x80)) p += c;
    if (fl & 0x200) p = (p + 15) & ~(size_t)15;
    if (u < 24) return false;
    size_t q = 16, nb = grande(&inf[q], 4); q += 4;
    if (q + nb * 10 + 4 > u) return false;
    std::vector<uint8_t> d;
    for (size_t i = 0; i < nb; i++, q += 10) {
        size_t du = grande(&inf[q], 4), dc = grande(&inf[q + 4], 4); int k = (int)grande(&inf[q + 8], 2) & 63;
        size_t o = d.size();
        if (p + dc > b.size() || du > 1 << 26) return false;
        d.resize(o + du);
        if (k == 0) memcpy(&d[o], &b[p], std::min(du, dc)); else if ((k != 2 && k != 3) || !lz4(&b[p], dc, &d[o], du)) return false;
        p += dc;
    }
    if (!grande(&inf[q], 4) || q + 24 > u) return false;
    size_t o = grande(&inf[q + 4], 8), n = grande(&inf[q + 12], 8);
    if (o > d.size() || n > d.size() - o) return false;
    a.nombre = ruta;
    a.datos.assign(d.begin() + o, d.begin() + o + n);
    return a.analiza();
}

// Los datos extra (Metadata) solo guardan numeros de referencia.
static void meta(Lector &r) { r.salta((size_t)r.cuenta(8) * 8); }
static std::string cabecera(Lector &r) { r.ref(); r.i32(); r.ref(); return r.cadena(); }

void Textos::comunes() {
    if (listo_) return;
    listo_ = true;
    Archivo a, b;
    if (!paquete(dir_ + "localization-assets-shared_assets_all.bundle", a)) avisos.push_back("no se pudieron leer las claves de los textos");
    for (auto &o : a.objetos) if (o.second.clase == 114) {
        Lector r = a.lector(o.second);
        cabecera(r);
        Tabla t; t.nombre = r.cadena(); t.guid = r.cadena();
        for (int i = r.cuenta(16); i > 0; i--) { int64_t id = r.lee<int64_t>(); std::string k = r.cadena(); t.claves[k] = id; meta(r); }
        if (r.mal || t.guid.size() != 32) continue;  // otro tipo de objeto
        tablas_.push_back(std::move(t));
    }
    if (!paquete(dir_ + "localization-locales_assets_all.bundle", b)) avisos.push_back("no se pudo leer la lista de idiomas");
    std::vector<std::pair<std::pair<int, std::string>, std::string>> v;
    for (auto &o : b.objetos) if (o.second.clase == 114) {
        Lector r = b.lector(o.second);
        cabecera(r);
        std::string c = r.cadena(); meta(r);
        std::string n = r.cadena(); r.cadena(); r.salta(1); r.alinea();
        int s = r.lee<uint16_t>();
        if (r.mal || c.empty()) { avisos.push_back("idioma mal leido"); continue; }
        v.push_back({{s, n}, c});
    }
    std::sort(v.begin(), v.end());
    for (auto &x : v) idiomas_.push_back(x.second);
    if (tablas_.empty() || idiomas_.empty()) avisos.push_back("faltan textos o idiomas");
}
const std::vector<std::string> &Textos::idiomas() { comunes(); return idiomas_; }

const std::string *Textos::busca(const std::string &idi, const std::string &tab, int64_t id, const std::string &clave) {
    comunes();
    auto it = textos_.find(idi);
    if (it == textos_.end()) {
        auto &t = textos_[idi];
        std::string cod = "(" + idi + ")_assets_all.bundle", ruta;
        for (char &c : cod) c = (char)tolower(c);
        if (DIR *d = opendir(dir_.c_str())) {
            while (dirent *e = readdir(d)) { std::string n = e->d_name; if (n.size() > cod.size() && n.compare(n.size() - cod.size(), cod.size(), cod) == 0) ruta = dir_ + n; }
            closedir(d);
        }
        Archivo a;
        if (ruta.empty() || !paquete(ruta, a)) avisos.push_back("no se pudieron leer los textos en " + idi);
        for (auto &o : a.objetos) if (o.second.clase == 114) {
            Lector r = a.lector(o.second);
            std::string n = cabecera(r); r.cadena(); r.ref(); meta(r);
            std::map<int64_t, std::string> m;
            for (int i = r.cuenta(16); i > 0; i--) { int64_t k = r.lee<int64_t>(); m[k] = r.cadena(); meta(r); }
            if (r.mal) { avisos.push_back("tabla mal leida: " + n); continue; }
            size_t p = n.rfind('_');
            t[n.substr(0, p)] = std::move(m);
        }
        it = textos_.find(idi);
    }
    std::string g;
    if (tab.compare(0, 5, "GUID:") == 0) for (char c : tab.substr(5)) if (c != '-') g += c;
    for (auto &t : tablas_) if (g.empty() ? t.nombre == tab : t.guid == g) {
        if (!id) { auto k = t.claves.find(clave); if (k == t.claves.end()) return nullptr; id = k->second; }
        auto &m = it->second[t.nombre];
        auto x = m.find(id);
        return x == m.end() ? nullptr : &x->second;
    }
    return nullptr;
}
