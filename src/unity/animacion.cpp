#include "unity/animacion.h"

#include <algorithm>
#include <cmath>
#include <cstring>

uint32_t crc32(const std::string &s, uint32_t c) {
    static uint32_t t[256];
    if (!t[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t k = i; for (int j = 0; j < 8; j++) k = k & 1 ? 0xEDB88320u ^ k >> 1 : k >> 1; t[i] = k; }
    c = ~c;
    for (unsigned char x : s) c = t[(c ^ x) & 255] ^ c >> 8;
    return ~c;
}
float Clip::valor(int i, float t) const {
    const auto &v = curvas[i];
    if (v.empty()) return 0;
    size_t a = 0, b = v.size();
    while (b - a > 1) { size_t m = (a + b) / 2; if (v[m].t <= t) a = m; else b = m; }
    const Tramo &k = v[a];
    float d = std::isinf(k.t) ? 0 : std::max(0.f, t - k.t);
    return ((k.c[0] * d + k.c[1]) * d + k.c[2]) * d + k.c[3];
}
static void nada(Lector &r, size_t tam) { r.salta((size_t)r.cuenta(tam) * tam); }
static void mano(Lector &r) { r.salta(40); nada(r, 4); r.salta(16); }

std::unique_ptr<Cosa> leeClip(Mundo &w, const Archivo *a, Lector r) {
    auto c = std::make_unique<Clip>();
    c->clase = 74; c->nombre = r.cadena(); r.salta(3); r.alinea();
    for (int i = 0; i < 7; i++) if (r.cuenta(1)) { w.avisos.push_back("animacion de otro tipo: " + c->nombre); return c; }  // curvas del formato antiguo: el juego no trae
    r.salta(4 + 4 + 24 + 4); r.salta(68);
    nada(r, 64); mano(r); mano(r); nada(r, 4); nada(r, 12); r.salta(160 + 12);
    std::vector<uint32_t> d(r.cuenta(4)); for (auto &x : d) x = r.lee<uint32_t>();
    int ns = r.i32(); r.i32(); int nd = r.i32(); r.salta(8);
    int m = r.cuenta(4); r.salta(m * 4);
    if (nd || m || ns < 0 || ns > 4096) { w.avisos.push_back("animacion densa sin soporte: " + c->nombre); return c; }
    std::vector<float> cte(r.cuenta(4)); for (float &x : cte) x = r.f();
    float t0 = r.f(); c->dura = r.f() - t0; r.salta(16); nada(r, 4); nada(r, 8); nada(r, 4);
    uint8_t b[11]; for (auto &x : b) x = r.lee<uint8_t>();
    r.alinea(); c->bucle = b[1];
    c->curvas.resize(ns + cte.size());
    for (size_t p = 0; p + 2 <= d.size();) {
        float t; memcpy(&t, &d[p], 4); uint32_t n = d[p + 1]; p += 2;
        for (; n > 0 && p + 5 <= d.size(); n--, p += 5) if (d[p] < (uint32_t)ns) { Tramo k; k.t = t; memcpy(k.c, &d[p + 1], 16); c->curvas[d[p]].push_back(k); }
    }
    for (size_t i = 0; i < cte.size(); i++) c->curvas[ns + i].push_back({0, {0, 0, 0, cte[i]}});
    int ini = 0;
    for (int i = r.cuenta(26); i > 0; i--) {
        Enlace e; e.ruta = r.lee<uint32_t>(); e.prop = r.lee<uint32_t>(); Ref g = r.ref(); e.clase = r.i32(); e.tipo = r.lee<uint8_t>(); e.imagen = r.lee<uint8_t>() != 0; r.alinea();
        e.ini = ini; e.n = e.clase == 4 ? e.prop == 2 ? 4 : 3 : 1; ini += e.n;
        if (e.clase == 114) e.guion = w.nombreGuion(a, g);
        c->enlaces.push_back(e);
    }
    for (int i = r.cuenta(12); i > 0; i--) c->imagenes.push_back(dynamic_cast<Imagen *>(w.cosa(a, r.ref())));
    r.salta(2); r.alinea();
    for (int i = r.cuenta(20); i > 0; i--) { Suceso s; s.t = r.f(); s.nombre = r.cadena(); s.texto = r.cadena(); r.ref(); s.dec = r.f(); s.ent = r.i32(); r.i32(); c->sucesos.push_back(s); }
    if (r.mal || r.p != r.fin || ini != (int)c->curvas.size()) w.avisos.push_back("animacion mal leida: " + c->nombre);
    return c;
}

static std::vector<Cond> condiciones(Lector &r, std::vector<uint32_t> &ids) {
    std::vector<Cond> v(r.cuenta(16));
    for (auto &c : v) { c.modo = r.i32(); c.par = (int)ids.size(); ids.push_back(r.lee<uint32_t>()); c.umbral = r.f(); r.f(); }
    return v;
}
static Paso paso(Lector &r, std::vector<uint32_t> &ids) {
    Paso p; p.cond = condiciones(r, ids); p.dest = r.lee<uint32_t>(); r.salta(12); p.dura = r.f(); p.desf = r.f(); p.sal = r.f();
    p.tieneSal = r.lee<uint8_t>(); p.fija = r.lee<uint8_t>(); r.alinea(); r.i32(); r.salta(1); p.aSi = r.lee<uint8_t>(); r.alinea();
    return p;
}
std::unique_ptr<Cosa> leeControl(Mundo &w, const Archivo *a, Lector r) {
    auto c = std::make_unique<Control>();
    c->clase = 91; c->nombre = r.cadena(); r.i32();
    std::vector<uint32_t> ids; std::vector<int> clips, vel;
    std::vector<uint32_t> idVel;
    int capas = r.cuenta(16);
    for (int i = 0; i < capas; i++) { r.salta(20); nada(r, 8); r.salta(12 + 2); r.alinea(); }
    int maq = r.cuenta(16);
    for (int q = 0; q < maq; q++) {
        for (int i = r.cuenta(40); i > 0; i--) {
            Estado e{}; int clip = -1;
            for (int j = r.cuenta(40); j > 0; j--) e.pasos.push_back(paso(r, ids));
            nada(r, 4);
            for (int j = r.cuenta(4); j > 0; j--) for (int k = r.cuenta(40); k > 0; k--) {  // arboles de mezcla: el juego solo usa hojas sueltas
                r.salta(12); nada(r, 4); nada(r, 4); nada(r, 8); nada(r, 4); nada(r, 8); nada(r, 4);
                for (int z = r.cuenta(4); z > 0; z--) nada(r, 4);
                nada(r, 4); r.salta(1); r.alinea();
                clip = r.i32(); r.salta(8 + 1); r.alinea();
            }
            e.nombre = r.lee<uint32_t>(); r.i32(); e.ruta = r.lee<uint32_t>(); r.i32(); idVel.push_back(r.lee<uint32_t>()); r.salta(12);
            e.vel = r.f(); r.f(); r.salta(4);
            clips.push_back(clip);
            if (!q) c->estados.push_back(std::move(e)); else { idVel.pop_back(); clips.pop_back(); }
        }
        std::vector<Paso> t; for (int j = r.cuenta(40); j > 0; j--) t.push_back(paso(r, ids));
        std::vector<std::vector<Paso>> s;
        for (int j = r.cuenta(8); j > 0; j--) {
            std::vector<Paso> v;
            for (int k = r.cuenta(8); k > 0; k--) { Paso p{}; p.dest = r.lee<uint32_t>(); p.cond = condiciones(r, ids); v.push_back(p); }
            r.salta(5); r.alinea(); s.push_back(v);
        }
        int ini = r.i32(); r.i32();
        if (!q) { c->todos = std::move(t); c->selectores = std::move(s); c->inicial = ini; }
    }
    std::vector<std::pair<int, int>> val;
    for (int i = r.cuenta(12); i > 0; i--) { Control::Par p; p.id = r.lee<uint32_t>(); p.tipo = r.i32(); p.valor = 0; c->pars.push_back(p); val.push_back({p.tipo, r.i32()}); }
    nada(r, 12); nada(r, 16); nada(r, 12);
    std::vector<float> f(r.cuenta(4)); for (float &x : f) x = r.f();
    std::vector<int32_t> n(r.cuenta(4)); for (auto &x : n) x = r.i32();
    std::vector<uint8_t> s(r.cuenta(1)); for (auto &x : s) x = r.lee<uint8_t>();
    r.alinea();
    for (size_t i = 0; i < val.size(); i++) { size_t j = val[i].second; c->pars[i].valor = val[i].first == 1 ? j < f.size() ? f[j] : 0 : val[i].first == 3 ? j < n.size() ? (float)n[j] : 0 : j < s.size() ? s[j] : 0; }
    auto pon = [&](std::vector<Paso> &v) { for (auto &p : v) for (auto &k : p.cond) k.par = c->par(ids[k.par]); };
    for (auto &e : c->estados) pon(e.pasos);
    pon(c->todos); for (auto &x : c->selectores) pon(x);
    for (int i = r.cuenta(8); i > 0; i--) { r.i32(); r.cadena(); }
    std::vector<Clip *> cl; for (int i = r.cuenta(12); i > 0; i--) cl.push_back(dynamic_cast<Clip *>(w.cosa(a, r.ref())));
    struct Rango { uint32_t id; int ini, n; }; std::vector<Rango> ra;
    for (int i = r.cuenta(16); i > 0; i--) { Rango x; x.id = r.lee<uint32_t>(); r.i32(); x.ini = r.i32(); x.n = r.i32(); ra.push_back(x); }
    std::vector<uint32_t> ix(r.cuenta(4)); for (auto &x : ix) x = r.lee<uint32_t>();
    std::vector<Cosa *> gu; for (int i = r.cuenta(12); i > 0; i--) gu.push_back(w.cosa(a, r.ref()));
    r.salta(1); r.alinea();
    for (size_t i = 0; i < c->estados.size(); i++) {
        Estado &e = c->estados[i];
        e.clip = clips[i] >= 0 && clips[i] < (int)cl.size() ? cl[clips[i]] : nullptr;
        e.parVel = idVel[i] ? c->par(idVel[i]) : -1;
        for (auto &x : ra) if (x.id == e.ruta) for (int j = x.ini; j < x.ini + x.n && j < (int)ix.size(); j++) if (ix[j] < gu.size() && gu[ix[j]]) e.guiones.push_back(gu[ix[j]]);
    }
    if (r.mal || r.p != r.fin || capas != 1) w.avisos.push_back("maquina de estados mal leida: " + c->nombre);
    return c;
}
