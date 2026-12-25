#include "unity/polvo.h"

#include <algorithm>
#include <cmath>
#include <cstring>

float CurvaU::valor(float t, float vacia) const {
    if (k.empty()) return vacia;
    if (t <= k.front().t) return k.front().v;
    if (t >= k.back().t) return k.back().v;
    size_t i = 1; while (k[i].t <= t) i++;
    const K &a = k[i - 1], &b = k[i];
    if (std::isinf(a.sal) || std::isinf(b.ent)) return a.v;
    float d = b.t - a.t, u = (t - a.t) / d, u2 = u * u, u3 = u2 * u;
    return (2 * u3 - 3 * u2 + 1) * a.v + (u3 - 2 * u2 + u) * d * a.sal + (u3 - u2) * d * b.ent + (3 * u2 - 2 * u3) * b.v;
}
void GradU::valor(float t, float *o) const {
    o[0] = o[1] = o[2] = o[3] = 1;
    if (!c.empty()) {
        size_t i = 0; while (i < c.size() && c[i].first < t) i++;
        if (!i) for (int j = 0; j < 3; j++) o[j] = c[0].second[j];
        else if (i == c.size()) for (int j = 0; j < 3; j++) o[j] = c.back().second[j];
        else { float u = modo ? 1 : (t - c[i - 1].first) / std::max(1e-6f, c[i].first - c[i - 1].first); for (int j = 0; j < 3; j++) o[j] = c[i - 1].second[j] + (c[i].second[j] - c[i - 1].second[j]) * u; }
    }
    if (!a.empty()) {
        size_t i = 0; while (i < a.size() && a[i].first < t) i++;
        if (!i) o[3] = a[0].second; else if (i == a.size()) o[3] = a.back().second;
        else o[3] = a[i - 1].second + (a[i].second - a[i - 1].second) * (modo ? 1 : (t - a[i - 1].first) / std::max(1e-6f, a[i].first - a[i - 1].first));
    }
}
float Rango::valor(float t, float z) const {
    switch (modo) { case 1: return a * c.valor(t); case 2: { float x = d.valor(t), y = c.valor(t); return a * (x + (y - x) * z); } case 3: return b + (a - b) * z; }
    return a;
}
void RangoColor::valor(float t, float z, float *o) const {
    if (modo == 0) memcpy(o, b, 16);
    else if (modo == 1) g.valor(t, o);
    else if (modo == 2) for (int i = 0; i < 4; i++) o[i] = a[i] + (b[i] - a[i]) * z;
    else if (modo == 3) { float p[4]; g.valor(t, o); h.valor(t, p); for (int i = 0; i < 4; i++) o[i] = p[i] + (o[i] - p[i]) * z; }
    else g.valor(z, o);
}
void leeCurva(Lector &r, CurvaU &c) { c.k.resize(r.cuenta(28)); for (auto &k : c.k) k = r.lee<CurvaU::K>(); r.salta(12); }
void leeGrad(Lector &r, GradU &g) {
    float k[8][4]; uint16_t t[16];
    for (auto &x : k) for (float &y : x) y = r.f();
    for (auto &x : t) x = r.lee<uint16_t>();
    g.modo = r.i32(); int nc = r.lee<uint8_t>(), na = r.lee<uint8_t>(); r.alinea();
    g.c.clear(); g.a.clear();
    for (int i = 0; i < std::min(nc, 8); i++) g.c.push_back({t[i] / 65535.f, {k[i][0], k[i][1], k[i][2]}});
    for (int i = 0; i < std::min(na, 8); i++) g.a.push_back({t[8 + i] / 65535.f, k[i][3]});
}
static void mmc(Lector &r, Rango &x) { x.modo = r.lee<uint16_t>(); r.alinea(); x.a = r.f(); x.b = r.f(); leeCurva(r, x.c); leeCurva(r, x.d); }
static void mmg(Lector &r, RangoColor &x) { x.modo = r.lee<uint16_t>(); r.alinea(); for (float &v : x.a) v = r.f(); for (float &v : x.b) v = r.f(); leeGrad(r, x.g); leeGrad(r, x.h); }
static bool si(Lector &r) { bool b = r.lee<uint8_t>() != 0; r.alinea(); return b; }
static void salta(Lector &r, int n) { static Rango x; while (n--) mmc(r, x); }

// El orden de los campos esta comprobado con los 196 grupos del juego (tools/mira_part.py).
std::shared_ptr<const DatosPolvo> leePolvo(Lector r, bool &bien) {
    auto p = std::make_shared<DatosPolvo>(); DatosPolvo &d = *p;
    r.ref(); d.largo = r.f(); d.vel = r.f(); r.salta(12 + 8 + 4);
    d.bucle = r.lee<uint8_t>(); d.previo = r.lee<uint8_t>(); d.solo = r.lee<uint8_t>(); r.salta(2); r.alinea();
    mmc(r, d.espera); d.mundo = r.i32() == 1; r.ref(); r.salta(8);
    si(r); mmc(r, d.vida); mmc(r, d.rapidez); mmg(r, d.color); mmc(r, d.tam); salta(r, 2); salta(r, 2); mmc(r, d.giroIni); r.f(); d.max = r.i32(); r.salta(12 + 2); r.alinea(); mmc(r, d.grav);
    d.forma = si(r); d.tipo = r.i32(); d.angulo = r.f(); r.f(); r.salta(12); d.grosor = r.f(); d.donut = r.f();
    for (float &v : d.pos) v = r.f();
    float e[3]; for (float &v : e) v = r.f() * 0.008726646f;
    for (float &v : d.esc) v = r.f();
    float sx = std::sin(e[0]), cx = std::cos(e[0]), sy = std::sin(e[1]), cy = std::cos(e[1]), sz = std::sin(e[2]), cz = std::cos(e[2]);
    d.giro[0] = cy * sx * cz + sy * cx * sz; d.giro[1] = sy * cx * cz - cy * sx * sz; d.giro[2] = cy * cx * sz - sy * sx * cz; d.giro[3] = cy * cx * cz + sy * sx * sz;
    r.salta(12 + 8); salta(r, 1); r.salta(60 + 3); r.alinea(); r.salta(12 + 12 + 3); r.alinea(); r.salta(12);
    d.radio = r.f(); r.salta(8); salta(r, 1); d.arco = r.f(); r.salta(8); salta(r, 1);
    bool em = si(r); mmc(r, d.porSeg); salta(r, 1); r.i32();
    d.golpes.resize(r.cuenta(60)); for (auto &g : d.golpes) { g.t = r.f(); mmc(r, g.n); g.veces = r.i32(); g.cada = r.f(); r.f(); }
    if (!em) { d.porSeg = Rango(); d.golpes.clear(); }
    d.conTam = si(r); mmc(r, d.tamVida); salta(r, 2); si(r);
    si(r); salta(r, 3); si(r);
    d.conColor = si(r); mmg(r, d.colorVida);
    si(r); r.salta(12); salta(r, 2); r.salta(8 + 16 + 4 + 4 + 4); { int n = r.cuenta(12); r.salta((size_t)n * 12); } r.salta(8);
    d.conVel = si(r); for (auto &v : d.v) mmc(r, v); salta(r, 7); mmc(r, d.modVel); d.velMundo = si(r);
    si(r); r.i32(); salta(r, 1); si(r); salta(r, 1); r.salta(8);
    si(r); salta(r, 3); r.salta(2); r.alinea();
    si(r); salta(r, 1); r.salta(8); { int n = r.cuenta(12); r.salta((size_t)n * 12); }
    si(r); salta(r, 4); r.salta(4 + 4); salta(r, 1);
    d.conRuido = si(r); mmc(r, d.ruido); salta(r, 2); si(r); d.ruidoFrec = r.f(); si(r); r.salta(16); mmc(r, d.ruidoRit);
    bien = !r.mal && d.max >= 0 && d.max <= 100000 && d.ruidoFrec >= 0 && d.ruidoFrec < 100;
    return p;
}

static float grano(int x, int y, int s) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 2147483647u; h = (h ^ h >> 13) * 1274126177u; return ((h ^ h >> 16) & 0xffff) / 32767.5f - 1; }
static float nube(float x, float y, int s) {  // ruido suave de -1 a 1
    float fx = std::floor(x), fy = std::floor(y), u = x - fx, v = y - fy; int i = (int)fx, j = (int)fy;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    float a = grano(i, j, s) + (grano(i + 1, j, s) - grano(i, j, s)) * u, b = grano(i, j + 1, s) + (grano(i + 1, j + 1, s) - grano(i, j + 1, s)) * u;
    return a + (b - a) * v;
}
static void gira(const float *q, float *v) {
    float x = q[0], y = q[1], z = q[2], w = q[3], a = v[0], b = v[1], c = v[2];
    float tx = 2 * (y * c - z * b), ty = 2 * (z * a - x * c), tz = 2 * (x * b - y * a);
    v[0] = a + w * tx + y * tz - z * ty; v[1] = b + w * ty + z * tx - x * tz; v[2] = c + w * tz + x * ty - y * tx;
}
void Polvo::avanza(float dt, const Mat34 &w) {
    const DatosPolvo &x = *d;
    dt *= vel;
    auto nace = [&](float edad) {
        if ((int)m.size() >= x.max) return;
        Mota q; float dir[3] = {0, 0, 1}, u = t / std::max(0.01f, x.largo);
        q.p[0] = q.p[1] = q.p[2] = 0;
        if (x.forma) {
            if (x.tipo == 18 || x.tipo == 5) { q.p[0] = azar() - .5f; q.p[1] = azar() - .5f; q.p[2] = x.tipo == 5 ? azar() - .5f : 0; }
            else if (x.tipo == 12) { q.p[0] = (azar() * 2 - 1) * x.radio; dir[1] = 1; dir[2] = 0; }
            else if (x.tipo == 10) { float a = azar() * x.arco * 0.017453293f, r0 = 1 - x.grosor, r = std::sqrt(r0 * r0 + (1 - r0 * r0) * azar()) * x.radio; dir[0] = std::cos(a); dir[1] = std::sin(a); dir[2] = 0; q.p[0] = dir[0] * r; q.p[1] = dir[1] * r; }
            for (int i = 0; i < 3; i++) q.p[i] *= x.esc[i];
            gira(x.giro, q.p); gira(x.giro, dir);
            for (int i = 0; i < 3; i++) q.p[i] += x.pos[i];
        }
        float s = x.rapidez.valor(u, azar());
        for (int i = 0; i < 3; i++) q.v[i] = dir[i] * s;
        q.vida = std::max(0.001f, x.vida.valor(u, azar())); q.edad = edad; q.tam = x.tam.valor(u, azar()); q.giro = x.giroIni.valor(u, azar());
        x.color.valor(u, azar(), q.col); q.az = azar();
        if (x.mundo) {
            float p[3] = {q.p[0], q.p[1], q.p[2]}, v[3] = {q.v[0], q.v[1], q.v[2]};
            for (int i = 0; i < 3; i++) { q.p[i] = w.m[i * 4] * p[0] + w.m[i * 4 + 1] * p[1] + w.m[i * 4 + 2] * p[2] + w.m[i * 4 + 3]; q.v[i] = w.m[i * 4] * v[0] + w.m[i * 4 + 1] * v[1] + w.m[i * 4 + 2] * v[2]; }
        }
        m.push_back(q);
    };
    auto tiempo = [&](float dt) {
        reloj += dt;
        float a = t;
        t += dt;
        bool fin = !x.bucle && a >= x.largo;
        if (emite && !fin) {
            for (resto += dt * (x.porSeg.modo ? x.porSeg.valor(a / std::max(0.01f, x.largo), azar()) : ritmo); resto >= 1; resto--) nace(0);
            for (auto &g : x.golpes) for (int k = 0; k < std::max(1, g.veces); k++) { float s = g.t + k * g.cada; if (s >= a && s < t) for (int n = (int)std::lround(g.n.valor(0, azar())); n > 0; n--) nace(0); }
        }
        if (x.bucle && t >= x.largo) t -= x.largo;
        for (size_t i = 0; i < m.size();) {
            Mota &q = m[i];
            q.edad += dt;
            if (q.edad >= q.vida) { q = m.back(); m.pop_back(); continue; }
            float u = q.edad / q.vida, v[3] = {q.v[0], q.v[1] -= 9.81f * x.grav.valor(u, q.az) * dt, q.v[2]};
            if (x.conVel) { float k = x.modVel.valor(u, q.az); for (int j = 0; j < 3; j++) v[j] = (v[j] + x.v[j].valor(u, q.az)) * k; }
            if (x.conRuido) { float s = x.ruido.valor(u, q.az), f = x.ruidoFrec, r = reloj * x.ruidoRit.valor(0, 0); v[0] += s * nube(q.p[0] * f + q.az * 7, q.p[1] * f + r, 1); v[1] += s * nube(q.p[0] * f + r, q.p[1] * f + q.az * 7, 2); }
            for (int j = 0; j < 3; j++) q.p[j] += v[j] * dt;
            i++;
        }
    };
    if (!viva) {
        viva = true; t = resto = 0; m.clear();
        if (!az) az = (uint32_t)id * 2654435761u + 12345;
        if (!x.solo) emite = false;
        if (x.previo && x.bucle) for (float s = std::min(20.f, std::max(x.largo, x.vida.valor(0, 1))); s > 0; s -= 0.1f) tiempo(0.1f);
    }
    tiempo(dt);
}
void Estela::avanza(float dt, float x, float y) {
    for (auto &p : v) p.t += dt;
    while (!v.empty() && v.front().t > dura) v.erase(v.begin());
    if (!emite) return;
    if (v.empty() || std::hypot(v.back().x - x, v.back().y - y) >= paso) v.push_back({x, y, 0});
}
