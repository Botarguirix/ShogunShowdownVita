#include "unity/animacion.h"
#include "unity/polvo.h"

#include <zlib.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

const Archivo *Mundo::abre(const std::string &nombre) {
    auto it = archivos_.find(nombre);
    if (it != archivos_.end()) return it->second.get();
    auto a = std::make_unique<Archivo>();
    if (!a->abrir(carpeta_, nombre) && !a->abrir(carpeta_ + "/Resources", nombre)) { avisos.push_back("no se pudo abrir " + nombre); a.reset(); }
    return (archivos_[nombre] = std::move(a)).get();
}

size_t Mundo::bytesArchivos() const { size_t n = 0; for (auto &a : archivos_) if (a.second) n += a.second->datos.size(); return n; }

const Objeto *Mundo::busca(const Archivo *de, Ref r, const Archivo **en) {
    if (!r.id || r.archivo < 0 || r.archivo > (int)de->externos.size()) return nullptr;
    const Archivo *a = r.archivo ? abre(de->externos[r.archivo - 1]) : de;
    if (!a) return nullptr;
    auto it = a->objetos.find(r.id);
    if (it == a->objetos.end()) return nullptr;
    *en = a;
    return &it->second;
}

const Textura *Mundo::textura(const Archivo *de, Ref ref) {
    const Archivo *a = nullptr;
    const Objeto *o = busca(de, ref, &a);
    if (!o || o->clase != 28) return nullptr;
    auto &h = texturas_[{a, ref.id}];
    if (h) return h.get();
    auto t = std::make_unique<Textura>();
    t->clase = 28; t->id = sigId_++;
    Lector r = a->lector(*o);
    t->nombre = r.cadena(); r.i32(); r.salta(2); r.alinea();
    t->ancho = r.i32(); t->alto = r.i32(); r.i32(); r.i32(); t->formato = r.i32(); r.i32();
    r.salta(4); r.i32(); r.i32(); r.i32();
    t->filtro = r.i32(); r.i32(); r.f(); t->repU = r.i32(); t->repV = r.i32(); r.i32();
    r.i32(); r.i32();
    r.salta(r.cuenta(1)); r.alinea();
    int n = r.cuenta(1);
    t->dueno = a;
    if (n > 0) { t->dentro = true; t->desp = o->desp + (r.p - r.ini); t->tam = (uint32_t)n; }
    else { t->desp = r.lee<int64_t>(); t->tam = r.lee<uint32_t>(); t->archivo = r.cadena(); }
    if (!r.mal && !t->ancho && !t->alto) return nullptr;  // fuente que se rellena en marcha: aun vacia
    if (r.mal || t->ancho <= 0 || t->alto <= 0 || t->ancho > 16384 || t->alto > 16384) { avisos.push_back("textura mal leida: " + t->nombre); return nullptr; }
    return (h = std::move(t)).get();
}

// Hoja de dibujos de botones: donde el mando de PC tiene gatillos (LT, L2, ZL, L1) la Vita muestra su L y su R, y donde
// tiene pulsar la palanca derecha va una pantalla tocada. El boton del mapa es SELECT. Fila 0 abajo.
static void botonesVita(std::vector<uint8_t> &p) {
    auto copia = [&](int x, int y, int an, int al, int X, int Y) { for (int j = 0; j < al; j++) memcpy(&p[((Y + j) * 256 + X) * 4], &p[((y + j) * 256 + x) * 4], an * 4); };
    for (int d = 0; d < 32; d += 16) {  // L y despues R
        copia(96 + d, 192, 16, 16, 64 + d, 192);  // realce
        for (auto &q : {std::pair<int, int>{0, 192}, {64, 208}, {64, 224}, {96, 224}}) copia(32 + d, 192, 16, 16, q.first + d, q.second);
        for (auto &q : {std::pair<int, int>{128, 200}, {192, 216}, {192, 232}, {224, 232}}) copia(128 + d, 184, 16, 8, q.first + d, q.second);
    }
    auto pinta = [&](int X, int Y, int an, int al, const char *const *f) {  // f: de arriba abajo
        for (int j = 0; j < al; j++) for (int i = 0; i < an; i++) { uint8_t *d = &p[((Y + al - 1 - j) * 256 + X + i) * 4]; d[0] = 232; d[1] = 236; d[2] = 232; d[3] = f[j][i] == '#' ? 255 : 0; } };
    static const char *const nada[16] = {"                ", "                ", "                ", "                ", "                ", "                ", "                ", "                ", "                ", "                ", "                ", "                ", "                ", "                ", "                ", "                "};
    static const char *const toque[8] = {" ############## ", "##            ##", "##     ##     ##", "##    ####    ##", "##    ####    ##", "##     ##     ##", "##            ##", " ############## "};
    static const char *const lyr[8] = {"                ", " #         ###  ", " #      #  #  # ", " #     ### ###  ", " #      #  # #  ", " ###       #  # ", "                ", "                "};
    static const char *const sel[8] = {"          ", "### ### # ", "#   #   # ", "### ##  # ", "  # #   # ", "### ### ##", "          ", "          "};
    pinta(240, 112, 16, 16, nada); pinta(240, 116, 16, 8, toque); pinta(224, 112, 16, 16, nada); pinta(224, 116, 16, 8, lyr); pinta(163, 168, 10, 8, sel);
}

int (*retocaTextura)(const Textura &, int, std::vector<uint8_t> &) = nullptr;
int Mundo::compacta(const Textura &t, std::vector<uint8_t> &sal) {
    struct Pieza { uint32_t ini; int an, al, bits; uint32_t n; };
    static std::vector<uint8_t> f; static std::map<std::pair<uint32_t, int64_t>, Pieza> tabla; static bool leido = false;
    auto u = [&](size_t p) { uint32_t v; memcpy(&v, &f[p], 4); return v; };
    if (!leido) {
        leido = true; const std::string r = carpeta_ + "/texturas.bin";
        FILE *g = fopen(r.c_str(), "rb"); if (g) { fseek(g, 0, SEEK_END); long n = ftell(g); rewind(g); f.resize(n > 8 ? n : 0); if (n <= 8 || fread(f.data(), 1, n, g) != (size_t)n || memcmp(f.data(), "SHTX", 4)) f.clear(); fclose(g); }
        if (f.empty()) avisos.push_back("falta texturas.bin: se leeran las imagenes originales, mas despacio");
        else for (uint32_t i = 0, n = u(4); i < n; i++) { size_t p = 8 + 32 * (size_t)i; if (p + 32 > f.size()) break; tabla[{u(p), (int64_t)(u(p + 8) | (uint64_t)u(p + 12) << 32)}] = {u(p + 4), (int)u(p + 16), (int)u(p + 20), (int)u(p + 24), u(p + 28)}; }
    }
    if (t.dentro || t.archivo.empty() || f.empty()) return 0;
    auto it = tabla.find({(uint32_t)crc32(0, (const Bytef *)t.archivo.data(), (uInt)t.archivo.size()), t.desp});
    if (it == tabla.end() || it->second.an != t.ancho || it->second.al != t.alto || (size_t)it->second.ini + it->second.n > f.size()) return 0;
    const Pieza &q = it->second; uLongf n = (uLongf)((size_t)q.an * q.al * q.bits / 8 + (q.bits < 32 ? 4u << q.bits : 0)); sal.resize(n);
    const uLongf quiere = n; if (uncompress(sal.data(), &n, &f[q.ini], q.n) != Z_OK || n != quiere) return 0;
    if (t.opaca < 0) {  // se deja de mirar en cuanto aparece un punto transparente
        const size_t k = (size_t)q.an * q.al; const uint8_t *i = &sal[q.bits < 32 ? 4u << q.bits : 0]; bool si = true;
        for (size_t j = 0; si && j < k; j++) si = q.bits == 32 ? i[j * 4 + 3] == 255 : q.bits == 8 ? sal[i[j] * 4 + 3] == 255 : (j & 1) || (sal[(i[j / 2] & 15) * 4 + 3] == 255 && sal[(i[j / 2] >> 4) * 4 + 3] == 255);
        t.opaca = si;
    }
    return retocaTextura ? retocaTextura(t, q.bits, sal) : q.bits;
}

bool Mundo::pixeles(const Textura &t, std::vector<uint8_t> &sal) {
    if (!t.propios.empty()) { sal = t.propios; return true; }
    std::vector<uint8_t> z;
    if (int bits = compacta(t, z)) {
        if (bits == 32) sal = std::move(z);
        else { const size_t n = (size_t)t.ancho * t.alto * t.mult * t.mult; const uint8_t *i = &z[4u << bits]; sal.resize(n * 4); for (size_t k = 0; k < n; k++) { int c = bits == 8 ? i[k] : i[k / 2] >> (k & 1 ? 4 : 0) & 15; memcpy(&sal[k * 4], &z[c * 4], 4); } }
        if (t.nombre == "GamepadGlyphs" && t.ancho == 256 && t.alto == 256) botonesVita(sal);
        return true;
    }
    size_t n = (size_t)t.ancho * t.alto;
    int bpp = t.formato == 4 || t.formato == 5 ? 4 : t.formato == 3 ? 3 : t.formato == 1 ? 1 : 0;
    if (!bpp || t.tam < n * bpp) { avisos.push_back("formato sin soporte (" + std::to_string(t.formato) + "): " + t.nombre); return false; }
    std::vector<uint8_t> b;
    const uint8_t *s;
    if (t.dentro) s = t.dueno->datos.data() + t.desp;
    else { if (!leeTrozo(carpeta_ + "/" + t.archivo, t.desp, n * bpp, b)) { avisos.push_back("faltan pixeles: " + t.nombre); return false; } s = b.data(); }
    if (t.formato == 4 && !t.dentro && t.nombre != "GamepadGlyphs") { sal = std::move(b); if (retocaTextura) retocaTextura(t, 32, sal); return true; }
    sal.resize(n * 4);
    for (size_t i = 0; i < n; i++, s += bpp) {
        uint8_t *d = &sal[i * 4];
        if (t.formato == 4) __builtin_memcpy(d, s, 4);
        else if (t.formato == 5) { d[0] = s[1]; d[1] = s[2]; d[2] = s[3]; d[3] = s[0]; }
        else if (bpp == 3) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = 255; }
        else { d[0] = d[1] = d[2] = 255; d[3] = s[0]; }
    }
    if (t.nombre == "GamepadGlyphs" && t.ancho == 256 && t.alto == 256) botonesVita(sal);
    if (retocaTextura) retocaTextura(t, 32, sal);
    return true;
}

Imagen *Mundo::imagen(const Archivo *de, Ref ref) {
    const Archivo *a = nullptr;
    const Objeto *o = busca(de, ref, &a);
    if (!o || o->clase != 213) return nullptr;
    auto &h = imagenes_[{a, ref.id}];
    if (h) return h.get();
    auto s = std::make_unique<Imagen>();
    s->clase = 213; s->id = sigId_++;
    Lector r = a->lector(*o);
    s->nombre = r.cadena();
    for (float &v : s->rect) v = r.f();
    r.salta(8); for (float &v : s->borde) v = r.f();
    s->ppu = r.f(); s->pivote[0] = r.f(); s->pivote[1] = r.f();
    r.i32(); r.salta(1); r.alinea();
    r.salta(16 + 8);
    for (int i = r.cuenta(4); i > 0; i--) r.cadena();
    r.ref();
    Ref rt = r.ref(); r.ref();
    for (int i = r.cuenta(16); i > 0; i--) { r.ref(); r.cadena(); }
    r.salta((size_t)r.cuenta(48) * 48);
    r.salta(r.cuenta(1)); r.alinea();
    r.i32(); r.salta((size_t)r.cuenta(4) * 4); r.salta(r.cuenta(1)); r.alinea();
    r.salta((size_t)r.cuenta(64) * 64);
    for (float &v : s->trect) v = r.f();
    s->tdesp[0] = r.f(); s->tdesp[1] = r.f();
    s->tex = textura(a, rt);
    if (r.mal || !s->tex || !(s->ppu > 0) || s->trect[2] < 0 || s->trect[0] + s->trect[2] > s->tex->ancho + 1 || s->trect[1] + s->trect[3] > s->tex->alto + 1) {
        avisos.push_back("imagen mal leida: " + s->nombre);
        return nullptr;
    }
    return (h = std::move(s)).get();
}

Mat34 matrizDe(const Sitio &o) {
    float x = o.giro[0], y = o.giro[1], z = o.giro[2], w = o.giro[3];
    const float *s = o.esc, *t = o.pos;
    return {{(1 - 2 * (y * y + z * z)) * s[0], 2 * (x * y - z * w) * s[1], 2 * (x * z + y * w) * s[2], t[0],
             2 * (x * y + z * w) * s[0], (1 - 2 * (x * x + z * z)) * s[1], 2 * (y * z - x * w) * s[2], t[1],
             2 * (x * z - y * w) * s[0], 2 * (y * z + x * w) * s[1], (1 - 2 * (x * x + y * y)) * s[2], t[2]}};
}
Mat34 por(const Mat34 &a, const Mat34 &b) {
    Mat34 r;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++)
        r.m[i * 4 + j] = a.m[i * 4] * b.m[j] + a.m[i * 4 + 1] * b.m[4 + j] + a.m[i * 4 + 2] * b.m[8 + j] + (j == 3 ? a.m[i * 4 + 3] : 0);
    return r;
}

static bool esDeNodo(int c) {  // el objeto mismo y las piezas que cuelgan de el
    static const int k[] = {1, 2, 4, 20, 23, 33, 50, 54, 60, 61, 65, 70, 81, 82, 95, 96, 102, 108, 111, 114, 120, 124, 135, 136, 198, 199, 210, 212, 222, 223, 224, 225, 331};
    return std::binary_search(std::begin(k), std::end(k), c);
}
void Mundo::leeMolde(const Archivo *a, int64_t id) {
    auto deNodo = [&](int64_t i) { Lector r = a->lector(a->objetos.at(i)); return a->objetos.at(i).clase == 1 ? i : r.ref().id; };
    auto sitioDe = [&](int64_t g) { Lector r = a->lector(a->objetos.at(g)); r.i32(); return r.ref().id; };
    auto lee = [&](int64_t t, std::vector<int64_t> &h) { Lector r = a->lector(a->objetos.at(t)); r.salta(12 + 40); for (int i = r.cuenta(12); i > 0; i--) h.push_back(r.ref().id); return r.ref().id; };
    std::vector<int64_t> x, ids, cola{sitioDe(deNodo(id))};
    for (int64_t p; (p = lee(cola[0], x));) cola[0] = p;
    for (size_t i = 0; i < cola.size(); i++) {
        lee(cola[i], cola);
        int64_t g = a->lector(a->objetos.at(cola[i])).ref().id;
        ids.push_back(g);
        Lector r = a->lector(a->objetos.at(g));
        for (int n = r.cuenta(12); n > 0; n--) ids.push_back(r.ref().id);
    }
    leeNodos(a, ids, true);
}

Cosa *Mundo::cosa(const Archivo *de, Ref r) {
    const Archivo *a = nullptr;
    const Objeto *o = busca(de, r, &a);
    if (!o) return nullptr;
    if (o->clase == 213) return imagen(de, r);
    if (o->clase == 28) return const_cast<Textura *>(textura(de, r));
    auto it = escena_.find({a, r.id});
    if (it != escena_.end()) return it->second;
    Lector v = a->lector(*o);
    if (esDeNodo(o->clase) && (o->clase != 114 || v.ref().id)) {
        if (!a->nombre.compare(0, 5, "level")) return nullptr;  // ya no esta en la escena
        auto k = porRef_.find({a, r.id});
        if (k == porRef_.end()) { leeMolde(a, r.id); k = porRef_.find({a, r.id}); }
        return k == porRef_.end() ? nullptr : k->second;
    }
    auto &h = porRef_[{a, r.id}];
    if (h) return h;
    Lector q = a->lector(*o);
    if (o->clase == 114) {
        q.ref();
        q.i32();
        auto s = std::make_unique<Suelto>();
        s->clase = 114; s->de = a; s->datos = *o;
        const Archivo *as = nullptr;
        const Objeto *os = busca(a, q.ref(), &as);
        if (!os || os->clase != 115) return nullptr;
        s->nombre = q.cadena();
        Lector w = as->lector(*os);
        w.cadena(); w.salta(4 + 16); s->guion = w.cadena(); s->espacio = w.cadena();
        return h = anade(std::move(s));
    }
    if (o->clase == 21) {
        auto m = std::make_unique<Material>();
        m->clase = 21; m->nombre = q.cadena();
        m->sombraC = cosa(a, q.ref());
        if (m->sombraC) m->sombra = m->sombraC->nombre;
        m->pixel = m->sombra == "TextMeshPro/Bitmap";
        m->iluminado = m->sombra == "Universal Render Pipeline/2D/Sprite-Lit-Default" || m->sombra == "Shader Graphs/ColorReplacement_6" || m->sombra == "Shader Graphs/ColorReplacement_12";
        for (int k = 0; k < 2; k++) for (int i = q.cuenta(4); i > 0; i--) q.cadena();
        q.salta(8 + 4);
        for (int i = q.cuenta(8) * 2; i > 0; i--) q.cadena();
        for (int i = q.cuenta(4); i > 0; i--) q.cadena();
        for (int i = q.cuenta(32); i > 0; i--) { int k = propiedad(q.cadena()); m->tex[k] = const_cast<Textura *>(textura(a, q.ref())); q.salta(16); }
        for (int i = q.cuenta(8); i > 0; i--) { q.cadena(); q.i32(); }
        for (int i = q.cuenta(8); i > 0; i--) { int k = propiedad(q.cadena()); m->num[k] = q.f(); }
        for (int i = q.cuenta(20); i > 0; i--) { int k = propiedad(q.cadena()); auto &c = m->col[k]; for (float &v : c) v = q.f(); }
        if (q.mal) avisos.push_back("material mal leido: " + m->nombre);
        return h = anade(std::move(m));
    }
    // Lienzo donde el original pinta la escena a 480x270 antes de ampliarla; aqui se pinta ya en su sitio.
    if (o->clase == 84) { auto t = std::make_unique<Textura>(); t->clase = 84; t->nombre = q.cadena(); t->ancho = 480; t->alto = 270; t->pantalla = true; return h = anade(std::move(t)); }
    if (o->clase == 83) { auto s = std::make_unique<Sonido>(); s->clase = 83; s->nombre = q.cadena(); q.salta(4); s->canales = q.i32(); s->hz = q.i32(); q.salta(4); s->largo = q.f(); q.salta(1); q.alinea(); q.salta(4 + 3); q.alinea(); s->archivo = q.cadena(); s->desp = q.lee<int64_t>(); s->tam = q.lee<int64_t>(); return h = anade(std::move(s)); }
    if (o->clase == 74) return h = anade(leeClip(*this, a, q));
    if (o->clase == 91) return h = anade(leeControl(*this, a, q));
    if (o->clase == 49) { auto s = std::make_unique<Escrito>(); s->clase = 49; s->nombre = q.cadena(); s->datos = q.cadena(); return h = anade(std::move(s)); }
    auto c = std::make_unique<Cosa>();
    c->clase = o->clase; c->nombre = q.cadena();
    if (o->clase == 48) {  // el nombre de un sombreador va dentro de su cuerpo
        const char *b = (const char *)a->datos.data() + o->desp;
        for (const char *n : {"TextMeshPro/Bitmap", "TextMeshPro/Sprite", "TextMeshPro/Mobile/Distance Field", "Universal Render Pipeline/2D/Sprite-Lit-Default", "Shader Graphs/ColorReplacement_6", "Shader Graphs/ColorReplacement_12"})
            if (std::search(b, b + o->tam, n, n + strlen(n)) != b + o->tam) { c->nombre = n; break; }
    }
    return h = anade(std::move(c));
}

int propiedad(const std::string &n) { static std::map<std::string, int> m; auto it = m.find(n); return it != m.end() ? it->second : m[n] = (int)m.size() + 1; }
Cosa *Mundo::porId(int32_t id) {
    for (auto &n : nodos) { if (n->id == id) return n.get(); for (auto &c : n->comps) if (c->id == id) return c.get(); }
    Cosa *r = nullptr;
    recursos([&](Cosa *c) { if (c->id == id) r = c; });
    return r;
}
Textura *Mundo::blanca() {
    if (blanca_) return blanca_;
    auto t = std::make_unique<Textura>();
    t->clase = 28; t->ancho = t->alto = 4; t->formato = 4; t->nombre = "UnityWhite"; t->propios.assign(64, 255);
    return blanca_ = anade(std::move(t));
}
Material *Mundo::materialUI() {
    if (matUI_) return matUI_;
    auto m = std::make_unique<Material>();
    m->clase = 21; m->nombre = "Default UI Material"; m->sombra = "UI/Default"; m->tex[propiedad("_MainTex")] = nullptr;
    return matUI_ = anade(std::move(m));
}
std::vector<Cosa *> Mundo::recursoTodos(const std::string &ruta, bool carpeta) {
    const Archivo *a = abre("globalgamemanagers");
    std::vector<Cosa *> v;
    if (!a) return v;
    if (rutas_.empty()) for (auto &o : a->objetos) if (o.second.clase == 147) { Lector r = a->lector(o.second); for (int i = r.cuenta(16); i > 0; i--) { std::string s = r.cadena(); rutas_.insert({s, r.ref()}); } }
    std::string k = ruta;
    for (char &c : k) if (c >= 'A' && c <= 'Z') c += 32;
    while (carpeta && !k.empty() && k.back() == '/') k.pop_back();
    for (auto it = rutas_.lower_bound(k); it != rutas_.end() && !it->first.compare(0, k.size(), k); ++it)
        if (it->first.size() == k.size() || (carpeta && (k.empty() || it->first[k.size()] == '/'))) if (Cosa *c = cosa(a, it->second)) v.push_back(c);
    return v;
}
void Mundo::leeEtiquetas() {
    if (!etiquetas_.empty()) return;
    const char *const fijas[] = {"Untagged", "Respawn", "Finish", "EditorOnly", "", "MainCamera", "Player", "GameController"};
    for (int i = 0; i < 8; i++) etiquetas_[fijas[i]] = i;
    if (const Archivo *a = abre("globalgamemanagers")) for (auto &o : a->objetos) if (o.second.clase == 78) { Lector r = a->lector(o.second); for (int i = 0, n = r.cuenta(4); i < n; i++) etiquetas_[r.cadena()] = 20000 + i; }
}
int Mundo::etiqueta(const std::string &n) { leeEtiquetas(); auto it = etiquetas_.find(n); return it == etiquetas_.end() ? -1 : it->second; }
std::string Mundo::nombreEtiqueta(int n) { leeEtiquetas(); for (auto &e : etiquetas_) if (e.second == n) return e.first; return "Untagged"; }
int Mundo::capaPorNombre(const std::string &n) { ordenDeCapa(0); auto it = nomCapas_.find(n); return it == nomCapas_.end() ? 0 : it->second; }
int Mundo::ordenDeCapa(int id) {  // la capa "Default" vale 0
    if (capas_.empty()) if (const Archivo *a = abre("globalgamemanagers")) for (auto &o : a->objetos) if (o.second.clase == 78) {
        Lector r = a->lector(o.second);
        for (int i = r.cuenta(4); i > 0; i--) r.cadena();
        for (int i = r.cuenta(4); i > 0; i--) r.cadena();
        std::vector<int> v;
        for (int i = r.cuenta(8); i > 0; i--) { std::string n = r.cadena(); v.push_back(r.i32()); nomCapas_[n] = v.back(); }
        int d = (int)(std::find(v.begin(), v.end(), 0) - v.begin());
        for (size_t i = 0; i < v.size(); i++) capas_[v[i]] = (int)i - d;
        if (r.mal || v.empty()) avisos.push_back("capas de orden mal leidas");
    }
    return capas_[id];
}

// ---- colocacion por anclas ----
void (*alCambiarTamano)(Nodo *n);
static void ancla(const Sitio *s, int i, float &origen, float &largo) {
    largo = s->padre && s->padre->rect ? s->padre->tam[i] : 0;
    origen = (s->padre && s->padre->rect ? -s->padre->piv[i] * largo : 0) + largo * (s->anc[0][i] + (s->anc[1][i] - s->anc[0][i]) * s->piv[i]);
}
void encaja(Sitio *s) { for (int i = 0; i < 2; i++) { float o, l; ancla(s, i, o, l); s->tam[i] = l * (s->anc[1][i] - s->anc[0][i]) + s->delta[i]; s->pos[i] = o + s->ancPos[i]; } }
void desdePos(Sitio *s) { if (s->rect) for (int i = 0; i < 2; i++) { float o, l; ancla(s, i, o, l); s->ancPos[i] = s->pos[i] - o; } }
static void baja(Sitio *s, std::vector<Nodo *> &v) {
    if (!s->rect) return;
    float a[2] = {s->tam[0], s->tam[1]};
    encaja(s);
    if (a[0] != s->tam[0] || a[1] != s->tam[1]) v.push_back(s->nodo);
    for (Sitio *h : s->hijos) baja(h, v);
}
void recalcula(Sitio *s) {
    std::vector<Nodo *> v;
    baja(s, v);
    if (alCambiarTamano) for (Nodo *n : v) if (!n->rota) alCambiarTamano(n);
}
static void primera(Sitio *s) { if (s->rect) encaja(s); for (Sitio *h : s->hijos) primera(h); }

const std::vector<Comp *> &Mundo::deClase(int c) {
    auto &p = porClase_[c];
    if (p.first != cambios) { p.first = cambios; p.second.clear(); for (auto &n : nodos) for (auto &k : n->comps) if (k->clase == c) p.second.push_back(k.get()); }
    return p.second;
}
bool Mundo::chocan(int a, int b) {
    if (choques_.empty()) { choques_.assign(32, ~0u); if (const Archivo *g = abre("globalgamemanagers")) for (auto &o : g->objetos) if (o.second.clase == 55) { Lector r = g->lector(o.second); r.salta(64); if (r.i32() == 32) for (auto &x : choques_) x = r.lee<uint32_t>(); else avisos.push_back("tabla de choques mal leida"); } }
    return choques_[a & 31] >> (b & 31) & 1;
}
std::string Mundo::nombreGuion(const Archivo *de, Ref r) {
    const Archivo *a = nullptr; const Objeto *o = busca(de, r, &a);
    if (!o || o->clase != 115) return "";
    Lector q = a->lector(*o); q.cadena(); q.salta(20); return q.cadena();
}
void Mundo::pon(Nodo *n, std::unique_ptr<Comp> c) { cambios++; c->nodo = n; if (!c->id) c->id = sigId_++; n->lleva |= c->clase == 225 || c->clase == 210 || c->clase == 222 || c->clase == 223 ? 1 : 0; n->lleva |= c->clase == 212 || c->clase == 96 || c->clase == 199 || c->clase == 223 ? 2 : 0; n->comps.push_back(std::move(c)); }

Nodo *Mundo::nuevoNodo(const std::string &nombre) {
    auto n = std::make_unique<Nodo>();
    n->clase = 1; n->id = sigId_++; n->nombre = nombre; n->visible = true;
    auto t = std::make_unique<Sitio>();
    t->clase = 4; n->sitio = t.get();
    pon(n.get(), std::move(t));
    nodos.push_back(std::move(n));
    return nodos.back().get();
}

void Mundo::activa(Nodo *n) {
    n->visible = !n->molde && n->activo && (!n->sitio->padre || n->sitio->padre->nodo->visible);
    for (size_t i = 0; i < n->sitio->hijos.size(); i++) activa(n->sitio->hijos[i]->nodo);
}

bool Mundo::cargaEscena(const std::string &nombre) {
    const Archivo *a = abre(nombre);
    if (!a) return false;
    escena_.clear();
    std::vector<int64_t> ids;  // orden fijo, para que cada arranque sea identico
    for (auto &o : a->objetos) ids.push_back(o.first);
    std::sort(ids.begin(), ids.end());
    leeNodos(a, ids, false);
    std::stable_sort(guiones.begin(), guiones.end(), [](const Guion *x, const Guion *y) { return x->turno < y->turno; });
    return true;
}

void Mundo::leeNodos(const Archivo *a, const std::vector<int64_t> &ids, bool molde) {
    auto &indice = molde ? porRef_ : escena_;
    std::vector<std::pair<Nodo *, std::vector<int64_t>>> partes;
    std::vector<std::pair<Sitio *, std::vector<int64_t>>> hijos;
    std::unordered_map<int64_t, std::unique_ptr<Comp>> comps;
    for (int64_t id : ids) {
        const Objeto &o = a->objetos.at(id);
        Lector r = a->lector(o);
        if (!esDeNodo(o.clase)) continue;
        if (o.clase == 1) {
            auto n = std::make_unique<Nodo>();
            std::vector<int64_t> v;
            for (int i = r.cuenta(12); i > 0; i--) v.push_back(r.ref().id);
            n->clase = 1; n->id = sigId_++;
            n->capa = r.i32(); n->nombre = r.cadena(); n->etiqueta = r.lee<uint16_t>(); n->activo = r.lee<uint8_t>() != 0;
            if (r.mal) avisos.push_back("nodo mal leido");
            indice[{a, id}] = n.get(); n->molde = molde;
            partes.push_back({n.get(), v});
            (molde ? moldes : nodos).push_back(std::move(n));
            continue;
        }
        std::unique_ptr<Comp> c;
        if (o.clase == 4 || o.clase == 224) {
            auto t = std::make_unique<Sitio>();
            r.ref();
            for (float &v : t->giro) v = r.f();
            for (float &v : t->pos) v = r.f();
            for (float &v : t->esc) v = r.f();
            std::vector<int64_t> v;
            for (int i = r.cuenta(12); i > 0; i--) v.push_back(r.ref().id);
            r.ref();
            if (o.clase == 224) {
                t->rect = true;
                for (auto &w : t->anc) for (float &x : w) x = r.f();
                for (float *w : {t->ancPos, t->delta, t->piv}) { w[0] = r.f(); w[1] = r.f(); }
            }
            if (r.mal || r.p != r.fin) avisos.push_back("posicion mal leida");
            hijos.push_back({t.get(), v});
            c = std::move(t);
        } else if (o.clase == 20) {
            auto k = std::make_unique<Camara>();
            r.ref(); k->enc = r.lee<uint8_t>() != 0; r.alinea();
            k->limpiar = r.i32(); for (float &v : k->fondo) v = r.f();
            r.i32(); r.i32(); r.salta(8 + 8 + 4); r.salta(16);
            r.f(); r.f(); r.f();
            k->orto = r.lee<uint8_t>() != 0; r.alinea();
            k->tamOrto = r.f(); k->profundidad = r.f(); k->mascara = r.lee<uint32_t>(); r.i32(); k->destino = r.ref().id != 0;
            if (r.mal) avisos.push_back("camara mal leida");
            c = std::move(k);
        } else if (o.clase == 212 || o.clase == 96 || o.clase == 199 || o.clase == 331) {
            std::unique_ptr<Pinta> d;
            if (o.clase == 212) d = std::make_unique<Dibujable>(); else if (o.clase == 96) d = std::make_unique<Estela>(); else if (o.clase == 331) d = std::make_unique<Mascara>(); else d = std::make_unique<Pinta>();
            r.ref(); d->enc = r.lee<uint8_t>() != 0;
            r.salta(9); r.alinea(); r.salta(4 + 4 + 4 + 32);
            for (int i = r.cuenta(12), k = 0; k < i; k++) { Ref m = r.ref(); if (!k) d->mat = dynamic_cast<Material *>(cosa(a, m)); }
            r.salta(4 + 36);
            d->capaId = r.i32(); d->capaOrden = r.lee<int16_t>(); d->orden = r.lee<int16_t>();
            if (o.clase == 212) {
                Dibujable *b = (Dibujable *)d.get();
                b->img = imagen(a, r.ref());
                for (float &v : b->color) v = r.f();
                b->flipX = r.lee<uint8_t>() != 0; b->flipY = r.lee<uint8_t>() != 0; r.alinea();
                b->modo = r.i32(); b->tam[0] = r.f(); b->tam[1] = r.f(); r.f(); b->mosaico = r.i32(); r.salta(1); r.alinea(); b->mascara = r.i32();
            } else if (o.clase == 96) {
                Estela *e = (Estela *)d.get();
                e->dura = r.f(); e->ancho = r.f(); leeCurva(r, e->cw); leeGrad(r, e->col); r.salta(16 + 4 + 1); r.alinea(); e->paso = r.f(); r.salta(1); e->emite = r.lee<uint8_t>() != 0;
            } else if (o.clase == 331) {
                Mascara *m = (Mascara *)d.get();
                m->img = imagen(a, r.ref()); r.salta(4 + 8); m->capaA = r.lee<int16_t>(); m->capaB = r.lee<int16_t>(); m->ordenA = r.lee<int16_t>(); m->ordenB = r.lee<int16_t>(); m->rango = r.lee<uint8_t>() != 0;
            }
            if (r.mal) avisos.push_back("dibujo mal leido");
            c = std::move(d);
        } else if (o.clase == 210) {
            auto g = std::make_unique<GrupoOrden>();
            r.ref(); g->enc = r.lee<uint8_t>() != 0; r.alinea(); g->capaId = r.i32(); g->capaOrden = r.lee<int16_t>(); g->orden = r.lee<int16_t>();
            c = std::move(g);
        } else if (o.clase == 198) {
            auto p = std::make_unique<Polvo>(); bool bien;
            p->d = leePolvo(r, bien); p->ritmo = p->d->porSeg.a; p->vel = p->d->vel; p->conColor = p->d->conColor;
            if (!bien) { avisos.push_back("particulas mal leidas"); p->d.reset(); }
            c = std::move(p);
        } else if (o.clase == 50) {
            auto b = std::make_unique<Cuerpo>();
            r.ref(); b->tipo = r.i32(); r.salta(4); b->masa = r.f(); b->freno = r.f(); r.f(); b->grav = r.f();
            const Archivo *e; if (const Objeto *m = busca(a, r.ref(), &e)) if (m->clase == 62) { Lector q = e->lector(*m); q.cadena(); b->roce = q.f(); b->bote = q.f(); }
            if (r.mal || !(b->masa > 0)) { avisos.push_back("cuerpo mal leido"); b->masa = 1; }
            c = std::move(b);
        } else if (o.clase == 61 || o.clase == 65) {
            auto b = std::make_unique<Caja>();
            r.ref();
            if (o.clase == 61) {
                b->enc = r.lee<uint8_t>() != 0; r.alinea(); r.salta(4 + 12); b->gatillo = r.lee<uint8_t>() != 0; r.salta(2); r.alinea(); b->centro[0] = r.f(); b->centro[1] = r.f();
                r.p = r.fin - 12; b->lado[0] = r.f(); b->lado[1] = r.f();
            } else { r.ref(); b->gatillo = r.lee<uint8_t>() != 0; b->enc = r.lee<uint8_t>() != 0; r.alinea(); for (float &v : b->lado) v = r.f(); for (float &v : b->centro) v = r.f(); }
            if (r.mal) avisos.push_back("caja mal leida");
            c = std::move(b);
        } else if (o.clase == 114) {
            auto g = std::make_unique<Guion>();
            if (!r.ref().id) continue;  // datos sueltos, sin GameObject
            g->enc = r.lee<uint8_t>() != 0; r.alinea();
            Ref rs = r.ref();
            const Archivo *as = nullptr;
            const Objeto *os = busca(a, rs, &as);
            if (os && os->clase == 115) {
                Lector q = as->lector(*os);
                q.cadena(); g->turno = q.i32(); q.salta(16); g->nombre = q.cadena(); g->espacio = q.cadena();
            }
            g->de = a; g->datos = o;
            c = std::move(g);
        } else if (o.clase == 223) {
            auto l = std::make_unique<Lienzo>();
            r.ref(); l->enc = r.lee<uint8_t>() != 0; r.alinea();
            l->modo = r.i32(); r.ref(); r.f(); r.salta(2); l->sobre = r.lee<uint8_t>() != 0; r.salta(1);
            r.salta(8); l->canales = r.i32(); l->capaId = r.i32(); l->orden = r.lee<int16_t>();
            l->capaOrden = ordenDeCapa(l->capaId);
            if (r.mal) avisos.push_back("lienzo mal leido");
            c = std::move(l);
        } else if (o.clase == 222) {
            auto p = std::make_unique<Pintor>();
            r.ref(); p->sinTransparentes = r.lee<uint8_t>() != 0;
            c = std::move(p);
        } else if (o.clase == 225) {
            auto g = std::make_unique<Grupo>();
            r.ref(); g->enc = r.lee<uint8_t>() != 0; r.alinea(); g->alfa = r.f();
            g->inter = r.lee<uint8_t>() != 0; g->bloquea = r.lee<uint8_t>() != 0; g->ignora = r.lee<uint8_t>() != 0;
            c = std::move(g);
        } else if (o.clase == 95) {
            auto g = std::make_unique<Animador>();
            r.ref(); g->enc = r.lee<uint8_t>() != 0; r.alinea(); r.ref();
            const Archivo *e = nullptr; Ref k = r.ref();
            const Objeto *ok = busca(a, k, &e);
            if (ok && ok->clase == 221) {  // el mismo control con otras animaciones
                Lector q = e->lector(*ok); q.cadena(); g->c = dynamic_cast<Control *>(cosa(e, q.ref()));
                for (int i = q.cuenta(24); i > 0; i--) { Clip *x = dynamic_cast<Clip *>(cosa(e, q.ref())), *y = dynamic_cast<Clip *>(cosa(e, q.ref())); if (x && y) g->cambio[x] = y; }
            } else g->c = dynamic_cast<Control *>(cosa(a, k));
            r.i32(); g->tiempoReal = r.i32() == 2;
            c = std::move(g);
        } else if (o.clase == 82) {
            auto f = std::make_unique<Fuente>();
            r.ref(); f->enc = r.lee<uint8_t>() != 0; r.alinea();
            Ref gr = r.ref(); const Archivo *e; if (const Objeto *b = busca(a, gr, &e)) { Lector q = e->lector(*b); f->musica = q.cadena() == "Music"; }
            f->clip = cosa(a, r.ref()); r.salta(1); r.alinea(); f->vol = r.f(); r.f(); f->bucle = r.lee<uint8_t>() != 0;
            c = std::move(f);
        } else {  // lo demas existe, pero todavia sin funcion
            if (!r.ref().id) continue;
            c = std::make_unique<Comp>();
        }
        c->clase = o.clase;
        comps[id] = std::move(c);
    }
    for (auto &[n, v] : partes) for (int64_t id : v) {
        auto it = comps.find(id);
        if (it == comps.end() || !it->second) continue;
        Comp *c = it->second.get();
        indice[{a, id}] = c;
        if (c->clase == 4 || c->clase == 224) n->sitio = (Sitio *)c;
        if (c->clase == 114 && !molde) guiones.push_back((Guion *)c);
        pon(n, std::move(it->second));
    }
    for (auto &[t, v] : hijos) for (int64_t id : v) {
        auto it = indice.find({a, id});
        if (it != indice.end()) { ((Sitio *)it->second)->padre = t; t->hijos.push_back((Sitio *)it->second); }
    }
    for (auto &[n, v] : partes) {
        if (!n->sitio) { avisos.push_back("nodo sin posicion: " + n->nombre); auto t = std::make_unique<Sitio>(); t->clase = 4; n->sitio = t.get(); pon(n, std::move(t)); }
    }
    for (auto &[n, v] : partes) if (!n->sitio->padre) { primera(n->sitio); activa(n); }
}

void Mundo::coloca(Sitio *t, Lienzo *l0, float alfa) {
    Nodo *n = t->nodo; const Nodo *pn = t->padre ? t->padre->nodo : nullptr;
    if (!n->visible) return;
    n->grupo = pn ? pn->grupo : nullptr;
    Pintor *pin = nullptr;
    if (n->lleva & 1) for (size_t i = 1; i < n->comps.size(); i++) {
        Comp *c = t->nodo->comps[i].get();
        if (c->rota) continue;
        if (c->clase == 225 && c->enc) { Grupo *g = (Grupo *)c; alfa = g->ignora ? g->alfa : alfa * g->alfa; }
        else if (c->clase == 210 && c->enc) { ((GrupoOrden *)c)->padre = t->nodo->grupo; t->nodo->grupo = (GrupoOrden *)c; }
        else if (c->clase == 222) pin = (Pintor *)c;
        else if (c->clase == 223) { Lienzo *l = (Lienzo *)c; l->lista.clear(); if (!l->enc) return; if (!l0 || l->sobre) l0 = l; }
    }
    if (pin && l0 && !pin->oculto && !pin->m.ind.empty() && alfa * pin->color[3] > 0) l0->lista.push_back({pin, alfa});
    // Casi todo esta quieto: solo se recalcula si se movio el o alguno de los de encima.
    static uint32_t version = 0; const uint32_t vp = pn ? pn->ver : 0; float q[10]; memcpy(q, t->pos, 12); memcpy(q + 3, t->giro, 16); memcpy(q + 7, t->esc, 12);
    if (!n->ver || n->verPadre != vp || memcmp(q, n->ult, sizeof q)) {
        Mat34 l = matrizDe(*t); n->mundo = pn ? por(pn->mundo, l) : l;
        if (!++version) ++version;
        n->ver = version; n->verPadre = vp; memcpy(n->ult, q, sizeof q);
    }
    if (n->lleva & 2) for (auto &c : n->comps) if (c->enc) {
        if (c->clase == 223) { lienzos_.push_back((Lienzo *)c.get()); continue; }
        if (c->clase != 212 && c->clase != 96 && c->clase != 199) continue;
        if (c->clase == 212 && (!((Dibujable *)c.get())->img || ((Dibujable *)c.get())->color[3] <= 0)) continue;
        sueltos_.emplace_back(); Dibujo &d = sueltos_.back(); d.c = c.get(); d.n = 0;
        const GrupoOrden *g[4]; int m = 0;
        for (const GrupoOrden *h = n->grupo; h && m < 4; h = h->padre) g[m++] = h;
        while (m--) d.k[d.n++] = {g[m]->capaOrden, g[m]->orden, g[m]->nodo->mundo.m[11], g[m]};
        const Pinta *p = (Pinta *)c.get(); d.k[d.n++] = {p->capaOrden, p->orden, n->mundo.m[11], p};
    }
    for (Sitio *h : t->hijos) coloca(h, l0, alfa);
}

void Mundo::prepara() {
    camaras.clear(); dibujos.clear(); sueltos_.clear(); lienzos_.clear(); turno_.clear();
    for (auto &n : nodos) if (!n->sitio->padre) coloca(n->sitio, nullptr, 1);
    for (Lienzo *l : lienzos_) if (!l->lista.empty()) { sueltos_.emplace_back(); Dibujo &d = sueltos_.back(); d.c = l; d.n = 1; d.k[0] = {l->capaOrden, l->orden, l->nodo->mundo.m[11], l}; }
    for (Comp *c : deClase(20)) if (c->enc && c->nodo->visible) camaras.push_back((Camara *)c);
    std::sort(camaras.begin(), camaras.end(), [](const Camara *x, const Camara *y) { return x->profundidad < y->profundidad; });
    // Primero por un numero que resume capa, orden y profundidad; solo los empates miran lo demas.
    for (size_t i = 0; i < sueltos_.size(); i++) {
        const Dibujo::N &a = sueltos_[i].k[0]; const float z = a.z + 0.f; uint32_t b; memcpy(&b, &z, 4); b = b >> 31 ? ~b : b | 1u << 31;
        turno_.push_back({(uint64_t)(uint16_t)(a.capa + 32768) << 48 | (uint64_t)(uint16_t)(a.orden + 32768) << 32 | (uint32_t)~b, (int)i});
    }
    std::sort(turno_.begin(), turno_.end(), [&](const std::pair<uint64_t, int> &p, const std::pair<uint64_t, int> &q) {
        if (p.first != q.first) return p.first < q.first;
        const Dibujo &x = sueltos_[p.second], &y = sueltos_[q.second];
        for (int i = 0; i < x.n && i < y.n; i++) {
            const Dibujo::N &a = x.k[i], &b = y.k[i];
            if (a.de == b.de) continue;
            if (a.capa != b.capa) return a.capa < b.capa;
            if (a.orden != b.orden) return a.orden < b.orden;
            if (a.z != b.z) return a.z > b.z;
            bool la = a.de->clase == 223, lb = b.de->clase == 223;
            if (la != lb) return lb;
            int c = a.de->nodo->nombre.compare(b.de->nodo->nombre);
            return c ? c < 0 : a.de->id < b.de->id;
        }
        return x.n < y.n;
    });
    dibujos.reserve(turno_.size()); for (auto &t : turno_) dibujos.push_back(sueltos_[t.second]);
}

void Mundo::barre() {
    if (!sucio) return;
    sucio = false; cambios++;
    for (auto it = escena_.begin(); it != escena_.end();) it = it->second->rota ? escena_.erase(it) : std::next(it);
    for (auto *v : {&guiones, &nuevos}) v->erase(std::remove_if(v->begin(), v->end(), [](Guion *g) { return g->rota; }), v->end());
    for (auto &n : nodos) {
        if (n->rota && n->sitio->padre && !n->sitio->padre->rota) { auto &h = n->sitio->padre->hijos; h.erase(std::remove(h.begin(), h.end(), n->sitio), h.end()); }
        if (!n->rota) n->comps.erase(std::remove_if(n->comps.begin(), n->comps.end(), [](const std::unique_ptr<Comp> &c) { return c->rota; }), n->comps.end());
    }
    nodos.erase(std::remove_if(nodos.begin(), nodos.end(), [](const std::unique_ptr<Nodo> &n) { return n->rota; }), nodos.end());
}
