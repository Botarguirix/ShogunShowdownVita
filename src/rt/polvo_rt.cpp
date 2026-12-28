// Enlace de las particulas y estelas con la logica del juego.
#include "unity/polvo.h"

#include "rt/motor_int.h"

float *ritmoPolvo(Cosa *c) { return &((Polvo *)c)->ritmo; }
float *velPolvo(Cosa *c) { return &((Polvo *)c)->vel; }
bool *emitePolvo(Cosa *c) { return &((Polvo *)c)->emite; }
void particulas(float dt) {
    for (Comp *c : W->deClase(198)) { Polvo *p = (Polvo *)c; if (!p->d || p->rota) continue; if (!p->nodo->visible) { p->viva = false; p->m.clear(); continue; } p->avanza(dt, mundoDe(p->nodo->sitio)); }
    for (Comp *c : W->deClase(96)) { Estela *e = (Estela *)c; if (e->rota) continue; if (!e->nodo->visible) { e->v.clear(); continue; } Mat34 m = mundoDe(e->nodo->sitio); e->avanza(dt, m.m[3], m.m[7]); }
}
// Un modulo es un valor cuyo unico dato es su ParticleSystem.
static Polvo *pol(iptr m) { return (Polvo *)cosa(*(Obj **)m); }
void n_UnityEngine_ParticleSystem_EmissionModule_set_enabled_Injected(iptr m, uint8_t v) { pol(m)->emite = v; }
void n_UnityEngine_ParticleSystem_ColorOverLifetimeModule_set_enabled_Injected(iptr m, uint8_t v) { pol(m)->conColor = v; }
static GradU *grad(Obj *o) { return o ? (GradU *)CAMPO(iptr, UnityEngine_Gradient, "UnityEngine.Gradient", m_Ptr, o) : nullptr; }
void n_UnityEngine_ParticleSystem_ColorOverLifetimeModule_set_color_Injected(iptr m, iptr v) {
    auto *g = (V_UnityEngine_ParticleSystem_MinMaxGradient *)v; auto r = std::make_shared<RangoColor>();
    r->modo = (int)g->f_m_Mode; memcpy(r->a, &g->f_m_ColorMin, 16); memcpy(r->b, &g->f_m_ColorMax, 16);
    if (GradU *x = grad(g->f_m_GradientMax)) r->g = *x;
    if (GradU *x = grad(g->f_m_GradientMin)) r->h = *x;
    pol(m)->colorPropio = r;
}
iptr n_UnityEngine_Gradient_Init() { return (iptr) new GradU; }
void n_UnityEngine_Gradient_SetKeys(Obj *o, Obj *c, Obj *a) {
    GradU *g = grad(nn(o)); g->c.clear(); g->a.clear();
    Arr *x = (Arr *)nn(c), *y = (Arr *)nn(a);
    for (int i = 0; i < x->n; i++) { const float *f = (float *)x->d() + i * 5; g->c.push_back({f[4], {f[0], f[1], f[2]}}); }
    for (int i = 0; i < y->n; i++) { const float *f = (float *)y->d() + i * 2; g->a.push_back({f[1], f[0]}); }
}
Obj *Des::gradiente(Clase *k) { GradU *g = new GradU; leeGrad(l, *g); Obj *o = nuevo(k); CAMPO(iptr, UnityEngine_Gradient, "UnityEngine.Gradient", m_Ptr, o) = (iptr)g; return o; }
