// Piezas del motor de guiones compartidas entre motor.cpp, interfaz.cpp y sistema.cpp.
#pragma once
#include "rt/motor.h"
#include "tipos.h"
#include <functional>
extern Mundo *W;
inline O_UnityEngine_Object *ob(void *o) { return (O_UnityEngine_Object *)o; }
Clase *claseUnity(const char *n);
Obj *man(Cosa *c);
Cosa *cosa(Obj *o);
inline Nodo *nodo(Obj *o) { return (Nodo *)cosa(o); }
inline Comp *comp(Obj *o) { return (Comp *)cosa(o); }
inline Sitio *sitio(Obj *o) { return (Sitio *)cosa(o); }
inline Cosa *cosaONada(Obj *o) { return o ? (Cosa *)ob(o)->f_m_CachedPtr : nullptr; }
Clase *deTipo(Obj *t);
Obj *buscaComp(Nodo *n, Clase *k);
void manda(Guion *g, int t);
void mandaRama(Nodo *n, int t, bool hijos);
void pideEscena(const std::string &nombre, int num);
int escenaActual();
Mat34 mundoDe(const Sitio *s);
void n_UnityEngine_Transform_SetParent(Obj *o, Obj *p, uint8_t quieto);
void n_UnityEngine_Transform_set_rotation_Injected(Obj *o, iptr v);
void n_UnityEngine_Transform_set_position_Injected(Obj *o, iptr v);
const Nombrado *buscaNombrado(Clase *k, const std::string &n);
Clase *claseLista(Clase *elem);  // la clase "lista de elem"
struct Lista : Obj { Obj *datos; int32_t n, version; };  // System.Collections.Generic.List
#include <algorithm>
#include <cmath>
struct V2 { float x, y; };
struct V3 { float x, y, z; };
struct V4 { float x, y, z, w; };
inline V2 &v2(iptr p) { return *(V2 *)p; }
inline V3 &v3(iptr p) { return *(V3 *)p; }
inline V4 &v4(iptr p) { return *(V4 *)p; }
inline Mat34 inversa(const Mat34 &w) {
    const float *m = w.m;
    float a = m[5] * m[10] - m[6] * m[9], b = m[2] * m[9] - m[1] * m[10], c = m[1] * m[6] - m[2] * m[5];
    float det = m[0] * a + m[4] * b + m[8] * c, k = det ? 1 / det : 0;
    Mat34 r{{a * k, b * k, c * k, 0, (m[6] * m[8] - m[4] * m[10]) * k, (m[0] * m[10] - m[2] * m[8]) * k, (m[2] * m[4] - m[0] * m[6]) * k, 0,
             (m[4] * m[9] - m[5] * m[8]) * k, (m[1] * m[8] - m[0] * m[9]) * k, (m[0] * m[5] - m[1] * m[4]) * k, 0}};
    for (int i = 0; i < 3; i++) r.m[i * 4 + 3] = -(r.m[i * 4] * m[3] + r.m[i * 4 + 1] * m[7] + r.m[i * 4 + 2] * m[11]);
    return r;
}
inline V3 punto(const Mat34 &w, V3 p) { const float *m = w.m; return {m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7], m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]}; }
inline V4 qpor(V4 a, V4 b) { return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y + a.y * b.w + a.z * b.x - a.x * b.z, a.w * b.z + a.z * b.w + a.x * b.y - a.y * b.x, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z}; }
inline V4 giroDe(const Sitio *s) { V4 q = *(const V4 *)s->giro; for (s = s->padre; s; s = s->padre) q = qpor(*(const V4 *)s->giro, q); return q; }
inline V3 gira(V4 q, V3 v) { V4 r = qpor(qpor(q, {v.x, v.y, v.z, 0}), {-q.x, -q.y, -q.z, q.w}); return {r.x, r.y, r.z}; }
inline V3 escalaDe(const Sitio *s) {  // escala total vista en los ejes propios, como lossyScale
    Mat34 m = mundoDe(s); V4 q = giroDe(s); q = {-q.x, -q.y, -q.z, q.w};
    return {gira(q, {m.m[0], m.m[4], m.m[8]}).x, gira(q, {m.m[1], m.m[5], m.m[9]}).y, gira(q, {m.m[2], m.m[6], m.m[10]}).z};
}
extern double motorAhora; extern float motorPaso, motorPasoReal;
void revisaRama(Nodo *n);
void motorProtege(const char *donde, const std::function<void()> &f);
float *ritmoPolvo(Cosa *c), *velPolvo(Cosa *c);
bool *emitePolvo(Cosa *c);
void n_UnityEngine_Quaternion_Internal_ToEulerRad_Injected(iptr p, iptr r);
void n_UnityEngine_Quaternion_Internal_FromEulerRad_Injected(iptr e, iptr r);
void mandaNombre(Nodo *n, const std::string &nombre, Obj *arg);  // SendMessage
void motorRompe(Cosa *c);
void fisica(float dt);
void animaciones(float dt);
void particulas(float dt);
