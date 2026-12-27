#include "dibujo/cuadro.h"
#include "mods/mods.h"

#include <algorithm>
#include <cmath>
#include <cstring>

static Punto mezcla(const Punto &a, const Punto &b, float k) { Punto r; const float *x = &a.x, *y = &b.x; float *z = &r.x; for (int i = 0; i < 10; i++) z[i] = x[i] + (y[i] - x[i]) * k; return r; }
int recorta(const Punto *t, const float *q, Punto *sal) {
    Punto a[10], b[10]; int n = 3; std::copy(t, t + 3, a);
    for (int l = 0; l < 4 && n; l++) {
        auto d = [&](const Punto &p) { return l == 0 ? p.x - q[0] : l == 1 ? p.y - q[1] : l == 2 ? q[2] - p.x : q[3] - p.y; };
        int m = 0;
        for (int i = 0; i < n; i++) {
            const Punto &x = a[i], &y = a[(i + 1) % n]; float dx = d(x), dy = d(y);
            if (dx >= 0) b[m++] = x;
            if ((dx > 0 && dy < 0) || (dx < 0 && dy > 0)) b[m++] = mezcla(x, y, dx / (dx - dy));
        }
        std::copy(b, b + m, a); n = m;
    }
    int k = 0;
    for (int i = 1; i + 1 < n; i++) { sal[k++] = a[0]; sal[k++] = a[i]; sal[k++] = a[i + 1]; }
    return k;
}
// Lo mismo para un cuadro recto de 6 puntos (0,1,2,0,2,3): sigue siendo un cuadro. Devuelve 6 o 0.
static bool esCuadro(const Punto *p) {
    return p[0].y == p[1].y && p[1].x == p[2].x && p[5].x == p[0].x && p[5].y == p[2].y && !memcmp(&p[0], &p[3], 16) && !memcmp(&p[2], &p[4], 16) && !memcmp(p[0].c, p[1].c, 16) && !memcmp(p[0].c, p[2].c, 16) && !memcmp(p[0].c, p[5].c, 16);
}
static int recortaCuadro(const Punto *p, const float *lim, Punto *sal) {
    const float x0 = p[0].x, x1 = p[1].x, y0 = p[0].y, y1 = p[2].y;
    const float a = std::max(std::min(x0, x1), lim[0]), b = std::min(std::max(x0, x1), lim[2]), c = std::max(std::min(y0, y1), lim[1]), d = std::min(std::max(y0, y1), lim[3]);
    if (!(a < b && c < d)) return 0;
    const float X[2] = {x0 < x1 ? a : b, x0 < x1 ? b : a}, Y[2] = {y0 < y1 ? c : d, y0 < y1 ? d : c}; Punto q[4];
    for (int i = 0; i < 4; i++) {
        const int h = i == 1 || i == 2, k = i >= 2; const float m = X[h] == x0 ? 0 : X[h] == x1 ? 1 : (X[h] - x0) / (x1 - x0), n = Y[k] == y0 ? 0 : Y[k] == y1 ? 1 : (Y[k] - y0) / (y1 - y0);
        const Punto &A = p[0], &B = p[1], &C = p[2]; q[i] = A; q[i].x = X[h]; q[i].y = Y[k];
        q[i].u = m == 1 ? B.u : A.u + (B.u - A.u) * m; q[i].v = n == 1 ? C.v : B.v + (C.v - B.v) * n; q[i].lx = m == 1 ? B.lx : A.lx + (B.lx - A.lx) * m; q[i].ly = n == 1 ? C.ly : B.ly + (C.ly - B.ly) * n;
    }
    sal[0] = sal[3] = q[0]; sal[1] = q[1]; sal[2] = sal[4] = q[2]; sal[5] = q[3];
    return 6;
}
// Algo opaco va a tapar el rectangulo r (o todo lo de una mascara): lo ya puesto debajo no hace falta pintarlo.
void Pintura::quitaTapado(Lamina &l, const float *r, int forma) {
    size_t h = 0;
    for (size_t i = 0; i < l.t.size(); i++) {
        Tanda t = l.t[i];
        if (forma >= 0 && t.forma == forma) continue;
        bool toca = false; const float inf = 1e9f;
        const bool cuadros = t.n % 6 == 0;
        auto mira = [&](int j, int n, bool &c) {  // 0 nada, 1 se quita, 2 se recorta
            const Punto *p = &l.p[t.ini + j]; float a = inf, b = -inf, e = inf, f = -inf;
            for (int k = 0; k < n; k++) { a = std::min(a, p[k].x); b = std::max(b, p[k].x); e = std::min(e, p[k].y); f = std::max(f, p[k].y); }
            if (a >= r[0] && b <= r[2] && e >= r[1] && f <= r[3]) return 1;
            const float an = std::min(b, r[2]) - std::max(a, r[0]), al = std::min(f, r[3]) - std::max(e, r[1]);
            c = n == 6 && an > 0 && al > 0 && an * al > 1500 && esCuadro(p); return c ? 2 : 0;
        };
        const int paso = cuadros ? 6 : 3; bool c;
        if (r[2] > r[0]) for (int j = 0; j < t.n && !toca; j += paso) toca = mira(j, paso, c) != 0;
        if (toca) {
            tri_.clear();
            const float lados[4][4] = {{-inf, -inf, inf, r[1]}, {-inf, r[3], inf, inf}, {-inf, r[1], r[0], r[3]}, {r[2], r[1], inf, r[3]}};
            for (int j = 0; j < t.n; j += paso) {
                const int q = mira(j, paso, c); const Punto *p = &l.p[t.ini + j]; Punto o[6];
                if (q == 0) tri_.insert(tri_.end(), p, p + paso);
                else if (q == 2) for (auto &z : lados) tri_.insert(tri_.end(), o, o + recortaCuadro(p, z, o));
            }
            if (tri_.empty()) continue;
            t.ini = (int)l.p.size(); t.n = (int)tri_.size(); l.p.insert(l.p.end(), tri_.begin(), tri_.end());
        }
        l.t[h++] = t;
    }
    l.t.resize(h);
}
void Pintura::pon(Lamina &l, const Textura *tex, const Punto *p, int n, const Material *cambio, int forma, bool suma) {
    float a = 1e9f, b = -1e9f, c = 1e9f, d = -1e9f, w = &l == &baja ? kJuegoA : &l == &luces ? kLuzA : kAncho, h = &l == &baja ? kJuegoB : &l == &luces ? kLuzB : kAlto;
    for (int i = 0; i < n; i++) { a = std::min(a, p[i].x); b = std::max(b, p[i].x); c = std::min(c, p[i].y); d = std::max(d, p[i].y); }
    if (!n || b <= 0 || a >= w || d <= 0 || c >= h) return;
    if (l.t.empty() || l.t.back().tex != tex || l.t.back().cambio != cambio || l.t.back().forma != forma || l.t.back().suma != suma || l.t.back().ini + l.t.back().n != (int)l.p.size()) l.t.push_back({tex, cambio, forma, (int)l.p.size(), 0, suma});
    l.p.insert(l.p.end(), p, p + n); l.t.back().n += n;
}

// ---- luces ----
const Textura *Pintura::radial(Mundo &w, float dentro, float caida) {  // circulo que se apaga del radio interior al exterior
    auto &r = radiales_[{(int)std::lround(dentro * 100), (int)std::lround(caida * 100)}];
    if (r) return r;
    auto t = std::make_unique<Textura>(); t->clase = 28; t->ancho = t->alto = 64; t->formato = 4; t->filtro = 1; t->nombre = "luz redonda"; t->propios.resize(64 * 64 * 4);
    float base = (caida * 128 + 32) / 192, expo = std::log(1 - base) / std::log(base);
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        float d = std::hypot(x - 31.5f, y - 31.5f) / 31.f, k = std::clamp((1 - d) / std::max(1e-4f, 1 - dentro), 0.f, 1.f);
        uint8_t *q = &t->propios[(y * 64 + x) * 4]; q[0] = q[1] = q[2] = 255; q[3] = (uint8_t)std::lround(std::pow(k, expo) * 255);
    }
    return r = w.anade(std::move(t));
}
// Poligono cortado en triangulos (orejas) y un borde que se desvanece hacia fuera.
static void mallaDe(const std::vector<float> &r, float borde, std::vector<float> &p, std::vector<int> &t, int &dentro) {
    int n = (int)r.size() / 2; p.clear(); t.clear(); dentro = 0;
    if (n < 3) return;
    float s = 0; for (int i = 0, j = n - 1; i < n; j = i++) s += r[j * 2] * r[i * 2 + 1] - r[i * 2] * r[j * 2 + 1];
    std::vector<int> v(n); for (int i = 0; i < n; i++) v[i] = s > 0 ? i : n - 1 - i;
    p = r;
    auto cr = [&](int a, int b, int c) { return (r[b * 2] - r[a * 2]) * (r[c * 2 + 1] - r[a * 2 + 1]) - (r[c * 2] - r[a * 2]) * (r[b * 2 + 1] - r[a * 2 + 1]); };
    std::vector<int> q = v;
    for (int vueltas = 0; q.size() > 3 && vueltas < 4096;) {
        bool hecho = false;
        for (size_t i = 0; i < q.size() && !hecho; i++) {
            int a = q[(i + q.size() - 1) % q.size()], b = q[i], c = q[(i + 1) % q.size()];
            if (cr(a, b, c) <= 0) continue;
            bool libre = true;
            for (int k : q) if (k != a && k != b && k != c && cr(a, b, k) >= 0 && cr(b, c, k) >= 0 && cr(c, a, k) >= 0) { libre = false; break; }
            if (libre) { t.insert(t.end(), {a, b, c}); q.erase(q.begin() + i); hecho = true; }
            vueltas++;
        }
        if (!hecho) q.erase(q.begin());
    }
    if (q.size() == 3) t.insert(t.end(), {q[0], q[1], q[2]});
    dentro = (int)t.size();
    if (borde <= 0) return;
    for (int i = 0; i < n; i++) {
        int a = v[(i + n - 1) % n], b = v[i], c = v[(i + 1) % n];
        float x1 = r[b * 2 + 1] - r[a * 2 + 1], y1 = r[a * 2] - r[b * 2], x2 = r[c * 2 + 1] - r[b * 2 + 1], y2 = r[b * 2] - r[c * 2];
        float l1 = std::hypot(x1, y1), l2 = std::hypot(x2, y2); if (l1 > 0) x1 /= l1, y1 /= l1; if (l2 > 0) x2 /= l2, y2 /= l2;
        float mx = x1 + x2, my = y1 + y2, d = std::max(0.25f, (mx * mx + my * my) / 2);
        p.push_back(r[b * 2] + mx / d * borde); p.push_back(r[b * 2 + 1] + my / d * borde);
    }
    for (int i = 0; i < n; i++) { int j = (i + 1) % n; t.insert(t.end(), {v[i], n + i, v[j], v[j], n + i, n + j}); }
}
void Pintura::ponLuz(const Vista &v, const Luz &z, Lamina &sal, const float *k, float alfa, int ox, int oy, float dx, float dy, const float *lim) {
    const float *m = z.nodo->mundo.m;
    auto P = [&](float x, float y, float u, float w, float a) {
        Punto q{ox + ((m[0] * x + m[1] * y + m[3] - v.cx) * v.esc + v.w / 2) * dx, oy + (v.h / 2 - (m[4] * x + m[5] * y + m[7] - v.cy) * v.esc) * dy, u, w, 0, 0, {k[0], k[1], k[2], a * alfa}};
        q.lx = 1 - 2.f / kLuzA; q.ly = 1 - 2.f / kLuzB;
        return q;
    };
    Punto t[6], c[21];
    auto manda = [&](const Textura *x, int n) { for (int i = 0; i < n; i += 3) pon(sal, x, c, recorta(t + i, lim, c), nullptr, -1, true); };
    if (z.tipo == 4) {  // en todo el cuadro
        t[0] = t[3] = P(0, 0, .5f, .5f, 1); t[0].x = t[3].x = lim[0]; t[0].y = t[3].y = lim[1];
        t[2] = t[4] = t[0]; t[2].x = t[4].x = lim[2]; t[2].y = t[4].y = lim[3];
        t[1] = t[0]; t[1].x = lim[2]; t[5] = t[0]; t[5].y = lim[3];
        manda(blancaL_, 6);
    } else if (z.tipo == 3) {
        const float f = z.fuera; const Textura *x = z.img ? z.img->tex : nullptr;
        if (!x) x = radialL_(z.fuera > 0 ? z.dentro / z.fuera : 0, z.caida);
        t[0] = t[3] = P(-f, -f, 0, 0, 1); t[1] = P(f, -f, 1, 0, 1); t[2] = t[4] = P(f, f, 1, 1, 1); t[5] = P(-f, f, 0, 1, 1);
        manda(x, 6);
    } else if (z.tipo == 2 && z.img) {
        const Imagen &s = *z.img; float x0 = (s.tdesp[0] - s.pivote[0] * s.rect[2]) / s.ppu, y0 = (s.tdesp[1] - s.pivote[1] * s.rect[3]) / s.ppu, x1 = x0 + s.trect[2] / s.ppu, y1 = y0 + s.trect[3] / s.ppu;
        float tw = (float)s.tex->ancho, th = (float)s.tex->alto, u0 = s.trect[0] / tw, u1 = (s.trect[0] + s.trect[2]) / tw, v0 = s.trect[1] / th, v1 = (s.trect[1] + s.trect[3]) / th;
        t[0] = t[3] = P(x0, y0, u0, v0, 1); t[1] = P(x1, y0, u1, v0, 1); t[2] = t[4] = P(x1, y1, u1, v1, 1); t[5] = P(x0, y1, u0, v1, 1);
        manda(s.tex, 6);
    } else if (z.tipo <= 1 && z.ruta) {
        auto &g = mallas_[z.id];
        if (g.first != *z.ruta) { g.first = *z.ruta; mallaDe(g.first, z.borde, g.second.p, g.second.t, g.second.n); }
        const Malla2 &h = g.second; int n = (int)g.first.size() / 2;
        for (size_t i = 0; i + 2 < h.t.size(); i += 3) {
            for (int j = 0; j < 3; j++) { int q = h.t[i + j]; t[j] = P(h.p[q * 2], h.p[q * 2 + 1], .5f, .5f, q < n ? 1 : 0); }
            manda(blancaL_, 3);
        }
    }
}
static bool alcanza(const Luz &z, float cx, float cy, float ax, float ay) {
    if (z.tipo == 4) return true;
    const float *m = z.nodo->mundo.m; float r = 0, x = m[3], y = m[7], e = std::max(std::hypot(m[0], m[4]), std::hypot(m[1], m[5]));
    if (z.tipo == 3) r = z.fuera * e;
    else if (z.tipo == 2 && z.img) r = std::hypot(z.img->rect[2], z.img->rect[3]) / z.img->ppu * e;
    else if (z.ruta && !z.ruta->empty()) {
        const auto &p = *z.ruta; float a = 1e9f, b = -1e9f, c = 1e9f, d = -1e9f;
        for (size_t i = 0; i + 1 < p.size(); i += 2) { a = std::min(a, p[i]); b = std::max(b, p[i]); c = std::min(c, p[i + 1]); d = std::max(d, p[i + 1]); }
        float lx = (a + b) / 2, ly = (c + d) / 2; x += m[0] * lx + m[1] * ly; y += m[4] * lx + m[5] * ly; r = (std::hypot(b - a, d - c) / 2 + z.borde) * e;
    }
    return x + r > cx - ax && x - r < cx + ax && y + r > cy - ay && y - r < cy + ay;
}
// Prepara la luz que toca a una capa. Capas con las mismas luces comparten cuadro; sin luces se ve tal cual, como en Unity.
void Pintura::cuadroLuz(Mundo &w, const Vista &v, int capa, const Pinta &r) {
    if (capa == capaLuz_) return;
    capaLuz_ = capa;
    (void)w; (void)r;
    std::vector<int> f{&*v.l == &baja ? 0 : 1};
    for (int i : visibles_) if (std::find(luz[i].capas.begin(), luz[i].capas.end(), capa) != luz[i].capas.end()) f.push_back(i);
    conLuz_ = f.size() > 1;
    if (!conLuz_) return;
    size_t k = std::find(firmas_.begin(), firmas_.end(), f) - firmas_.begin();
    float dx = kLuzX / v.w, dy = kLuzY / v.h;
    if (k == firmas_.size()) {
        if (k >= 11) k = 10;
        else {
            firmas_.push_back(f);
            int ox = (int)(k % 4) * 256, oy = (int)(k / 4) * 170; const float lim[4] = {ox - 1.f, oy - 1.f, ox + kLuzX + 1.f, oy + kLuzY + 1.f};
            for (size_t i = 1; i < f.size(); i++) { const Luz &z = luz[f[i]]; float c[3]; for (int j = 0; j < 3; j++) c[j] = z.col[j] * z.fuerza / kLuzMax; ponLuz(v, z, luces, c, 1, ox, oy, dx, dy, lim); }
        }
    }
    luzX_ = (float)(k % 4) * 256; luzY_ = (float)(k / 4) * 170; luzE_ = dx; luzF_ = dy;
}

// ---- imagenes ----
static const Material *cambioDe(const Material *m) { static const int k = propiedad("_Original_0"); return m && m->sombra.compare(0, 12, "Shader Graph") == 0 && m->col.count(k) ? m : nullptr; }
bool Pintura::opaca(const Textura &t) {
    if (t.opaca < 0) { std::vector<uint8_t> px; bool si = mundo_->pixeles(t, px); for (size_t i = 3; si && i < px.size(); i += 4) si = px[i] == 255; t.opaca = si; }
    return t.opaca == 1;
}
// Donde cae cada mascara en esta lamina: se hace una vez por camara.
void Pintura::colocaMascaras(const Vista &v) {
    tapas_.clear();
    for (const Mascara *k : masc_) {
        const Imagen &i = *k->img; const float *n = k->nodo->mundo.m;
        float x0 = (i.tdesp[0] - i.pivote[0] * i.rect[2]) / i.ppu, y0 = (i.tdesp[1] - i.pivote[1] * i.rect[3]) / i.ppu, x1 = x0 + i.trect[2] / i.ppu, y1 = y0 + i.trect[3] / i.ppu;
        float a = (n[0] * x0 + n[3] - v.cx) * v.esc + v.w / 2, b = (n[0] * x1 + n[3] - v.cx) * v.esc + v.w / 2, e = v.h / 2 - (n[5] * y1 + n[7] - v.cy) * v.esc + v.ay(), f = v.h / 2 - (n[5] * y0 + n[7] - v.cy) * v.esc + v.ay();
        tapas_.push_back({k, {std::min(a, b), std::min(e, f), std::max(a, b), std::max(e, f)}, {a, e, b, f}, nullptr, -2});
    }
}
void Pintura::sprite(Mundo &w, const Vista &v, const Dibujable &d, const Dibujo &g) {
    const Imagen &s = *d.img; const float *m = d.nodo->mundo.m;
    // Lo que cae fuera de la pantalla o de todas sus mascaras se descarta antes de calcular nada mas.
    float lx0, ly0, lx1, ly1;
    if (!d.modo) { lx0 = (s.tdesp[0] - s.pivote[0] * s.rect[2]) / s.ppu; ly0 = (s.tdesp[1] - s.pivote[1] * s.rect[3]) / s.ppu; lx1 = lx0 + s.trect[2] / s.ppu; ly1 = ly0 + s.trect[3] / s.ppu; }
    else { lx0 = -s.pivote[0] * d.tam[0]; ly0 = -s.pivote[1] * d.tam[1]; lx1 = lx0 + d.tam[0]; ly1 = ly0 + d.tam[1]; }
    const float sx = d.flipX ? -1 : 1, sy = d.flipY ? -1 : 1, mx = (lx0 + lx1) / 2 * sx, my = (ly0 + ly1) / 2 * sy, rx = std::fabs(lx1 - lx0) / 2, ry = std::fabs(ly1 - ly0) / 2;
    const float cx = (m[0] * mx + m[1] * my + m[3] - v.cx) * v.esc + v.w / 2, cy = v.h / 2 - (m[4] * mx + m[5] * my + m[7] - v.cy) * v.esc + v.ay();
    const float ax = (std::fabs(m[0]) * rx + std::fabs(m[1]) * ry) * v.esc + .01f, ay = (std::fabs(m[4]) * rx + std::fabs(m[5]) * ry) * v.esc + .01f;
    if (cx + ax <= 0 || cx - ax >= v.w || cy + ay <= 0 || cy - ay >= (v.w > kJuegoA ? kAlto : kJuegoB)) return;
    if (d.mascara) {
        sirven_.clear();
        for (const Tapa &t : tapas_) {
            const Mascara *k = t.m;
            if (cx + ax <= t.lim[0] || cx - ax >= t.lim[2] || cy + ay <= t.lim[1] || cy - ay >= t.lim[3]) continue;
            if (k->nodo->grupo) { const GrupoOrden *h = d.nodo->grupo; while (h && h != k->nodo->grupo) h = h->padre; if (!h) continue; }
            if (k->rango) { auto en = [&](int ca, int cb, int oa, int ob) { int a = g.k[0].capa, o = d.orden; return (a > cb || (a == cb && o >= ob)) && (a < ca || (a == ca && o <= oa)); }; if (!en(k->capaA, k->capaB, k->ordenA, k->ordenB)) continue; }
            sirven_.push_back(&t);
        }
        if (sirven_.empty()) return;
    }
    const bool lit = d.mat && d.mat->iluminado;
    if (lit) cuadroLuz(w, v, g.k[0].capa, d);
    const bool l = lit && conLuz_;
    const float tw = (float)s.tex->ancho, th = (float)s.tex->alto;
    tri_.clear();
    auto trozo = [&](float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1) {
        if (d.flipX) { x0 = -x0; x1 = -x1; }
        if (d.flipY) { y0 = -y0; y1 = -y1; }
        const float lx[4] = {x0, x1, x1, x0}, ly[4] = {y0, y0, y1, y1}, u[4] = {u0, u1, u1, u0}, q[4] = {v0, v0, v1, v1};
        Punto e[4];
        for (int i = 0; i < 4; i++) {
            Punto p{(m[0] * lx[i] + m[1] * ly[i] + m[3] - v.cx) * v.esc + v.w / 2, v.h / 2 - (m[4] * lx[i] + m[5] * ly[i] + m[7] - v.cy) * v.esc + v.ay(), u[i] / tw, q[i] / th, 0, 0, {d.color[0], d.color[1], d.color[2], d.color[3]}};
            if (l) alma(p); else { p.lx = 1 - 2.f / kLuzA; p.ly = 1 - 2.f / kLuzB; }
            e[i] = p;
        }
        for (int i : {0, 1, 2, 0, 2, 3}) tri_.push_back(e[i]);
    };
    const float *r = s.trect;
    if (!d.modo) {
        float x0 = (s.tdesp[0] - s.pivote[0] * s.rect[2]) / s.ppu, y0 = (s.tdesp[1] - s.pivote[1] * s.rect[3]) / s.ppu;
        trozo(x0, y0, x0 + r[2] / s.ppu, y0 + r[3] / s.ppu, r[0], r[1], r[0] + r[2], r[1] + r[3]);
    } else {  // estirado con bordes fijos (1) o repetido (2)
        struct Seg { float a, b, u, w; };
        auto parte = [&](int e, std::vector<Seg> &o) {
            float t = d.tam[e], b0 = s.borde[e] / s.ppu, b1 = s.borde[e + 2] / s.ppu, n = s.rect[2 + e] / s.ppu, o0 = -s.pivote[e] * t, u0 = r[e] - s.tdesp[e];
            if (b0 + b1 > t && b0 + b1 > 0) { float k = t / (b0 + b1); b0 *= k; b1 *= k; }
            if (b0 > 0) o.push_back({o0, o0 + b0, u0, u0 + s.borde[e]});
            float a = o0 + b0, z = o0 + t - b1, c = n - s.borde[e] / s.ppu - s.borde[e + 2] / s.ppu, ua = u0 + s.borde[e];
            if (d.modo == 1 || c <= 0) o.push_back({a, z, ua, ua + c * s.ppu});
            else for (int i = 0; a < z - 1e-4f && i < 512; i++) { float x = std::min(c, z - a); o.push_back({a, a + x, ua, ua + x * s.ppu}); a += x; }
            if (b1 > 0) o.push_back({o0 + t - b1, o0 + t, u0 + s.rect[2 + e] - s.borde[e + 2], u0 + s.rect[2 + e]});
        };
        std::vector<Seg> X, Y; parte(0, X); parte(1, Y);
        for (auto &y : Y) for (auto &x : X) trozo(x.a, y.a, x.b, y.b, x.u, y.u, x.w, y.w);
    }
    const Material *cambio = cambioDe(d.mat);
    if (!d.mascara) { pon(*v.l, s.tex, tri_.data(), (int)tri_.size(), cambio); return; }
    Punto c[21];
    const bool recto = m[1] == 0 && m[4] == 0;
    for (const Tapa *pt : sirven_) {
        Tapa &q = const_cast<Tapa &>(*pt); const Imagen &i = *q.m->img; const float a = q.r[0], e = q.r[1], b = q.r[2], f = q.r[3];
        if (!q.h) {
            auto it = opaca_.find(&i);
            if (it == opaca_.end()) {
                std::vector<uint8_t> px; const bool hay = w.pixeles(*i.tex, px); const int X0 = (int)i.trect[0], Y0 = (int)i.trect[1], X1 = (int)(i.trect[0] + i.trect[2]), Y1 = (int)(i.trect[1] + i.trect[3]);
                auto huecos = [&](int xa, int ya, int xb, int yb) { int n = 0; for (int y = ya; hay && y < yb; y++) for (int x = xa; x < xb; x++) n += px[((size_t)y * i.tex->ancho + x) * 4 + 3] < 51; return n; };
                Hueco z{hay && !huecos(X0, Y0, X1, Y1), {0, 0, 0, 0}};
                // Se va comiendo el borde con mas huecos hasta que no queda ninguno.
                int xa = X0, ya = Y0, xb = X1, yb = Y1;
                while (hay && xb - xa > 8 && yb - ya > 8) { const int n[4] = {huecos(xa, ya, xa + 1, yb), huecos(xb - 1, ya, xb, yb), huecos(xa, ya, xb, ya + 1), huecos(xa, yb - 1, xb, yb)}; const int k = (int)(std::max_element(n, n + 4) - n); if (!n[k]) break; if (k == 0) xa++; else if (k == 1) xb--; else if (k == 2) ya++; else yb--; }
                if (hay && !huecos(xa, ya, xb, yb)) { z.r[0] = (xa - i.trect[0]) / i.trect[2]; z.r[1] = (ya - i.trect[1]) / i.trect[3]; z.r[2] = (xb - i.trect[0]) / i.trect[2]; z.r[3] = (yb - i.trect[1]) / i.trect[3]; }
                it = opaca_.emplace(&i, z).first;
            }
            q.h = &it->second;
        }
        if (q.forma == -2) {
            q.forma = -1;
            if (!q.h->op) {
                float W = (float)i.tex->ancho, H = (float)i.tex->alto, du = i.trect[2] / W / (b - a), dv = -i.trect[3] / H / (f - e);
                formas.push_back({i.tex, {du, 0, i.trect[0] / W - a * du}, {0, dv, (i.trect[1] + i.trect[3]) / H - e * dv}});
                q.forma = (int)formas.size() - 1;
            }
        }
        // Una imagen grande y opaca que llena la mascara (el mapa) tapa todo lo que hubiera debajo.
        if (recto && !d.modo && d.color[3] == 1 && (q.lim[2] - q.lim[0]) * (q.lim[3] - q.lim[1]) > 10000 && cx - ax < q.lim[0] && cx + ax > q.lim[2] && cy - ay < q.lim[1] && cy + ay > q.lim[3] && opaca(*s.tex)) {
            const float *h = q.h->r, an = b - a, al = f - e; float r[4] = {a + h[0] * an, f - h[3] * al, a + h[2] * an, f - h[1] * al};
            if (r[0] > r[2]) std::swap(r[0], r[2]);
            for (int j = 0; j < 4; j++) r[j] = j < 2 ? std::ceil(r[j]) : std::floor(r[j]);
            const bool vale = r[2] - r[0] > 16 && r[3] - r[1] > 16; const float nada[4] = {0, 0, 0, 0};
            triG_.swap(tri_); quitaTapado(*v.l, vale ? r : nada, q.forma); triG_.swap(tri_);
        }
        for (size_t t = 0; t < tri_.size(); t += recto ? 6 : 3) pon(*v.l, s.tex, c, recto ? recortaCuadro(&tri_[t], q.lim, c) : recorta(&tri_[t], q.lim, c), cambio, q.forma);
    }
}
void Pintura::motas(const Vista &v, const Polvo &p, const Pinta &r, const Dibujo &g, const Textura *blanca) {
    static const int kMain = propiedad("_MainTex");
    const DatosPolvo &x = *p.d; const Textura *t = blanca;
    if (r.mat) { auto i = r.mat->tex.find(kMain); if (i != r.mat->tex.end() && i->second) t = i->second; }
    const bool l = r.mat && r.mat->iluminado && conLuz_;
    const Mat34 &m = p.nodo->mundo; const float ex = std::hypot(m.m[0], m.m[4]);
    (void)g; tri_.clear();
    if (mods.particulas == 2) return;
    for (const Mota &q : p.m) {
        if (!modsMota(q, p.m.size())) continue;
        float u = q.edad / q.vida, c[4] = {q.col[0], q.col[1], q.col[2], q.col[3]}, k[4];
        if (p.conColor || p.colorPropio) { (p.colorPropio ? *p.colorPropio : x.colorVida).valor(u, q.az, k); for (int i = 0; i < 4; i++) c[i] *= k[i]; }
        if (c[3] <= 0.002f) continue;
        float s = q.tam * ex * 0.5f * (x.conTam ? x.tamVida.valor(u, q.az) : 1) * v.esc, X = q.p[0], Y = q.p[1];
        if (!x.mundo) { X = m.m[0] * q.p[0] + m.m[1] * q.p[1] + m.m[2] * q.p[2] + m.m[3]; Y = m.m[4] * q.p[0] + m.m[5] * q.p[1] + m.m[6] * q.p[2] + m.m[7]; }
        X = (X - v.cx) * v.esc + v.w / 2; Y = v.h / 2 - (Y - v.cy) * v.esc + v.ay();
        const float as = std::fabs(s) * 1.5f; if (X + as <= 0 || X - as >= v.w || Y + as <= 0 || Y - as >= v.h + 2 * v.ay()) continue;
        float co = q.giro == 0 ? s : std::cos(q.giro) * s, si = q.giro == 0 ? 0 : std::sin(q.giro) * s;
        const float dx[4] = {-1, 1, 1, -1}, dy[4] = {-1, -1, 1, 1};
        for (int i : {0, 1, 2, 0, 2, 3}) {
            Punto o{X + dx[i] * co + dy[i] * si, Y - (dy[i] * co - dx[i] * si), dx[i] > 0 ? 1.f : 0.f, dy[i] > 0 ? 1.f : 0.f, 0, 0, {c[0], c[1], c[2], c[3]}};
            if (l) alma(o); else { o.lx = 1 - 2.f / kLuzA; o.ly = 1 - 2.f / kLuzB; }
            tri_.push_back(o);
        }
    }
    pon(*v.l, t, tri_.data(), (int)tri_.size());
}
void Pintura::estela(const Vista &v, const Estela &e, const Dibujo &g, const Textura *blanca) {
    static const int kMain = propiedad("_MainTex"); (void)g; if (!mods.estelas) return;
    const Textura *t = blanca; if (e.mat) { auto i = e.mat->tex.find(kMain); if (i != e.mat->tex.end() && i->second) t = i->second; }
    const bool l = e.mat && e.mat->iluminado && conLuz_;
    std::vector<Estela::P> q = e.v; const float *m = e.nodo->mundo.m;
    if (e.emite && !q.empty()) q.push_back({m[3], m[7], 0});
    if (q.size() < 2) return;
    tri_.clear(); Punto a[2]; size_t n = q.size();
    for (size_t i = 0; i < n; i++) {
        const auto &p0 = q[i ? i - 1 : 0], &p1 = q[i + 1 < n ? i + 1 : i];
        float dx = p1.x - p0.x, dy = p1.y - p0.y, h = std::hypot(dx, dy), u = 1 - (float)i / (n - 1), c[4], an = e.ancho * e.cw.valor(u, 1) * 0.5f; e.col.valor(u, c);
        if (h > 0) { dx /= h; dy /= h; }
        Punto b[2];
        for (int k = 0; k < 2; k++) {
            float s = k ? an : -an;
            b[k] = {(q[i].x - dy * s - v.cx) * v.esc + v.w / 2, v.h / 2 - (q[i].y + dx * s - v.cy) * v.esc + v.ay(), u, (float)k, 0, 0, {c[0], c[1], c[2], c[3]}};
            if (l) alma(b[k]); else { b[k].lx = 1 - 2.f / kLuzA; b[k].ly = 1 - 2.f / kLuzB; }
        }
        if (i) for (const Punto &o : {a[0], a[1], b[1], a[0], b[1], b[0]}) tri_.push_back(o);
        a[0] = b[0]; a[1] = b[1];
    }
    pon(*v.l, t, tri_.data(), (int)tri_.size());
}
void Pintura::lienzo(Mundo &w, const Vista &v, const Lienzo &g) {
    static const int kFace = propiedad("_FaceColor"), kMain = propiedad("_MainTex");
    const Sitio *raiz = nullptr;
    for (auto &[p, alfa] : g.lista) {
        const float *m = p->nodo->mundo.m;
        float k[4] = {p->color[0], p->color[1], p->color[2], p->color[3] * alfa};
        const Textura *t = p->tex;
        bool pixel = false;
        if (p->mat) {
            auto f = p->mat->col.find(kFace);
            if (f != p->mat->col.end()) for (int i = 0; i < 4; i++) k[i] *= f->second[i];
            if (!t) { auto x = p->mat->tex.find(kMain); if (x != p->mat->tex.end()) t = x->second; }
            pixel = p->mat->pixel;
        }
        if (k[3] <= 0) continue;
        tri_.clear();
        size_t nv = p->m.pos.size() / 3;
        static const std::array<float, 256> k255 = [] { std::array<float, 256> r; for (int i = 0; i < 256; i++) r[i] = i / 255.f; return r; }();
        bool mal = false; for (int32_t i : p->m.ind) if ((size_t)i >= nv) { mal = true; break; }
        if (mal) continue;
        // Letras al doble de detalle (mods): un cuarto de punto, para no mirar justo en la raya entre dos.
        const float mu = t && t->mult > 1 ? 0.25f / (t->ancho * t->mult) : 0, mv = mu ? 0.25f / (t->alto * t->mult) : 0;
        vert_.resize(nv); const bool ceros = m[2] == 0 && m[6] == 0; uint32_t cAnt = ~0u; float kc[4] = {k[0], k[1], k[2], k[3]}; const float *q = p->m.pos.data();
        for (size_t i = 0; i < nv; i++, q += 3) {  // cada vertice una sola vez, aunque lo usen varios triangulos
            float x = ((ceros ? m[0] * q[0] + m[1] * q[1] : m[0] * q[0] + m[1] * q[1] + m[2] * q[2]) + m[3] - v.cx) * v.esc, y = ((ceros ? m[4] * q[0] + m[5] * q[1] : m[4] * q[0] + m[5] * q[1] + m[6] * q[2]) + m[7] - v.cy) * v.esc;
            if (pixel) { x = std::nearbyint(x); y = std::nearbyint(y); }  // las letras se ajustan al pixel, como en el original
            const uint32_t col = i < p->m.col.size() ? p->m.col[i] : ~0u;
            if (col != cAnt) { cAnt = col; for (int j = 0; j < 4; j++) kc[j] = k255[col >> 8 * j & 255] * k[j]; }
            const bool uv = i * 2 + 1 < p->m.uv.size();
            vert_[i] = {v.w / 2 + x, v.h / 2 - y + v.ay(), uv ? p->m.uv[i * 2] + mu : 0, uv ? p->m.uv[i * 2 + 1] + mv : 0, 1 - 2.f / kLuzA, 1 - 2.f / kLuzB, {kc[0], kc[1], kc[2], kc[3]}};
        }
        if (t && t->pantalla && nv >= 4) {  // la escena ya pintada: si llena la pantalla, lo de detras sobra
            float a = 1e9f, b = -1e9f, c = 1e9f, d = -1e9f; for (auto &q : vert_) { a = std::min(a, q.x); b = std::max(b, q.x); c = std::min(c, q.y); d = std::max(d, q.y); }
            if (a <= 0.5f && b >= v.w - 0.5f && c <= v.ay() + 0.5f && d >= v.ay() + v.h - 0.5f) v.l->vacia();
        }
        // Los triangulos invisibles (letras en blanco, bordes vacios) no se mandan.
        const int32_t *ix = p->m.ind.data();
        for (size_t i = 0; i + 2 < p->m.ind.size(); i += 3) {
            const Punto &a = vert_[ix[i]], &b = vert_[ix[i + 1]], &c = vert_[ix[i + 2]];
            if ((b.x - a.x) * (c.y - a.y) == (c.x - a.x) * (b.y - a.y) || a.c[3] + b.c[3] + c.c[3] <= 0) continue;
            tri_.push_back(a); tri_.push_back(b); tri_.push_back(c);
        }
        const size_t h = tri_.size();
        if (p->recorta) {  // el recorte viene en medidas del lienzo de arriba del todo
            if (!raiz) for (const Sitio *s = g.nodo->sitio; s; s = s->padre) for (auto &c : s->nodo->comps) if (c->clase == 223) raiz = s;
            const float *n = raiz->nodo->mundo.m, *q = p->recorte;
            float a = (n[0] * q[0] + n[3] - v.cx) * v.esc + v.w / 2, b = (n[0] * (q[0] + q[2]) + n[3] - v.cx) * v.esc + v.w / 2, e = v.h / 2 - (n[5] * (q[1] + q[3]) + n[7] - v.cy) * v.esc + v.ay(), f = v.h / 2 - (n[5] * q[1] + n[7] - v.cy) * v.esc + v.ay();
            const float lim[4] = {std::min(a, b), std::min(e, f), std::max(a, b), std::max(e, f)}; Punto c[21];
            for (size_t i = 0; i < h; i += 3) pon(*v.l, t ? t : w.blanca(), c, recorta(&tri_[i], lim, c));
        } else if (h) pon(*v.l, t ? t : w.blanca(), tri_.data(), (int)h);
    }
}

void Pintura::camara(Mundo &w, const Camara &c, Vista v) {
    colocaMascaras(v); capaLuz_ = 1 << 30; conLuz_ = false; visibles_.clear();
    for (size_t i = 0; i < luz.size(); i++) if (luz[i].fuerza != 0 && alcanza(luz[i], v.cx, v.cy, v.w / 2 / v.esc, v.h / 2 / v.esc)) visibles_.push_back((int)i);
    int capa = -(1 << 30);
    auto volumen = [&](int hasta) {  // luz visible en el aire, encima de su capa mas alta
        for (int i : visibles_) { const Luz &z = luz[i]; if (z.volumen <= 0 || z.arriba < capa || z.arriba >= hasta) continue;
            float k[3]; for (int j = 0; j < 3; j++) k[j] = z.col[j] * z.fuerza; const float lim[4] = {0, v.ay(), v.w, v.ay() + v.h}; ponLuz(v, z, *v.l, k, z.volumen * z.fuerza, 0, (int)v.ay(), 1, 1, lim); }
    };
    for (const Dibujo &g : w.dibujos) {
        if (!(c.mascara >> g.c->nodo->capa & 1)) continue;
        if (g.k[0].capa != capa) { volumen(g.k[0].capa); capa = g.k[0].capa; }
        switch (g.c->clase) {
            case 223: lienzo(w, v, *(const Lienzo *)g.c); break;
            case 212: sprite(w, v, *(const Dibujable *)g.c, g); break;
            case 96: { const Estela &e = *(const Estela *)g.c; if (e.mat && e.mat->iluminado) cuadroLuz(w, v, capa, e); estela(v, e, g, w.blanca()); break; }
            case 199: { const Pinta &r = *(const Pinta *)g.c; if (r.mat && r.mat->iluminado) cuadroLuz(w, v, capa, r); for (auto &p : r.nodo->comps) if (p->clase == 198) motas(v, *(const Polvo *)p.get(), r, g, w.blanca()); break; }
        }
    }
    volumen(1 << 30);
}
void Pintura::compone(Mundo &w) {
    luces.vacia(); baja.vacia(); alta.vacia(); formas.clear(); firmas_.clear(); masc_.clear();
    blancaL_ = w.blanca(); mundo_ = &w;
    for (Comp *c : w.deClase(331)) if (c->enc && !c->rota && c->nodo->visible && ((Mascara *)c)->img) masc_.push_back((Mascara *)c);
    // Cuadro blanco del rincon: lo que no lleva luz mira aqui.
    Punto q[6]; const float X[4] = {kLuzA - 8.f, kLuzA, kLuzA, kLuzA - 8.f}, Y[4] = {kLuzB - 8.f, kLuzB - 8.f, kLuzB, kLuzB}; int n = 0;
    for (int i : {0, 1, 2, 0, 2, 3}) q[n++] = {X[i], Y[i], .5f, .5f, 0, 0, {1 / kLuzMax, 1 / kLuzMax, 1 / kLuzMax, 1}};
    pon(luces, w.blanca(), q, 6, nullptr, -1, true);
    bool hay = false;
    for (const Camara *c : w.camaras) {
        const float *m = c->nodo->mundo.m; bool b = c->destino;
        Vista v{b ? &baja : &alta, c, m[3], m[7], 0, b ? (float)kJuegoA : (float)kAncho, b ? (float)kJuegoB : (float)kJuegoB * 2};
        v.esc = v.h * 0.5f / c->tamOrto;
        if (b && !hay) { hay = true; for (int i = 0; i < 3; i++) baja.fondo[i] = c->limpiar == 2 ? c->fondo[i] : 0; }
        if (!b && c->limpiar == 2 && alta.t.empty()) for (int i = 0; i < 3; i++) alta.fondo[i] = c->fondo[i];
        camara(w, *c, v);
    }
}

// ---- color ----
static float aLin(float x) { return x <= 0.04045f ? x / 12.92f : std::pow((x + 0.055f) / 1.055f, 2.4f); }
static float aGam(float x) { return x <= 0.0031308f ? x * 12.92f : 1.055f * std::pow(x, 1 / 2.4f) - 0.055f; }
void tablaColor(const Efectos &e, uint8_t *o, int n) {  // las mismas cuentas que hace Unity para su tabla
    const float con = e.contraste / 100 + 1, sat = e.satura / 100 + 1, tono = e.tono / 360; float f[3]; for (int i = 0; i < 3; i++) f[i] = aLin(e.filtro[i]);
    float can[64]; // lo que solo depende de un canal se hace una vez
    for (int i = 0; i < n; i++) {
        float x = aLin((float)i / (n - 1)), l = x > 0.011361f ? 0.244161f * std::log10(5.555556f * x + 0.047996f) + 0.386036f : 5.301883f * x + 0.092819f;
        l = (l - 0.4135884f) * con + 0.4135884f;
        can[i] = l > 0.149658f ? (std::pow(10.f, (l - 0.386036f) / 0.244161f) - 0.047996f) / 5.555556f : (l - 0.092819f) / 5.301883f;
    }
    static uint8_t gam[1025]; if (!gam[1024]) for (int i = 0; i <= 1024; i++) gam[i] = (uint8_t)std::lround(aGam((float)i / 1024 * ((float)i / 1024)) * 255);
    for (int g = 0; g < n; g++) for (int b = 0; b < n; b++) for (int r = 0; r < n; r++) {
        float c[3] = {std::max(0.f, can[r] * f[0]), std::max(0.f, can[g] * f[1]), std::max(0.f, can[b] * f[2])};
        if (tono != 0) {
            float mx = std::max({c[0], c[1], c[2]}), mn = std::min({c[0], c[1], c[2]}), d = mx - mn, h = 0, s = mx > 0 ? d / mx : 0;
            if (d > 0) h = mx == c[0] ? (c[1] - c[2]) / d : mx == c[1] ? 2 + (c[2] - c[0]) / d : 4 + (c[0] - c[1]) / d;
            h = h / 6 + tono; h -= std::floor(h);
            for (int i = 0; i < 3; i++) { float p = std::fabs((h + (i == 0 ? 1.f : i == 1 ? 2 / 3.f : 1 / 3.f)) - std::floor(h + (i == 0 ? 1.f : i == 1 ? 2 / 3.f : 1 / 3.f))); p = std::fabs(p * 6 - 3); c[i] = mx * (1 + (std::clamp(p - 1, 0.f, 1.f) - 1) * s); }
        }
        float l = c[0] * 0.2126729f + c[1] * 0.7151522f + c[2] * 0.0721750f;
        uint8_t *q = o + ((size_t)g * n * n + b * n + r) * 4;
        for (int i = 0; i < 3; i++) q[i] = gam[(int)(std::sqrt(std::clamp(l + (c[i] - l) * sat, 0.f, 1.f)) * 1024 + .5f)];
        q[3] = 255;
    }
}
