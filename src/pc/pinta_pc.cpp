#include "pc/pinta_pc.h"

#include <algorithm>
#include <cmath>
int pintaQue = 0;
static std::map<const Textura *, std::vector<uint8_t>> px;
struct Pinta1 { const Lienzo2 *luces, *baja; const Material *cambio; const Forma *forma; const std::vector<uint8_t> *formaPx; bool suma; };
static float cl(float x) { return std::clamp(x, 0.f, 1.f); }
static void bil(const Lienzo2 &l, float x, float y, float *o) {  // x, y en pixeles
    x -= .5f; y -= .5f; int i = (int)std::floor(x), j = (int)std::floor(y); float u = x - i, v = y - j;
    auto P = [&](int a, int b) { return &l.p[((size_t)std::clamp(b, 0, l.h - 1) * l.w + std::clamp(a, 0, l.w - 1)) * 3]; };
    const float *a = P(i, j), *b = P(i + 1, j), *c = P(i, j + 1), *d = P(i + 1, j + 1);
    for (int k = 0; k < 3; k++) o[k] = (a[k] * (1 - u) + b[k] * u) * (1 - v) + (c[k] * (1 - u) + d[k] * u) * v;
}
static void triangulo(Lienzo2 &img, const Textura &t, const std::vector<uint8_t> &p, const Punto *a, const Pinta1 &z) {
    const Punto *q[3] = {&a[0], &a[1], &a[2]};
    double ar = ((double)q[1]->x - q[0]->x) * ((double)q[2]->y - q[0]->y) - ((double)q[2]->x - q[0]->x) * ((double)q[1]->y - q[0]->y);
    if (ar == 0) return;
    if (ar < 0) { std::swap(q[1], q[2]); ar = -ar; }
    int X0 = std::max(0, (int)std::floor(std::min({q[0]->x, q[1]->x, q[2]->x}))), X1 = std::min(img.w, (int)std::ceil(std::max({q[0]->x, q[1]->x, q[2]->x})));
    int Y0 = std::max(0, (int)std::floor(std::min({q[0]->y, q[1]->y, q[2]->y}))), Y1 = std::min(img.h, (int)std::ceil(std::max({q[0]->y, q[1]->y, q[2]->y})));
    static const std::vector<std::array<int, 2>> pr = [] { std::vector<std::array<int, 2>> v; for (int i = 0; i < 12; i++) v.push_back({propiedad("_Original_" + std::to_string(i)), propiedad("_Replacement_" + std::to_string(i))}); return v; }();
    for (int y = Y0; y < Y1; y++) for (int x = X0; x < X1; x++) {
        double w[3]; bool den = true;
        for (int i = 0; i < 3 && den; i++) {  // borde superior o izquierdo dentro; los otros, fuera
            const Punto *b = q[(i + 1) % 3], *c = q[(i + 2) % 3];
            double dx = (double)c->x - b->x, dy = (double)c->y - b->y;
            w[i] = dx * (y + .5 - b->y) - dy * (x + .5 - b->x);
            den = w[i] > 0 || (w[i] == 0 && (dy < 0 || (dy == 0 && dx > 0)));
        }
        if (!den) continue;
        double u = 0, v = 0, lx = 0, ly = 0; float c[4] = {0, 0, 0, 0}, k[4];
        for (int i = 0; i < 3; i++) { double f = w[i] / ar; u += q[i]->u * f; v += q[i]->v * f; lx += q[i]->lx * f; ly += q[i]->ly * f; for (int j = 0; j < 4; j++) c[j] += (float)(q[i]->c[j] * f); }
        if (t.pantalla) {  // la imagen de 480x270, que se guarda con la fila 0 arriba
            int tx = std::clamp((int)std::floor(u * kJuegoA), 0, kJuegoA - 1), ty = std::clamp((int)std::floor((1 - v) * kJuegoB), 0, kJuegoB - 1);
            for (int i = 0; i < 3; i++) k[i] = z.baja->p[((size_t)ty * kJuegoA + tx) * 3 + i];
            k[3] = 1;
        } else {
            const int W = t.ancho * t.mult, H = t.alto * t.mult; int tx = std::clamp((int)std::floor(u * W), 0, W - 1), ty = std::clamp((int)std::floor(v * H), 0, H - 1);
            for (int i = 0; i < 4; i++) k[i] = p[((size_t)ty * W + tx) * 4 + i] / 255.f;
        }
        if (z.cambio) for (auto &r : pr) {
            auto o = z.cambio->col.find(r[0]), n = z.cambio->col.find(r[1]); if (o == z.cambio->col.end() || n == z.cambio->col.end()) break;
            float d = 0; for (int i = 0; i < 3; i++) d = std::max(d, std::fabs(k[i] - o->second[i]));
            if (d < 0.006f) { for (int i = 0; i < 3; i++) k[i] = n->second[i]; break; }
        }
        float al = cl(k[3] * c[3]), *d = &img.p[((size_t)y * img.w + x) * 3], l[3] = {1, 1, 1};
        if (z.forma) {
            const Forma &f = *z.forma; float mu = f.a[0] * (x + .5f) + f.a[1] * (y + .5f) + f.a[2], mv = f.b[0] * (x + .5f) + f.b[1] * (y + .5f) + f.b[2]; int W = f.tex->ancho, H = f.tex->alto;
            if ((*z.formaPx)[((size_t)std::clamp((int)(mv * H), 0, H - 1) * W + std::clamp((int)(mu * W), 0, W - 1)) * 4 + 3] < 51) continue;
        }
        if (z.luces) { bil(*z.luces, (float)lx * kLuzA, (float)ly * kLuzB, l); for (float &g : l) g *= kLuzMax; }
        for (int i = 0; i < 3; i++) { float s = cl(k[i] * c[i] * l[i]); d[i] = z.suma ? cl(d[i] + s * al) : d[i] * (1 - al) + s * al; }
    }
}
static void pinta(Mundo &w, const Pintura &p, const Lamina &l, Lienzo2 &img, const Lienzo2 *luces, const Lienzo2 *baja) {
    for (size_t i = 0; i < img.p.size(); i++) img.p[i] = &l == &p.luces ? 0 : l.fondo[i % 3];
    for (const Tanda &t : l.t) {
        static const std::vector<uint8_t> nada;
        const std::vector<uint8_t> *q = &nada, *m = nullptr;
        if (!t.tex->pantalla) { auto &x = px[t.tex]; static std::map<const Textura *, int> ver; if (int &v = ver[t.tex]; v != t.tex->version) { v = t.tex->version; x.clear(); } if (x.empty() && !w.pixeles(*t.tex, x)) continue; q = &x; }
        if (t.forma >= 0) { auto &x = px[p.formas[t.forma].tex]; if (x.empty()) w.pixeles(*p.formas[t.forma].tex, x); m = &x; }
        Pinta1 z{luces, baja, t.cambio, t.forma >= 0 ? &p.formas[t.forma] : nullptr, m, t.suma};
        for (int i = 0; i < t.n; i += 3) triangulo(img, *t.tex, *q, &l.p[t.ini + i], z);
    }
}
static float aLin(float x) { return x * (x * (x * 0.305306011f + 0.682171111f) + 0.012522878f); }
static float aGam(float x) { return std::max(0.f, 1.055f * std::pow(std::max(x, 0.f), 0.416666667f) - 0.055f); }
static Lienzo2 brillo(const Lienzo2 &s, const Efectos &e) {
    auto muestra = [](const Lienzo2 &l, float u, float v, float *o) { bil(l, u * l.w, v * l.h, o); };
    int w = s.w / 2, h = s.h / 2, n = std::max(1, (int)std::floor(std::log2((float)std::max(w, h)) - 1) - 1);
    float um = std::pow(e.umbral, 2.2f), co = um * .5f, re = .05f + .9f * e.reparto;
    std::vector<Lienzo2> b;
    b.emplace_back(w, h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float c[3]; muestra(s, (x + .5f) / w, (y + .5f) / h, c);
        float m = std::max({c[0], c[1], c[2]}), q = std::clamp(m - um + co, 0.f, 2 * co); q = q * q / (4 * co + 1e-4f);
        float k = std::max(m - um, q) / std::max(m, 1e-4f);
        for (int i = 0; i < 3; i++) b[0].p[(y * w + x) * 3 + i] = c[i] * k;
    }
    for (int i = 1; i < n; i++) {
        int W = std::max(1, w >> i), H = std::max(1, h >> i); const Lienzo2 &a = b.back(); Lienzo2 t(W, H), r(W, H);
        static const float g[5] = {0.22702703f, 0.19459459f, 0.12162162f, 0.05405405f, 0.01621622f};
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) for (int k = -4; k <= 4; k++) { float c[3]; muestra(a, (x + .5f) / W + k * 2.f / a.w, (y + .5f) / H, c); for (int j = 0; j < 3; j++) t.p[(y * W + x) * 3 + j] += c[j] * g[std::abs(k)]; }
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) for (int k = -4; k <= 4; k++) { const float *c = &t.p[(std::clamp(y + k, 0, H - 1) * W + x) * 3]; for (int j = 0; j < 3; j++) r.p[(y * W + x) * 3 + j] += c[j] * g[std::abs(k)]; }
        b.push_back(std::move(r));
    }
    for (int i = n - 2; i >= 0; i--) for (int y = 0; y < b[i].h; y++) for (int x = 0; x < b[i].w; x++) { float c[3], *d = &b[i].p[(y * b[i].w + x) * 3]; muestra(b[i + 1], (x + .5f) / b[i].w, (y + .5f) / b[i].h, c); for (int j = 0; j < 3; j++) d[j] += (c[j] - d[j]) * re; }
    return b[0];
}
static void efectos(Lienzo2 &s, const Efectos &e, int margen) {  // margen: filas negras arriba y abajo que no cuentan
    if (e.nulo()) return;
    const int w = s.w, h = s.h - 2 * margen; Lienzo2 a(w, h); std::copy(s.p.begin() + (size_t)margen * w * 3, s.p.begin() + (size_t)(margen + h) * w * 3, a.p.begin());
    Lienzo2 b(1, 1); if (e.brillo > 0) b = brillo(a, e);
    const int N = 16; std::vector<uint8_t> t(N * N * N * 4); tablaColor(e, t.data(), N); const float ex = std::exp2(e.expo);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float u = (x + .5f) / w, v = (y + .5f) / h, c[3], *o = &s.p[((size_t)(y + margen) * w + x) * 3];
        for (int i = 0; i < 3; i++) c[i] = a.p[((size_t)y * w + x) * 3 + i];
        if (e.cromo > 0) { float cx = 2 * u - 1, cy = 2 * v - 1, d = (cx * cx + cy * cy) * e.cromo * .05f / 3; for (int i = 1; i < 3; i++) { int X = std::clamp((int)((u - cx * d * i) * w), 0, w - 1), Y = std::clamp((int)((v - cy * d * i) * h), 0, h - 1); c[i] = a.p[((size_t)Y * w + X) * 3 + i]; } }
        float g[3] = {0, 0, 0}; if (e.brillo > 0) bil(b, u * b.w, v * b.h, g);
        float vi = 1; if (e.vFuerza > 0) { float dx = std::fabs(u - .5f) * e.vFuerza * 3, dy = std::fabs(v - .5f) * e.vFuerza * 3; vi = std::pow(cl(1 - dx * dx - dy * dy), e.vSuave * 5); }
        for (int i = 0; i < 3; i++) { c[i] = aLin(c[i]) + g[i] * e.brillo; c[i] *= e.vColor[i] + (1 - e.vColor[i]) * vi; c[i] = cl(aGam(c[i] * ex)) * (N - 1); }
        int r0 = std::min((int)c[0], N - 2), g0 = std::min((int)c[1], N - 2), b0 = std::min((int)c[2], N - 2); float fr = c[0] - r0, fg = c[1] - g0, fb = c[2] - b0;
        for (int i = 0; i < 3; i++) { float q = 0; for (int k = 0; k < 8; k++) q += (k & 1 ? fr : 1 - fr) * (k & 2 ? fg : 1 - fg) * (k & 4 ? fb : 1 - fb) * t[(((size_t)g0 + (k >> 1 & 1)) * N * N + (b0 + (k >> 2)) * N + r0 + (k & 1)) * 4 + i]; o[i] = q / 255; }
    }
}
void pintaFinal(Mundo &w, const Pintura &p, Lienzo2 &sal) {
    Lienzo2 luz(kLuzA, kLuzB), baja(kJuegoA, kJuegoB);
    pinta(w, p, p.luces, luz, nullptr, nullptr);
    if (pintaQue == 2) { for (int y = 0; y < sal.h; y++) for (int x = 0; x < sal.w; x++) for (int i = 0; i < 3; i++) sal.p[(y * sal.w + x) * 3 + i] = y < kLuzB ? luz.p[(y * kLuzA + x) * 3 + i] : 0; return; }
    pinta(w, p, p.baja, baja, &luz, nullptr);
    if (!pintaQue) efectos(baja, p.efBaja, 0);
    pinta(w, p, p.alta, sal, &luz, &baja);
    if (!pintaQue) efectos(sal, p.efAlta, 2);
}
