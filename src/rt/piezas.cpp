// Fisica 2D sencilla (cajas rectas), etiquetas, orden de pintado y otras funciones sueltas de Unity que usa el combate.
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include <ctime>

#include "rt/motor_int.h"
#include "unity/polvo.h"

// ---- fisica: cuerpos con gravedad que chocan con suelo y paredes, y avisos de entrar y salir de una zona ----
static const float *cajaMundo(const Caja *c, float *r) {  // x0, y0, x1, y1
    Mat34 m = mundoDe(c->nodo->sitio);
    V3 a = punto(m, {c->centro[0] - c->lado[0] / 2, c->centro[1] - c->lado[1] / 2, 0}), b = punto(m, {c->centro[0] + c->lado[0] / 2, c->centro[1] + c->lado[1] / 2, 0});
    r[0] = std::min(a.x, b.x); r[1] = std::min(a.y, b.y); r[2] = std::max(a.x, b.x); r[3] = std::max(a.y, b.y);
    return r;
}
static Cuerpo *cuerpoDe(const Comp *c) { for (Sitio *s = c->nodo->sitio; s; s = s->padre) for (auto &x : s->nodo->comps) if (x->clase == 50 && !x->rota) return (Cuerpo *)x.get(); return nullptr; }
static void avisa(const char *n, Caja *a, Cuerpo *ca, Caja *b) {
    if (a->rota || b->rota) return;
    Obj *o = man(b);
    mandaNombre(a->nodo, n, o);
    if (ca && !ca->rota && ca->nodo != a->nodo) mandaNombre(ca->nodo, n, o);
}
void fisica(float dt) {
    struct F { Caja *c; Cuerpo *b; float r[4]; };
    std::vector<F> v;
    for (Comp *c : W->deClase(61)) if (c->enc && c->nodo->visible && !c->rota) v.push_back({(Caja *)c, cuerpoDe(c), {}});
    for (Comp *c : W->deClase(50)) {
        Cuerpo *b = (Cuerpo *)c;
        if (b->rota || !b->nodo->visible || b->tipo == 2) continue;
        if (!b->tipo) {
            b->vel[0] += b->fuerza[0] / b->masa * dt; b->vel[1] += (b->fuerza[1] / b->masa - 10 * b->grav) * dt;
            float k = 1 / (1 + dt * b->freno); b->vel[0] *= k; b->vel[1] *= k;
        }
        b->fuerza[0] = b->fuerza[1] = 0;
        if (b->vel[0] == 0 && b->vel[1] == 0) continue;
        Mat34 m = mundoDe(b->nodo->sitio);
        float p[3] = {m.m[3] + b->vel[0] * dt, m.m[7] + b->vel[1] * dt, m.m[11]};
        if (!b->tipo) for (F &f : v) if (f.b == b && !f.c->gatillo) {
            cajaMundo(f.c, f.r);
            for (int eje : {1, 0}) for (F &g : v) if (g.b != b && !g.c->gatillo && (!g.b || g.b->tipo) && W->chocan(f.c->nodo->capa, g.c->nodo->capa)) {
                cajaMundo(g.c, g.r);
                float d[2] = {p[0] - m.m[3], p[1] - m.m[7]}, x0 = f.r[0] + d[0], x1 = f.r[2] + d[0], y0 = f.r[1] + d[1], y1 = f.r[3] + d[1];
                if (x1 <= g.r[0] || x0 >= g.r[2] || y1 <= g.r[1] || y0 >= g.r[3]) continue;
                float h[2] = {(x0 + x1) < (g.r[0] + g.r[2]) ? g.r[0] - x1 : g.r[2] - x0, (y0 + y1) < (g.r[1] + g.r[3]) ? g.r[1] - y1 : g.r[3] - y0};
                if ((std::fabs(h[0]) < std::fabs(h[1]) ? 0 : 1) != eje) continue;
                p[eje] += h[eje];
                float &vn = b->vel[eje];
                if (vn * h[eje] < 0) { vn = std::fabs(vn) > 1 ? -vn * b->bote : 0; float &vt = b->vel[1 - eje], q = b->roce * 10 * dt; if (eje == 1) vt = vt > q ? vt - q : vt < -q ? vt + q : 0; }
            }
        }
        n_UnityEngine_Transform_set_position_Injected(man(b->nodo->sitio), (iptr)p);
    }
    static std::map<std::pair<int32_t, int32_t>, std::pair<Caja *, Caja *>> dentro;
    std::map<std::pair<int32_t, int32_t>, std::pair<Caja *, Caja *>> ahora;
    for (F &f : v) cajaMundo(f.c, f.r);
    std::vector<std::pair<F, F>> entra, sigue;
    for (size_t i = 0; i < v.size(); i++) for (size_t j = i + 1; j < v.size(); j++) {
        F &a = v[i], &b = v[j];
        if ((!a.c->gatillo && !b.c->gatillo) || (!a.b && !b.b) || (a.b && a.b == b.b) || !W->chocan(a.c->nodo->capa, b.c->nodo->capa)) continue;
        if (a.r[2] < b.r[0] || a.r[0] > b.r[2] || a.r[3] < b.r[1] || a.r[1] > b.r[3]) continue;
        auto k = std::make_pair(a.c->id, b.c->id);
        ahora[k] = {a.c, b.c};
        (dentro.count(k) ? sigue : entra).push_back({a, b});
    }
    std::set<const Comp *> vivas;
    for (Comp *c : W->deClase(61)) if (!c->rota) vivas.insert(c);
    auto antes = std::move(dentro);
    dentro = std::move(ahora);
    for (auto &x : antes) if (!dentro.count(x.first) && vivas.count(x.second.first) && vivas.count(x.second.second)) {
        Caja *a = x.second.first, *b = x.second.second;
        avisa("OnTriggerExit2D", a, cuerpoDe(a), b); avisa("OnTriggerExit2D", b, cuerpoDe(b), a);
    }
    for (auto &x : entra) { avisa("OnTriggerEnter2D", x.first.c, x.first.b, x.second.c); avisa("OnTriggerEnter2D", x.second.c, x.second.b, x.first.c); }
    for (auto &x : sigue) { avisa("OnTriggerStay2D", x.first.c, x.first.b, x.second.c); avisa("OnTriggerStay2D", x.second.c, x.second.b, x.first.c); }
}
static Cuerpo *cue(Obj *o) { return (Cuerpo *)comp(o); }
void n_UnityEngine_Rigidbody2D_AddForce_Injected(Obj *o, iptr f, int32_t modo) { Cuerpo *b = cue(o); if (modo) { b->vel[0] += v2(f).x / b->masa; b->vel[1] += v2(f).y / b->masa; } else { b->fuerza[0] += v2(f).x; b->fuerza[1] += v2(f).y; } }
void n_UnityEngine_Rigidbody2D_get_velocity_Injected(Obj *o, iptr r) { v2(r) = *(V2 *)cue(o)->vel; }
void n_UnityEngine_Rigidbody2D_set_velocity_Injected(Obj *o, iptr v) { *(V2 *)cue(o)->vel = v2(v); }
void n_UnityEngine_Rigidbody2D_set_bodyType(Obj *o, int32_t v) { cue(o)->tipo = v; }
int32_t n_UnityEngine_Rigidbody2D_get_bodyType(Obj *o) { return cue(o)->tipo; }
Obj *n_UnityEngine_Collider2D_get_attachedRigidbody(Obj *o) { return man(cuerpoDe(comp(o))); }
void n_UnityEngine_Collider2D_set_offset_Injected(Obj *o, iptr v) { Caja *c = (Caja *)comp(o); c->centro[0] = v2(v).x; c->centro[1] = v2(v).y; }
Obj *n_UnityEngine_Collider_get_attachedRigidbody(Obj *) { return nullptr; }
uint8_t n_UnityEngine_Collider_get_enabled(Obj *o) { return comp(o)->enc; }
void n_UnityEngine_Collider_get_bounds_Injected(Obj *o, iptr r) {
    Caja *c = (Caja *)comp(o); Mat34 m = mundoDe(c->nodo->sitio); V3 p = punto(m, {c->centro[0], c->centro[1], c->centro[2]}), e = escalaDe(c->nodo->sitio);
    ((V3 *)r)[0] = p; ((V3 *)r)[1] = {std::fabs(e.x * c->lado[0]) / 2, std::fabs(e.y * c->lado[1]) / 2, std::fabs(e.z * c->lado[2]) / 2};
}

// ---- etiquetas y busquedas ----
uint8_t n_UnityEngine_GameObject_CompareTag(Obj *o, Obj *t) { return nodo(o)->etiqueta == W->etiqueta(texto_de(t)); }
Obj *n_UnityEngine_GameObject_get_tag(Obj *o) { return cad_de(W->nombreEtiqueta(nodo(o)->etiqueta).c_str()); }
void n_UnityEngine_GameObject_set_tag(Obj *o, Obj *t) { nodo(o)->etiqueta = std::max(0, W->etiqueta(texto_de(t))); }
Obj *n_UnityEngine_GameObject_Find(Obj *n) {
    std::string s = texto_de(n);
    size_t b = s.rfind('/'); std::string u = b == std::string::npos ? s : s.substr(b + 1);
    for (auto &x : W->nodos) if (x->visible && !x->rota && x->nombre == u) {
        std::string r = x->nombre;
        if (b != std::string::npos) for (Sitio *p = x->sitio->padre; p && r != s; p = p->padre) r = p->nodo->nombre + "/" + r;
        if (r == s || "/" + r == s) return man(x.get());
    }
    return nullptr;
}

// ---- giros ----
void n_UnityEngine_Transform_set_rotation_Injected(Obj *o, iptr v) { Sitio *s = sitio(o); V4 q = v4(v); if (s->padre) { V4 p = giroDe(s->padre); q = qpor({-p.x, -p.y, -p.z, p.w}, q); } memcpy(s->giro, &q, 16); }
int32_t n_UnityEngine_Transform_GetSiblingIndex(Obj *o) { Sitio *s = sitio(o); if (s->padre) for (size_t i = 0; i < s->padre->hijos.size(); i++) if (s->padre->hijos[i] == s) return (int)i; return 0; }
static void moverHermano(Sitio *s, int i) {
    if (!s->padre) return;
    auto &h = s->padre->hijos;
    h.erase(std::remove(h.begin(), h.end(), s), h.end());
    h.insert(h.begin() + std::min((int)h.size(), std::max(0, i)), s);
    mandaRama(s->padre->nodo, M_HIJOS, false);
}
void n_UnityEngine_Transform_SetSiblingIndex(Obj *o, int32_t i) { moverHermano(sitio(o), i); }
void n_UnityEngine_Transform_SetAsLastSibling(Obj *o) { moverHermano(sitio(o), 1 << 20); }
void n_UnityEngine_Quaternion_AngleAxis_Injected(float a, iptr e, iptr r) { V3 v = v3(e); float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); if (!(l > 0)) { v4(r) = {0, 0, 0, 1}; return; } a *= 3.14159265f / 360; float s = std::sin(a) / l; v4(r) = {v.x * s, v.y * s, v.z * s, std::cos(a)}; }
void n_UnityEngine_Quaternion_Inverse_Injected(iptr q, iptr r) { V4 a = v4(q); v4(r) = {-a.x, -a.y, -a.z, a.w}; }
void n_UnityEngine_Quaternion_FromToRotation_Injected(iptr a, iptr b, iptr r) {
    V3 u = v3(a), v = v3(b); float n = std::sqrt((u.x * u.x + u.y * u.y + u.z * u.z) * (v.x * v.x + v.y * v.y + v.z * v.z)), d = u.x * v.x + u.y * v.y + u.z * v.z;
    V4 q{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x, n + d};
    if (q.w < 1e-6f * n) q = std::fabs(u.x) > std::fabs(u.z) ? V4{-u.y, u.x, 0, 0} : V4{0, -u.z, u.y, 0};
    float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w); if (!(l > 0)) { v4(r) = {0, 0, 0, 1}; return; }
    v4(r) = {q.x / l, q.y / l, q.z / l, q.w / l};
}
void n_UnityEngine_Quaternion_Internal_ToEulerRad_Injected(iptr p, iptr r) {
    V4 q = v4(p); float s = 2 * (q.w * q.x - q.y * q.z);
    if (s > 0.99999f || s < -0.99999f) { v3(r) = {s > 0 ? 1.5707963f : -1.5707963f, (s > 0 ? 2 : -2) * std::atan2(q.y, q.x), 0}; if (v3(r).y < 0) v3(r).y += 6.2831853f; return; }
    v3(r) = {std::asin(s), std::atan2(2 * (q.w * q.y + q.z * q.x), 1 - 2 * (q.x * q.x + q.y * q.y)), std::atan2(2 * (q.w * q.z + q.x * q.y), 1 - 2 * (q.z * q.z + q.x * q.x))};
}
void n_UnityEngine_Transform_RotateAroundInternal_Injected(Obj *o, iptr e, float a) {
    V3 v = v3(e); float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); if (!(l > 0)) return;
    float s = std::sin(a / 2) / l; V4 q = qpor({v.x * s, v.y * s, v.z * s, std::cos(a / 2)}, giroDe(sitio(o)));
    n_UnityEngine_Transform_set_rotation_Injected(o, (iptr)&q);
}

// ---- como se pinta cada pieza ----
static Pinta *pin(Obj *o) { return (Pinta *)comp(o); }
static bool pintable(Obj *o) { int c = comp(o)->clase; return c == 212 || c == 96 || c == 199 || c == 331; }
int32_t n_UnityEngine_Renderer_get_sortingOrder(Obj *o) { return pintable(o) ? pin(o)->orden : 0; }
void n_UnityEngine_Renderer_set_sortingOrder(Obj *o, int32_t v) { if (pintable(o)) pin(o)->orden = v; }
int32_t n_UnityEngine_Renderer_get_sortingLayerID(Obj *o) { return pintable(o) ? pin(o)->capaId : 0; }
void n_UnityEngine_Renderer_set_sortingLayerID(Obj *o, int32_t v) { if (pintable(o)) { pin(o)->capaId = v; pin(o)->capaOrden = W->ordenDeCapa(v); } }
void n_UnityEngine_Renderer_set_sortingLayerName(Obj *o, Obj *n) { n_UnityEngine_Renderer_set_sortingLayerID(o, W->capaPorNombre(texto_de(n))); }
Obj *n_UnityEngine_Renderer_GetSharedMaterial(Obj *o) { return pintable(o) && pin(o)->mat ? man(pin(o)->mat) : man(W->materialUI()); }
void n_UnityEngine_Renderer_SetMaterial(Obj *o, Obj *m) { if (pintable(o)) { pin(o)->mat = (Material *)cosaONada(m); pin(o)->matPropio = false; } }
Obj *n_UnityEngine_Renderer_GetMaterial(Obj *o) {  // cada pieza recibe su copia, como en Unity
    if (!pintable(o) || !pin(o)->mat) return man(W->materialUI());
    Pinta *p = pin(o);
    if (!p->matPropio) { auto m = std::make_unique<Material>(*p->mat); m->man = nullptr; p->mat = W->anade(std::move(m)); p->matPropio = true; }
    return man(p->mat);
}
Obj *n_UnityEngine_Renderer_GetMaterialArray(Obj *o) { Arr *a = (Arr *)nuevo_arr(claseLista(claseUnity("Material")), 1); a->o()[0] = n_UnityEngine_Renderer_GetMaterial(o); return a; }
uint8_t n_UnityEngine_TrailRenderer_get_emitting(Obj *o) { return ((Estela *)comp(o))->emite; }
void n_UnityEngine_TrailRenderer_set_emitting(Obj *o, uint8_t v) { ((Estela *)comp(o))->emite = v; }
void n_UnityEngine_AudioSource_set_minDistance(Obj *, float) {}

// ---- azar ----
float n_UnityEngine_Random_Range__r4_r4(float a, float b);
void n_UnityEngine_Random_GetRandomUnitCircle(iptr r) { float a = n_UnityEngine_Random_Range__r4_r4(0, 6.2831853f), d = std::sqrt(n_UnityEngine_Random_Range__r4_r4(0, 1)); v2(r) = {std::cos(a) * d, std::sin(a) * d}; }
void n_UnityEngine_Random_get_insideUnitSphere_Injected(iptr r) { V3 v; do v = {n_UnityEngine_Random_Range__r4_r4(-1, 1), n_UnityEngine_Random_Range__r4_r4(-1, 1), n_UnityEngine_Random_Range__r4_r4(-1, 1)}; while (v.x * v.x + v.y * v.y + v.z * v.z > 1); v3(r) = v; }

// ---- interfaz ----
uint8_t n_UnityEngine_RectTransformUtility_PointInRectangle_Injected(iptr p, Obj *o, Obj *, iptr) { V3 q = punto(inversa(mundoDe(sitio(o))), {v2(p).x, v2(p).y, 0}); Sitio *s = sitio(o); float x = q.x + s->piv[0] * s->tam[0], y = q.y + s->piv[1] * s->tam[1]; return x >= 0 && y >= 0 && x <= s->tam[0] && y <= s->tam[1]; }
void n_UnityEngine_RectTransformUtility_PixelAdjustPoint_Injected(iptr p, Obj *, Obj *, iptr r) { v2(r) = v2(p); }
void n_UnityEngine_CanvasRenderer_EnableRectClipping_Injected(Obj *o, iptr r) { Pintor *p = (Pintor *)comp(o); memcpy(p->recorte, (void *)r, 16); p->recorta = true; }
void n_UnityEngine_CanvasRenderer_DisableRectClipping(Obj *o) { ((Pintor *)comp(o))->recorta = false; }
void n_UnityEngine_CanvasRenderer_set_clippingSoftness_Injected(Obj *, iptr) {}
uint8_t n_UnityEngine_CanvasRenderer_get_hasMoved(Obj *) { return 1; }
void n_UnityEngine_CanvasRenderer_set_hasPopInstruction(Obj *, uint8_t) {}
void n_UnityEngine_CanvasRenderer_SetPopMaterial(Obj *, Obj *, int32_t) {}

// ---- contorno de una imagen: siempre su rectangulo ----
static Obj *lista2(const V2 *v) { Arr *a = (Arr *)nuevo_arr(claseLista(claseUnity("Vector2")), 4); memcpy(a->d(), v, 32); return a; }
Obj *n_UnityEngine_Sprite_get_vertices(Obj *o) { const Imagen *s = (Imagen *)cosa(o); float x = (s->tdesp[0] - s->pivote[0] * s->rect[2]) / s->ppu, y = (s->tdesp[1] - s->pivote[1] * s->rect[3]) / s->ppu, a = x + s->trect[2] / s->ppu, b = y + s->trect[3] / s->ppu; V2 v[4] = {{x, y}, {a, y}, {a, b}, {x, b}}; return lista2(v); }
Obj *n_UnityEngine_Sprite_get_uv(Obj *o) { const Imagen *s = (Imagen *)cosa(o); float w = (float)s->tex->ancho, h = (float)s->tex->alto, x = s->trect[0] / w, y = s->trect[1] / h, a = x + s->trect[2] / w, b = y + s->trect[3] / h; V2 v[4] = {{x, y}, {a, y}, {a, b}, {x, b}}; return lista2(v); }
Obj *n_UnityEngine_Sprite_get_triangles(Obj *) { static const uint16_t t[6] = {0, 1, 2, 0, 2, 3}; Arr *a = (Arr *)nuevo_arr(claseLista(&K_System_UInt16), 6); memcpy(a->d(), t, 12); return a; }

uint8_t n_UnityEngine_Transform_IsChildOf(Obj *o, Obj *p) { Sitio *a = (Sitio *)cosa(nn(p)); for (Sitio *s = (Sitio *)cosa(nn(o)); s; s = s->padre) if (s == a) return 1; return 0; }

uint32_t n_Interop_BCrypt_BCryptGenRandom(iptr, iptr p, int32_t n, int32_t) { static uint32_t h = (uint32_t)hora() | 1; for (int i = 0; i < n; i++) { h ^= h << 13; h ^= h >> 17; h ^= h << 5; ((uint8_t *)p)[i] = (uint8_t)(h >> 11); } return 0; }  // solo siembra tablas internas

// Quita las marcas <...> de un texto (el original usa expresiones regulares).
Obj *n_Utils_TextUitls_StripStringOfTMPRichTextTags(Obj *s) {
    std::string t = texto_de(nn(s)), r;
    for (size_t i = 0; i < t.size();) { size_t j = t[i] == '<' ? t.find('>', i) : std::string::npos; if (j != std::string::npos && t.find('\n', i) > j) i = j + 1; else r += t[i++]; }
    return cad_de(r.c_str());
}

// Sin Steam: los logros ya quedan en la partida como misiones; aqui solo se evita la llamada.
uint8_t n_Steamworks_SteamUserStats_GetAchievement(Obj *, iptr r) { *(uint8_t *)r = 1; return 1; }
