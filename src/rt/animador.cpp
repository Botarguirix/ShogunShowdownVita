// Animator: hace avanzar la maquina de estados de cada pieza y mueve sus propiedades.
#include <algorithm>
#include <cmath>

#include "rt/motor_int.h"
#include "unity/animacion.h"

struct Pista {  // una propiedad que mueve este Animator: donde esta, su valor de reposo y su curva en cada clip
    int clase, tipo, n; uint32_t prop; bool imagen;
    Cosa *que; Nodo *nodo;
    float reposo[4]; Imagen *imgReposo;
    std::vector<std::pair<const Clip *, int>> curvas;
};
void n_UnityEngine_GameObject_SetActive(Obj *o, uint8_t v);
void n_UnityEngine_Behaviour_set_enabled(Obj *o, uint8_t v);
static const uint32_t kR = 2526845255u, kG = 4215373228u, kB = 2334886179u, kA = 304273561u;
static uint32_t C(const char *s) { return crc32(s); }

static float *campoGuion(Guion *g, uint32_t p) {
    if (!g->man) return nullptr;
    Obj *o = (Obj *)g->man;
    static Clase *kGraf = claseUnity("Graphic"), *kLuz = claseUnity("Light2D"), *kVol = claseUnity("Volume");
    static const uint32_t f[4] = {C("m_fontColor.r"), C("m_fontColor.g"), C("m_fontColor.b"), C("m_fontColor.a")};
    int i = p == kR ? 0 : p == kG ? 1 : p == kB ? 2 : p == kA ? 3 : -1;
    if (i >= 0 && es(o, kGraf)) return &CAMPO(float, UnityEngine_UI_Graphic, "UnityEngine.UI.Graphic", m_Color, o) + i;
    for (int k = 0; k < 4; k++) if (p == f[k] && es(o, &K_TMPro_TMP_Text)) return &CAMPO(float, TMPro_TMP_Text, "TMPro.TMP_Text", m_fontColor, o) + k;
    if (es(o, kLuz) && p == C("m_Intensity")) return &CAMPO(float, UnityEngine_Rendering_Universal_Light2D, "UnityEngine.Rendering.Universal.Light2D", m_Intensity, o);
    if (es(o, kVol) && p == C("weight")) return &CAMPO(float, UnityEngine_Rendering_Volume, "UnityEngine.Rendering.Volume", weight, o);
    return nullptr;
}
static float *campo(const Pista &p) {  // numeros que se leen y escriben tal cual
    static const uint32_t apx = C("m_AnchoredPosition.x"), apy = C("m_AnchoredPosition.y"), alfa = C("m_Alpha"), sy = C("m_Size.y"), sx = C("m_Size.x"), ritmo = C("EmissionModule.rateOverTime.scalar"), veloc = C("simulationSpeed");
    switch (p.clase) {
        case 4: return p.prop == 1 ? ((Sitio *)p.que)->pos : p.prop == 2 ? ((Sitio *)p.que)->giro : p.prop == 3 ? ((Sitio *)p.que)->esc : nullptr;
        case 224: return p.prop == apx ? &((Sitio *)p.que)->ancPos[0] : p.prop == apy ? &((Sitio *)p.que)->ancPos[1] : nullptr;
        case 212: { Dibujable *d = (Dibujable *)p.que; return p.prop == kR ? d->color : p.prop == kG ? d->color + 1 : p.prop == kB ? d->color + 2 : p.prop == kA ? d->color + 3 : p.prop == sx ? d->tam : p.prop == sy ? d->tam + 1 : nullptr; }
        case 225: return p.prop == alfa ? &((Grupo *)p.que)->alfa : nullptr;
        case 198: return p.prop == ritmo ? ritmoPolvo(p.que) : p.prop == veloc ? velPolvo(p.que) : nullptr;
        case 114: return campoGuion((Guion *)p.que, p.prop);
    }
    return nullptr;
}
static bool esEncendido(const Pista &p) { static const uint32_t e = C("m_Enabled"), i = C("m_Interactable"), b = C("m_BlocksRaycasts"), em = C("EmissionModule.enabled"); return p.prop == e || p.prop == i || p.prop == b || p.prop == em; }
static bool *si(const Pista &p) {
    static const uint32_t i = C("m_Interactable"), b = C("m_BlocksRaycasts");
    if (p.clase == 225 && p.prop == i) return &((Grupo *)p.que)->inter;
    if (p.clase == 225 && p.prop == b) return &((Grupo *)p.que)->bloquea;
    if (p.clase == 198) return emitePolvo(p.que);
    return &((Comp *)p.que)->enc;
}
static void lee(Pista &p) {
    if (p.imagen) { p.imgReposo = ((Dibujable *)p.que)->img; return; }
    if (p.clase == 1) { p.reposo[0] = p.nodo->activo; return; }
    if (p.clase == 4 && p.prop == 4) { n_UnityEngine_Quaternion_Internal_ToEulerRad_Injected((iptr)((Sitio *)p.que)->giro, (iptr)p.reposo); for (int i = 0; i < 3; i++) p.reposo[i] *= 57.29578f; return; }
    if (esEncendido(p)) { p.reposo[0] = *si(p); return; }
    if (const float *f = campo(p)) memcpy(p.reposo, f, p.n * 4);
}
static void escribe(const Pista &p, const float *v, Imagen *img) {
    if (p.que->rota) return;
    if (p.imagen) { ((Dibujable *)p.que)->img = img; return; }
    if (p.clase == 1) { if (p.nodo->activo != (v[0] > 0.5f)) n_UnityEngine_GameObject_SetActive(man(p.nodo), v[0] > 0.5f); return; }
    if (p.clase == 4 && p.prop == 4) { V3 e{v[0] * 0.017453293f, v[1] * 0.017453293f, v[2] * 0.017453293f}; n_UnityEngine_Quaternion_Internal_FromEulerRad_Injected((iptr)&e, (iptr)((Sitio *)p.que)->giro); return; }
    if (esEncendido(p)) { bool *b = si(p), x = v[0] > 0.5f; if (*b != x) { if (p.clase == 114) n_UnityEngine_Behaviour_set_enabled((Obj *)p.que->man, x); else *b = x; } return; }
    float *f = campo(p);
    if (!f || !memcmp(f, v, p.n * 4)) return;
    memcpy(f, v, p.n * 4);
    if (p.clase == 4 && p.prop == 1) desdePos((Sitio *)p.que);
    else if (p.clase == 224) recalcula((Sitio *)p.que);
    else if (p.clase == 114) manda((Guion *)p.que, M_ANIMADO);
}

static void rutas(Nodo *n, const std::string &r, std::vector<std::pair<uint32_t, Nodo *>> &v) {
    v.push_back({crc32(r), n});
    for (Sitio *h : n->sitio->hijos) rutas(h->nodo, r.empty() ? h->nodo->nombre : r + "/" + h->nodo->nombre, v);
}
static void enlaza(Animador *a) {
    a->enlazado = true;
    std::vector<std::pair<uint32_t, Nodo *>> r;
    rutas(a->nodo, "", r);
    for (auto &e : a->c->estados) if (const Clip *c = a->clip(e.clip)) for (auto &x : c->enlaces) {
        Nodo *n = nullptr;
        for (auto &y : r) if (y.first == x.ruta) { n = y.second; break; }
        if (!n) continue;
        Cosa *q = nullptr;
        if (x.clase == 1) q = n;
        else if (x.clase == 4 || x.clase == 224) q = n->sitio;
        else for (auto &k : n->comps) if (k->clase == x.clase && !k->rota && (x.clase != 114 || k->nombre == x.guion)) { q = k.get(); break; }
        if (!q) continue;
        Pista *p = nullptr;
        for (auto &z : a->pistas) if (z->que == q && z->prop == x.prop && z->clase == x.clase) p = z.get();
        if (!p) {
            auto u = std::make_shared<Pista>(); p = u.get();
            p->clase = x.clase; p->tipo = x.tipo; p->n = x.n; p->prop = x.prop; p->imagen = x.imagen; p->que = q; p->nodo = n; p->imgReposo = nullptr; memset(p->reposo, 0, 16);
            if (!x.imagen && x.clase != 1 && !(x.clase == 4 && x.prop == 4) && !esEncendido(*p) && !campo(*p)) { static std::vector<uint32_t> d; if (std::find(d.begin(), d.end(), x.prop) == d.end()) { d.push_back(x.prop); anota("SIN HACER: la animacion %s mueve una propiedad desconocida (%d, %u)", c->nombre.c_str(), x.clase, (unsigned)x.prop); } continue; }
            a->pistas.push_back(std::move(u));
        }
        bool ya = false; for (auto &z : p->curvas) ya |= z.first == c;
        if (!ya) p->curvas.push_back({c, x.ini});
    }
}
static float dura(Animador *a, int e) { if (e < 0) return 1; const Clip *c = a->clip(a->c->estados[e].clip); return c && c->dura > 0 ? c->dura : 1; }
static float ritmo(Animador *a, int e) { const Estado &s = a->c->estados[e]; return s.vel * (s.parVel >= 0 ? a->par[s.parVel] : 1); }
static void llamaGuiones(Animador *a, int e, bool entra) {
    if (e < 0 || a->rota) return;
    auto &g = a->c->estados[e].guiones;
    if (g.empty()) return;
    V_UnityEngine_AnimatorStateInfo i; memset((void *)&i, 0, sizeof i);
    i.f_m_FullPath = a->c->estados[e].ruta; i.f_m_Name = a->c->estados[e].nombre; i.f_m_Length = dura(a, e); i.f_m_Speed = i.f_m_SpeedMultiplier = 1; i.f_m_NormalizedTime = (e == a->sig ? a->tSig : a->t) / dura(a, e);
    Obj *o = man(a);
    for (Cosa *c : g) if (Obj *b = man(c)) motorProtege(b->k->nombre, [&] { (entra ? x_entraEstado : x_saleEstado)(b, o, i, 0); });
}
static void arranca(Animador *a) {
    a->listo = true;
    a->par.clear(); for (auto &p : a->c->pars) a->par.push_back(p.valor);
    a->sig = -1; a->t = a->tSig = 0; a->estado = a->c->inicial; a->nuevo = true;
    if (!a->enlazado) enlaza(a);
    for (auto &p : a->pistas) if (!p->que->rota) lee(*p);
}
static Animador *vivoAnim(Obj *o) {  // un Animator apagado no atiende ordenes
    Animador *a = (Animador *)comp(o);
    if (!a->c || !a->enc || !a->nodo->visible || a->c->estados.empty()) return nullptr;
    if (!a->listo) arranca(a);
    return a;
}
static bool cumple(Animador *a, const std::vector<Cond> &v) {
    for (auto &c : v) {
        if (c.par < 0) return false;
        float x = a->par[c.par];
        bool ok = c.modo == 1 ? x != 0 : c.modo == 2 ? x == 0 : c.modo == 3 ? x > c.umbral : c.modo == 4 ? x < c.umbral : c.modo == 6 ? x == c.umbral : c.modo == 7 ? x != c.umbral : false;
        if (!ok) return false;
    }
    return true;
}
static int destino(Animador *a, uint32_t d) {
    for (int n = 0; d >= 30000 && n < 8; n++) {
        size_t i = d - 30000;
        if (i >= a->c->selectores.size()) return a->c->inicial;
        uint32_t s = 30000;
        for (auto &p : a->c->selectores[i]) if (cumple(a, p.cond)) { s = p.dest; break; }
        d = s;
    }
    return d < a->c->estados.size() ? (int)d : a->c->inicial;
}
static void mira(Animador *a, const char *q, int d);
static void sucesos(Animador *a, int e, float de, float hasta, bool primera) {
    const Clip *c = e < 0 ? nullptr : a->clip(a->c->estados[e].clip);
    if (!c || c->sucesos.empty()) return;
    float l = c->dura > 0 ? c->dura : 1;
    int k0 = c->bucle ? (int)std::floor(de / l) : 0, k1 = c->bucle ? (int)std::floor(hasta / l) : 0;
    for (int k = k0; k <= k1 && k < k0 + 4; k++) for (auto &s : c->sucesos) {
        float t = std::min(s.t, l) + k * l;
        if ((t > de || (primera && t == de)) && t <= hasta) {
            if (a->rota || a->nodo->rota) return;
            mira(a, s.nombre.c_str(), e);
            mandaNombre(a->nodo, s.nombre, s.texto.empty() ? nullptr : cad_de(s.texto.c_str()));
        }
    }
}
static const Paso *busca(Animador *a, const std::vector<Paso> &v, bool todos, float de, float hasta, float l) {
    for (auto &p : v) {
        if (p.tieneSal) {
            float s = p.sal * l; bool pasa = false;
            if (p.sal >= 1) pasa = p.cond.empty() ? hasta >= s : de < s && hasta >= s;
            else for (int k = std::max(0, (int)std::floor(de / l)); k <= (int)std::floor(hasta / l) && !pasa; k++) pasa = de < s + k * l && hasta >= s + k * l;
            if (!pasa) continue;
        } else if (p.cond.empty()) continue;
        if (!cumple(a, p.cond)) continue;
        if (todos && !p.aSi && destino(a, p.dest) == a->estado) continue;
        return &p;
    }
    return nullptr;
}
static void aplica(Animador *a) {
    const Clip *c = a->clip(a->c->estados[a->estado].clip), *d = a->sig >= 0 ? a->clip(a->c->estados[a->sig].clip) : nullptr;
    auto tiempo = [](const Clip *k, float t) { return !k ? 0 : k->bucle && k->dura > 0 ? t - std::floor(t / k->dura) * k->dura : std::min(t, k->dura); };
    float tc = tiempo(c, a->t), td = tiempo(d, a->tSig), m = a->sig >= 0 ? a->dura > 0 ? std::min(1.f, a->mezcla / a->dura) : 1 : 0;
    for (size_t i = 0; i < a->pistas.size(); i++) {
        const Pista &p = *a->pistas[i];
        float v[4], w[4]; Imagen *im = p.imgReposo;
        auto saca = [&](const Clip *k, float t, float *x, Imagen **g) {
            memcpy(x, p.reposo, 16);
            for (auto &q : p.curvas) if (q.first == k) { if (p.imagen) { int n = (int)std::lround(k->valor(q.second, t)); *g = n >= 0 && n < (int)k->imagenes.size() ? k->imagenes[n] : nullptr; } else for (int j = 0; j < p.n; j++) x[j] = k->valor(q.second + j, t); return; }
        };
        saca(c, tc, v, &im);
        if (a->sig >= 0) { Imagen *g = p.imgReposo; saca(d, td, w, &g); if (m >= 0.5f) im = g; for (int j = 0; j < p.n; j++) v[j] += (w[j] - v[j]) * m; }
        if (p.clase == 4 && p.prop == 2) { float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3]); if (l > 0) for (float &x : v) x /= l; }
        escribe(p, v, im);
        if (a->rota || !a->listo) return;
    }
}
static void mira(Animador *a, const char *q, int d) {  // ANIMA=nombre: cuenta los cambios de estado
    static const char *f = getenv("ANIMA"); if (!f || a->nodo->nombre.find(f) == std::string::npos) return;
    auto n = [&](int e) { const Clip *c = e < 0 ? nullptr : a->clip(a->c->estados[e].clip); return c ? c->nombre.c_str() : "-"; };
    std::string s; for (size_t i = 0; i < a->par.size(); i++) s += " " + std::to_string((int)a->par[i]); anota("ANIMA %s: %s %d %s -> %d %s |%s", a->nodo->nombre.c_str(), q, a->estado, n(a->estado), d, n(d), s.c_str());
}
static void avanza(Animador *a, float dt) {
    bool nueva = a->nuevo;
    if (a->nuevo) { a->nuevo = false; dt = 0; llamaGuiones(a, a->estado, true); }
    float de = a->t, hasta = de + dt * ritmo(a, a->estado);
    for (int vueltas = 0; vueltas < 4; vueltas++) {
        if (a->sig >= 0) {  // a medias entre dos estados
            float de2 = a->tSig;
            a->t = hasta; a->tSig += dt * ritmo(a, a->sig); a->mezcla += dt;
            sucesos(a, a->estado, de, a->t, nueva); if (a->rota || !a->listo) return;
            sucesos(a, a->sig, de2, a->tSig, false); if (a->rota || !a->listo) return;
            if (a->mezcla < a->dura) break;
            int viejo = a->estado; float tv = a->t;
            a->estado = a->sig; a->t = a->tSig; a->sig = -1;
            (void)tv; llamaGuiones(a, viejo, false);
            break;
        }
        float l = dura(a, a->estado);
        const Paso *p = busca(a, a->c->todos, true, de, hasta, l);
        if (!p) p = busca(a, a->c->estados[a->estado].pasos, false, de, hasta, l);
        if (!p) { a->t = hasta; sucesos(a, a->estado, de, hasta, nueva); break; }
        float corte = p->tieneSal ? std::min(hasta, std::max(de, (p->sal < 1 ? std::floor(de / l) + p->sal + (std::floor(de / l) + p->sal < de / l ? 1 : 0) : p->sal) * l)) : de;
        mira(a, "cambia", destino(a, p->dest));
        for (auto &k : p->cond) if (a->c->pars[k.par].tipo == 9) a->par[k.par] = 0;
        int viejo = a->estado, d = destino(a, p->dest);
        float sobra = std::max(0.f, hasta - corte), l2 = dura(a, d);
        a->t = corte; sucesos(a, viejo, de, corte, nueva); if (a->rota || !a->listo) return;
        nueva = true;
        float dm = p->fija ? p->dura : p->dura * l;
        if (dm > 0) { a->sig = d; a->tSig = p->desf * l2; a->mezcla = 0; a->dura = dm; llamaGuiones(a, d, true); if (a->rota || !a->listo) return; de = corte; dt = 0; hasta = corte; continue; }
        a->sig = d; a->tSig = p->desf * l2; llamaGuiones(a, d, true);
        a->sig = -1;
        if (a->rota || !a->listo) return;
        llamaGuiones(a, viejo, false);
        if (a->rota || !a->listo) return;
        a->estado = d; de = p->desf * l2; hasta = de + sobra; a->t = de; dt = sobra;
    }
}
void animaciones(float dt) {
    auto v = W->deClase(95);
    for (Comp *x : v) {
        Animador *a = (Animador *)x;
        if (a->rota || !a->c || a->c->estados.empty()) continue;
        if (!a->enc || !a->nodo->visible) { a->listo = false; continue; }
        if (!a->listo) arranca(a);
        avanza(a, a->tiempoReal ? motorPasoReal : dt);
        if (!a->rota && a->listo && a->nodo->visible) aplica(a);
    }
}
static int parDe(Animador *a, Obj *n) { std::string s = texto_de(n); int i = a->c->par(crc32(s)); if (i < 0) anota("JUEGO: %s no tiene el parametro %s", a->c->nombre.c_str(), s.c_str()); return i; }
static void pon(Obj *o, Obj *n, float v) { if (Animador *a = vivoAnim(o)) { int i = parDe(a, n); if (i >= 0) a->par[i] = v; mira(a, texto_de(n).c_str(), i); } }
void n_UnityEngine_Animator_SetTriggerString(Obj *o, Obj *n) { pon(o, n, 1); }
void n_UnityEngine_Animator_ResetTriggerString(Obj *o, Obj *n) { pon(o, n, 0); }
void n_UnityEngine_Animator_SetBoolString(Obj *o, Obj *n, uint8_t v) { pon(o, n, v ? 1 : 0); }
uint8_t n_UnityEngine_Animator_GetBoolString(Obj *o, Obj *n) { Animador *a = vivoAnim(o); int i = a ? parDe(a, n) : -1; return i >= 0 && a->par[i] != 0; }
void n_UnityEngine_Animator_SetIntegerString(Obj *o, Obj *n, int32_t v) { pon(o, n, (float)v); }
void n_UnityEngine_Animator_SetFloatString(Obj *o, Obj *n, float v) { pon(o, n, v); }
uint8_t n_UnityEngine_Animator_get_hasBoundPlayables(Obj *o) { return vivoAnim(o) != nullptr; }
void n_UnityEngine_Animator_Play(Obj *o, int32_t h, int32_t, float t) {
    Animador *a = vivoAnim(o);
    if (!a) return;
    int e = h ? -1 : a->estado;
    for (size_t i = 0; h && i < a->c->estados.size(); i++) if (a->c->estados[i].nombre == (uint32_t)h || a->c->estados[i].ruta == (uint32_t)h) e = (int)i;
    if (e < 0) return;
    a->estado = e; a->sig = -1; a->t = std::isinf(t) || std::isnan(t) ? 0 : t * dura(a, e);
}
void n_UnityEngine_Animator_GetAnimatorStateInfo(Obj *o, int32_t, int32_t, iptr r) {
    auto *i = (V_UnityEngine_AnimatorStateInfo *)r; memset((void *)i, 0, sizeof *i);
    Animador *a = vivoAnim(o);
    if (!a) return;
    float l = dura(a, a->estado);
    i->f_m_FullPath = a->c->estados[a->estado].ruta; i->f_m_Name = a->c->estados[a->estado].nombre;
    i->f_m_NormalizedTime = a->t / l; i->f_m_Length = l; i->f_m_Speed = i->f_m_SpeedMultiplier = 1;
}
