// Las cuentas largas del sonido, de cuatro en cuatro (NEON en la Vita, SSE en PC).
#include "audio/cuentas.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vorbis/codec.h>

typedef float V4 __attribute__((vector_size(16)));
typedef int32_t I4 __attribute__((vector_size(16)));
static inline V4 lee(const float *p) { V4 v; memcpy(&v, p, 16); return v; }
static inline void pon(float *p, V4 v) { memcpy(p, &v, 16); }
static inline V4 alreves(V4 v) { return __builtin_shuffle(v, (I4){3, 2, 1, 0}); }

#ifdef __ARM_NEON
#include <arm_neon.h>
void sumaVoz(float *d, const float *s, float k, int n) {
    int i = 0; for (; i + 4 <= n; i += 4) vst1q_f32(d + i, vmlaq_n_f32(vld1q_f32(d + i), vld1q_f32(s + i), k));
    for (; i < n; i++) d[i] += s[i] * k;
}
void sumaEfecto(float *d, const int16_t *s, float k, int n) {
    int i = 0; for (; i + 8 <= n; i += 8) { const int16x8_t v = vld1q_s16(s + i); vst1q_f32(d + i, vmlaq_n_f32(vld1q_f32(d + i), vcvtq_f32_s32(vmovl_s16(vget_low_s16(v))), k)); vst1q_f32(d + i + 4, vmlaq_n_f32(vld1q_f32(d + i + 4), vcvtq_f32_s32(vmovl_s16(vget_high_s16(v))), k)); }
    for (; i < n; i++) d[i] += s[i] * k;
}
static inline int32x4_t redondea(float32x4_t v) {  // al mas cercano; la conversion ya recorta lo que se pasa
    v = vmulq_n_f32(v, 32767.f); const uint32x4_t signo = vandq_u32(vreinterpretq_u32_f32(v), vdupq_n_u32(1u << 31));
    return vcvtq_s32_f32(vaddq_f32(v, vreinterpretq_f32_u32(vorrq_u32(signo, vreinterpretq_u32_f32(vdupq_n_f32(.5f))))));
}
void aSalida(int16_t *sal, const float *a, const float *b, int n) {
    for (int i = 0; i + 8 <= n; i += 8) vst1q_s16(sal + i, vcombine_s16(vqmovn_s32(redondea(vaddq_f32(vld1q_f32(a + i), vld1q_f32(b + i)))), vqmovn_s32(redondea(vaddq_f32(vld1q_f32(a + i + 4), vld1q_f32(b + i + 4))))));
    for (int i = n & ~7; i < n; i++) { float x = (a[i] + b[i]) * 32767.f; x = x < -32768.f ? -32768.f : x > 32767.f ? 32767.f : x; sal[i] = (int16_t)(x < 0 ? x - .5f : x + .5f); }
}
#else
void sumaVoz(float *d, const float *s, float k, int n) { for (int i = 0; i < n; i++) d[i] += s[i] * k; }
void sumaEfecto(float *d, const int16_t *s, float k, int n) { for (int i = 0; i < n; i++) d[i] += s[i] * k; }
void aSalida(int16_t *sal, const float *a, const float *b, int n) { for (int i = 0; i < n; i++) { float x = (a[i] + b[i]) * 32767.f; x = x < -32768.f ? -32768.f : x > 32767.f ? 32767.f : x; sal[i] = (int16_t)(x < 0 ? x - .5f : x + .5f); } }
#endif

// ---- la transformada de Vorbis ----
// Es lo que mas tarda al descodificar. Estas funciones sustituyen a las de libvorbis (mismos nombres: el enlazador usa estas).
// Transformada inversa de n puntos hecha con una de Fourier de n/4, con pasos de 4 y sin reordenar.
struct mdct_lookup { int n, log2n; float *trig; int *bitrev; float scale; };  // la misma ficha que usa libvorbis
extern "C" {
void mdct_init(mdct_lookup *l, int n);
void mdct_clear(mdct_lookup *l);
void mdct_forward(mdct_lookup *l, float *in, float *out);
void mdct_backward(mdct_lookup *l, float *in, float *out);
}
// trig: cosenos y senos de entrada/salida (n/4 cada uno); luego, por cada paso de 4, tres pares de giros.
void mdct_init(mdct_lookup *l, int n) {
    const int m = n / 4; l->n = n; l->log2n = 0; while (1 << l->log2n < n) l->log2n++;
    l->bitrev = nullptr; l->scale = 1; l->trig = (float *)malloc(sizeof(float) * (2 * m + 2 * m + 64));
    const double pi = 3.14159265358979323846;
    for (int i = 0; i < m; i++) { const double a = 2 * pi * (i + .125) / n; l->trig[i] = (float)-std::cos(a); l->trig[m + i] = (float)-std::sin(a); }
    float *t = l->trig + 2 * m;
    for (int k = m; k >= 4; k /= 4) { const int q = k / 4; for (int j = 1; j < 4; j++) for (int p = 0; p < q; p++) { const double a = 2 * pi * p * j / k; t[(j - 1) * 2 * q + p] = (float)std::cos(a); t[(j - 1) * 2 * q + q + p] = (float)std::sin(a); } t += 6 * q; }
}
void mdct_clear(mdct_lookup *l) { if (l) { free(l->trig); memset(l, 0, sizeof *l); } }
void mdct_forward(mdct_lookup *, float *, float *) { abort(); }  // solo haria falta para comprimir

// Un paso de 4: de (r, i) a (x, y). s: separacion entre muestras de la misma serie.
static void paso4(int k, int s, const float *t, const float *r, const float *i, float *x, float *y) {
    const int q = k / 4, h = q * s;
#define CRUZA(T, a_r, a_i, b_r, b_i, c_r, c_i, d_r, d_i) \
    const T s0r = a_r + c_r, s0i = a_i + c_i, d0r = a_r - c_r, d0i = a_i - c_i, s1r = b_r + d_r, s1i = b_i + d_i, d1r = b_r - d_r, d1i = b_i - d_i; \
    const T o0r = s0r + s1r, o0i = s0i + s1i, z2r = s0r - s1r, z2i = s0i - s1i, z1r = d0r - d1i, z1i = d0i + d1r, z3r = d0r + d1i, z3i = d0i - d1r;
    if (s == 1) {
        for (int p = 0; p < q; p += 4) {
            CRUZA(V4, lee(r + p), lee(i + p), lee(r + p + h), lee(i + p + h), lee(r + p + 2 * h), lee(i + p + 2 * h), lee(r + p + 3 * h), lee(i + p + 3 * h))
            const V4 c1 = lee(t + p), n1 = lee(t + q + p), c2 = lee(t + 2 * q + p), n2 = lee(t + 3 * q + p), c3 = lee(t + 4 * q + p), n3 = lee(t + 5 * q + p);
            const V4 R[4] = {o0r, z1r * c1 - z1i * n1, z2r * c2 - z2i * n2, z3r * c3 - z3i * n3}, I[4] = {o0i, z1r * n1 + z1i * c1, z2r * n2 + z2i * c2, z3r * n3 + z3i * c3};
            for (int e = 0; e < 2; e++) {  // salen trenzadas de cuatro en cuatro
                const V4 *v = e ? I : R; float *o = (e ? y : x) + 4 * p;
                const V4 a = __builtin_shuffle(v[0], v[2], (I4){0, 4, 1, 5}), b = __builtin_shuffle(v[0], v[2], (I4){2, 6, 3, 7}), c = __builtin_shuffle(v[1], v[3], (I4){0, 4, 1, 5}), d = __builtin_shuffle(v[1], v[3], (I4){2, 6, 3, 7});
                pon(o, __builtin_shuffle(a, c, (I4){0, 4, 1, 5})); pon(o + 4, __builtin_shuffle(a, c, (I4){2, 6, 3, 7})); pon(o + 8, __builtin_shuffle(b, d, (I4){0, 4, 1, 5})); pon(o + 12, __builtin_shuffle(b, d, (I4){2, 6, 3, 7}));
            }
        }
        return;
    }
    for (int p = 0; p < q; p++) {
        const float c1 = t[p], n1 = t[q + p], c2 = t[2 * q + p], n2 = t[3 * q + p], c3 = t[4 * q + p], n3 = t[5 * q + p];
        const float *ar = r + s * p, *ai = i + s * p; float *xo = x + 4 * s * p, *yo = y + 4 * s * p;
        for (int j = 0; j < s; j += 4) {
            CRUZA(V4, lee(ar + j), lee(ai + j), lee(ar + j + h), lee(ai + j + h), lee(ar + j + 2 * h), lee(ai + j + 2 * h), lee(ar + j + 3 * h), lee(ai + j + 3 * h))
            pon(xo + j, o0r); pon(yo + j, o0i);
            pon(xo + s + j, z1r * c1 - z1i * n1); pon(yo + s + j, z1r * n1 + z1i * c1);
            pon(xo + 2 * s + j, z2r * c2 - z2i * n2); pon(yo + 2 * s + j, z2r * n2 + z2i * c2);
            pon(xo + 3 * s + j, z3r * c3 - z3i * n3); pon(yo + 3 * s + j, z3r * n3 + z3i * c3);
        }
    }
}
void mdct_backward(mdct_lookup *l, float *in, float *out) {
    const int n = l->n, m = n / 4, n2 = n / 2; const float *tc = l->trig, *ts = tc + m;
    alignas(16) float w[4][2048];  // de sobra para bloques de 8192
    float *r = w[0], *i = w[1], *x = w[2], *y = w[3];
    for (int k = 0; k < m; k += 4) {
        const V4 a = lee(in + 2 * k), b = lee(in + 2 * k + 4), c = lee(in + n2 - 2 * k - 8), d = lee(in + n2 - 2 * k - 4);
        const V4 par = __builtin_shuffle(a, b, (I4){0, 2, 4, 6}), imp = __builtin_shuffle(d, c, (I4){3, 1, 7, 5}), C = lee(tc + k), S = lee(ts + k);
        pon(r + k, imp * C - par * S); pon(i + k, imp * S + par * C);
    }
    const float *t = l->trig + 2 * m; int s = 1, k = m;
    for (; k >= 4; k /= 4, s *= 4) { paso4(k, s, t, r, i, x, y); t += 6 * (k / 4); float *z = r; r = x; x = z; z = i; i = y; y = z; }
    if (k == 2) {
        for (int j = 0; j < s; j += 4) { const V4 a = lee(r + j), b = lee(r + s + j), c = lee(i + j), d = lee(i + s + j); pon(x + j, a + b); pon(x + s + j, a - b); pon(y + j, c + d); pon(y + s + j, c - d); }
        float *z = r; r = x; x = z; z = i; i = y; y = z;
    }
    // Mitad central y, a partir de ella, los dos extremos (son su reflejo).
    for (int j = 0; j < m; j += 4) {
        const V4 R = lee(r + j), I = lee(i + j), C = lee(tc + j), S = lee(ts + j), Rf = alreves(lee(r + m - 4 - j)), If = alreves(lee(i + m - 4 - j)), Cf = alreves(lee(tc + m - 4 - j)), Sf = alreves(lee(ts + m - 4 - j));
        const V4 A = R * C - I * S, B = -(If * Cf + Rf * Sf);
        pon(out + m + 2 * j, __builtin_shuffle(A, B, (I4){0, 4, 1, 5})); pon(out + m + 2 * j + 4, __builtin_shuffle(A, B, (I4){2, 6, 3, 7}));
    }
    for (int j = 0; j < m; j += 4) { pon(out + j, -alreves(lee(out + n2 - 4 - j))); pon(out + n - 4 - j, alreves(lee(out + n2 + j))); }
}
