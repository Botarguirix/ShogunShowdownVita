// Pasa al pintor las luces y las zonas de efectos que hay en la escena.
#include "dibujo/cuadro.h"
#include "mods/mods.h"

#include "rt/motor_int.h"

void juntaLuces(Pintura &p) {
    static Clase *kLuz = claseUnity("Light2D");
    static std::map<int, std::pair<Obj *, std::vector<float>>> rutas;
    p.luz.clear();
    if (!kLuz) return;
    for (Guion *g : W->guiones) {
        if (g->k != kLuz || g->rota || !g->man || !g->enc || !g->nodo->visible) continue;
        Obj *l = (Obj *)g->man;
#define LUZ(t, c) CAMPO(t, UnityEngine_Rendering_Universal_Light2D, "UnityEngine.Rendering.Universal.Light2D", c, l)
        Luz z{}; z.tipo = LUZ(int32_t, m_LightType); z.id = g->id; memcpy(z.col, &LUZ(float, m_Color), 12); z.fuerza = LUZ(float, m_Intensity); z.volumen = mods.aire && LUZ(uint8_t, m_LightVolumeIntensityEnabled) ? LUZ(float, m_LightVolumeIntensity) : 0;
        z.dentro = LUZ(float, m_PointLightInnerRadius); z.fuera = LUZ(float, m_PointLightOuterRadius); z.borde = LUZ(float, m_ShapeLightFalloffSize); z.caida = LUZ(float, m_FalloffIntensity); z.nodo = g->nodo;
        if (LUZ(Obj *, m_LightCookieSprite) && ob(LUZ(Obj *, m_LightCookieSprite))->f_m_CachedPtr) z.img = (Imagen *)cosa(LUZ(Obj *, m_LightCookieSprite));
        if (Arr *a = (Arr *)LUZ(Obj *, m_ShapePath)) { auto &r = rutas[g->id]; if (r.first != a) { r.first = a; r.second.clear(); const float *f = (float *)a->d(); for (int i = 0; i < a->n; i++) { r.second.push_back(f[i * 3]); r.second.push_back(f[i * 3 + 1]); } } z.ruta = &r.second; }
        z.arriba = -(1 << 30);
        if (Arr *a = (Arr *)LUZ(Obj *, m_ApplyToSortingLayers)) for (int i = 0; i < a->n; i++) { z.capas.push_back(W->ordenDeCapa(((int32_t *)a->d())[i])); z.arriba = std::max(z.arriba, z.capas.back()); }
        p.luz.push_back(std::move(z));
    }
}

// Un perfil es una lista de ajustes; de cada uno interesa solo lo que marca como cambiado.
struct Ajuste { int que; float v[4]; };
static const std::vector<Ajuste> &perfil(Guion *g) {
    static std::map<std::pair<const Archivo *, int64_t>, std::vector<Ajuste>> hechos;
    Lector r = g->de->lector(g->datos);
    r.ref(); r.i32(); r.ref(); r.cadena(); r.salta(1); r.alinea(); r.salta(12);
    Ref q = r.ref(); Suelto *s = dynamic_cast<Suelto *>(W->cosa(g->de, q));
    static const std::vector<Ajuste> nada; if (!s) return nada;
    auto it = hechos.find({s->de, s->datos.desp}); if (it != hechos.end()) return it->second;
    auto &v = hechos[{s->de, s->datos.desp}];
    Lector p = s->de->lector(s->datos); p.ref(); p.i32(); p.ref(); p.cadena();
    for (int n = p.cuenta(12); n > 0; n--) {
        Suelto *c = dynamic_cast<Suelto *>(W->cosa(s->de, p.ref())); if (!c) continue;
        Lector l = c->de->lector(c->datos); l.ref(); l.i32(); l.ref(); l.cadena(); bool act = l.lee<uint8_t>(); l.alinea(); if (!act) continue;
        auto lee = [&](int que, int k) { bool s = l.lee<uint8_t>(); l.alinea(); Ajuste a{que, {}}; for (int i = 0; i < k; i++) a.v[i] = l.f(); if (s && que >= 0) v.push_back(a); };
        if (c->guion == "Bloom") { lee(0, 1); lee(1, 1); lee(2, 1); }
        else if (c->guion == "ColorAdjustments") { lee(3, 1); lee(4, 1); lee(5, 4); lee(6, 1); lee(7, 1); }
        else if (c->guion == "Vignette") { lee(8, 4); lee(-1, 2); lee(9, 1); lee(10, 1); }
        else if (c->guion == "ChromaticAberration") lee(11, 1);
        else if (c->guion == "FilmGrain") { lee(-1, 1); lee(12, 1); }
        if (l.mal) anota("AVISO: efecto %s mal leido", c->guion.c_str());
    }
    return v;
}
static Efectos mezclaEfectos(uint32_t capas) {
    static Clase *kVol = claseUnity("Volume");
    Efectos e; std::vector<std::pair<float, Guion *>> v;
    for (Guion *g : W->guiones) if (g->k == kVol && kVol && !g->rota && g->man && g->enc && g->nodo->visible && capas >> g->nodo->capa & 1) v.push_back({CAMPO(float, UnityEngine_Rendering_Volume, "UnityEngine.Rendering.Volume", priority, g->man), g});
    std::stable_sort(v.begin(), v.end(), [](auto &a, auto &b) { return a.first < b.first; });
    for (auto &x : v) {
        float w = std::min(1.f, CAMPO(float, UnityEngine_Rendering_Volume, "UnityEngine.Rendering.Volume", weight, x.second->man)); if (w <= 0) continue;
        for (const Ajuste &a : perfil(x.second)) {
            float *d[] = {&e.umbral, &e.brillo, &e.reparto, &e.expo, &e.contraste, e.filtro, &e.tono, &e.satura, e.vColor, &e.vFuerza, &e.vSuave, &e.cromo, &e.grano};
            for (int i = 0; i < (a.que == 5 || a.que == 8 ? 3 : 1); i++) d[a.que][i] += (a.v[i] - d[a.que][i]) * w;
        }
    }
    return e;
}
void juntaEfectos(Pintura &p) { p.efBaja = mezclaEfectos(1); p.efAlta = mezclaEfectos(1 | 1 << 15); for (Efectos *e : {&p.efBaja, &p.efAlta}) { if (!mods.brillo) e->brillo = 0; if (!mods.bordes) e->vFuerza = 0; } }
