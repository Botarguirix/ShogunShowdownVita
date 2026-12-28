// Funciones internas de Unity para la interfaz: anclas, lienzos, mallas, materiales, textos y escena.
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <set>

#include "audio/audio.h"
#include "rt/motor_int.h"
#include "unity/textos.h"

std::string motorPartida = ".", motorIdioma = "en";
bool motorSalir;
constexpr float kAn = 960, kAl = 540;

// ---- metodos buscados por nombre ----
#ifdef MAQUINA
const Nombrado *buscaNombrado(Clase *k, const std::string &n) { return vm::buscaNombrado(k, n); }
#else
extern const Nombrado nombrados[];
const Nombrado *buscaNombrado(Clase *k, const std::string &n) {
    static std::unordered_map<Clase *, std::vector<const Nombrado *>> de;
    if (de.empty()) for (const Nombrado *m = nombrados; m->k; m++) de[m->k].push_back(m);
    for (; k; k = k->padre) { auto it = de.find(k); if (it != de.end()) for (auto *m : it->second) if (n == m->nombre) return m; }
    return nullptr;
}
#endif
void mandaNombre(Nodo *w, const std::string &s, Obj *a);
iptr n_Vita_Metodos_Busca(Obj *o, Obj *n) {
    std::string s = texto_de(n);
    const Nombrado *m = buscaNombrado(nn(o)->k, s);
    static const Nombrado reparte = {nullptr, "SendMessage", 1, [](Obj *g, Obj *t) { mandaNombre(nodo(g), texto_de(t), nullptr); }};
    if (!m && s == "SendMessage" && cosa(o)->clase == 1) return (iptr)&reparte;
    static std::set<std::string> d;
    if (!m && d.insert(s).second) anota("SIN HACER: evento %s.%s", o->k->nombre, s.c_str());
    return (iptr)m;
}
void n_Vita_Metodos_Llama(iptr f, Obj *o, Obj *a) { llamaNombrado((const Nombrado *)f, o, a); }
void mandaNombre(Nodo *w, const std::string &s, Obj *a) {
    for (size_t i = 0; i < w->comps.size(); i++) if (w->comps[i]->clase == 114 && w->comps[i]->man && !w->comps[i]->rota) if (auto *m = buscaNombrado(((Obj *)w->comps[i]->man)->k, s)) llamaNombrado(m, (Obj *)w->comps[i]->man, a);
}
void n_UnityEngine_Component_SendMessage(Obj *o, Obj *n, Obj *a, int32_t) { mandaNombre(comp(o)->nodo, texto_de(n), a); }
void n_UnityEngine_GameObject_SendMessage(Obj *o, Obj *n, Obj *a, int32_t) { mandaNombre(nodo(o), texto_de(n), a); }

// ---- jerarquia ----
int32_t n_UnityEngine_Transform_get_childCount(Obj *o) { return (int)sitio(o)->hijos.size(); }
Obj *n_UnityEngine_Transform_GetChild(Obj *o, int32_t i) { auto &h = sitio(o)->hijos; if (i < 0 || i >= (int)h.size()) lanza(E_ARGUMENTO, "Transform child out of bounds"); return man(h[i]); }
Obj *n_UnityEngine_Transform_GetParent(Obj *o) { return man(sitio(o)->padre); }
void n_UnityEngine_Transform_SetParent(Obj *o, Obj *p, uint8_t quieto) {
    Sitio *s = sitio(o), *n = (Sitio *)cosaONada(p), *a = s->padre;
    if (a == n) return;
    for (Sitio *x = n; x; x = x->padre) if (x == s) return;
    V3 pos{}, esc{}; V4 g{};
    if (quieto) { Mat34 m = mundoDe(s); pos = {m.m[3], m.m[7], m.m[11]}; esc = escalaDe(s); g = giroDe(s); }
    mandaRama(s->nodo, M_ANTES_PADRE, false);
    if (a) a->hijos.erase(std::remove(a->hijos.begin(), a->hijos.end(), s), a->hijos.end());
    s->padre = n;
    if (n) n->hijos.push_back(s);
    if (quieto) {
        if (n) {
            pos = punto(inversa(mundoDe(n)), pos); V4 q = giroDe(n); g = qpor({-q.x, -q.y, -q.z, q.w}, g);
            V3 e = escalaDe(n); esc = {e.x ? esc.x / e.x : 0, e.y ? esc.y / e.y : 0, e.z ? esc.z / e.z : 0};
        }
        memcpy(s->pos, &pos, 12); memcpy(s->giro, &g, 16); memcpy(s->esc, &esc, 12);
        desdePos(s);
    }
    recalcula(s);
    bool v = s->nodo->visible;
    W->activa(s->nodo);
    if (v != s->nodo->visible) revisaRama(s->nodo);
    mandaRama(s->nodo, M_PADRE, true);
    if (a) mandaRama(a->nodo, M_HIJOS, false);
    if (n) mandaRama(n->nodo, M_HIJOS, false);
}
void n_UnityEngine_Transform_SetAsFirstSibling(Obj *o) {
    Sitio *s = sitio(o);
    if (!s->padre) return;
    auto &h = s->padre->hijos;
    h.erase(std::remove(h.begin(), h.end(), s), h.end()); h.insert(h.begin(), s);
    mandaRama(s->padre->nodo, M_HIJOS, false);
}
Obj *n_UnityEngine_Transform_FindRelativeTransformWithPath(Obj *o, Obj *ruta, uint8_t) {
    Sitio *s = sitio(o); std::string r = texto_de(ruta);
    for (size_t i = 0; s && i <= r.size();) {
        size_t j = std::min(r.find('/', i), r.size()); std::string n = r.substr(i, j - i); i = j + 1;
        if (n.empty()) continue;
        if (n == "..") { s = s->padre; continue; }
        Sitio *x = nullptr;
        for (Sitio *h : s->hijos) if (h->nodo->nombre == n) { x = h; break; }
        s = x;
    }
    return man(s);
}
void n_UnityEngine_Transform_InverseTransformPoint_Injected(Obj *o, iptr p, iptr r) { v3(r) = punto(inversa(mundoDe(sitio(o))), v3(p)); }
void n_UnityEngine_Transform_TransformPoint_Injected(Obj *o, iptr p, iptr r) { v3(r) = punto(mundoDe(sitio(o)), v3(p)); }
void n_UnityEngine_Transform_TransformDirection_Injected(Obj *o, iptr p, iptr r) { v3(r) = gira(giroDe(sitio(o)), v3(p)); }
void n_UnityEngine_Transform_get_lossyScale_Injected(Obj *o, iptr r) { v3(r) = escalaDe(sitio(o)); }
void n_UnityEngine_Transform_get_rotation_Injected(Obj *o, iptr r) { v4(r) = giroDe(sitio(o)); }
static void aMat(const Mat34 &a, float *m) { for (int f = 0; f < 3; f++) for (int c = 0; c < 4; c++) m[c * 4 + f] = a.m[f * 4 + c]; m[3] = m[7] = m[11] = 0; m[15] = 1; }
void n_UnityEngine_Transform_get_localToWorldMatrix_Injected(Obj *o, iptr r) { aMat(mundoDe(sitio(o)), (float *)r); }
void n_UnityEngine_Transform_get_worldToLocalMatrix_Injected(Obj *o, iptr r) { aMat(inversa(mundoDe(sitio(o))), (float *)r); }
void n_UnityEngine_Matrix4x4_TRS_Injected(iptr p, iptr q, iptr s, iptr r) { Sitio t; memcpy(t.pos, (void *)p, 12); memcpy(t.giro, (void *)q, 16); memcpy(t.esc, (void *)s, 12); aMat(matrizDe(t), (float *)r); }
void n_UnityEngine_Matrix4x4_GetLossyScale_Injected(iptr p, iptr r) { const float *m = (float *)p; for (int i = 0; i < 3; i++) ((float *)r)[i] = std::sqrt(m[i * 4] * m[i * 4] + m[i * 4 + 1] * m[i * 4 + 1] + m[i * 4 + 2] * m[i * 4 + 2]); }
void n_UnityEngine_Quaternion_Internal_FromEulerRad_Injected(iptr e, iptr r) {
    V3 v = v3(e);
    V4 x{std::sin(v.x / 2), 0, 0, std::cos(v.x / 2)}, y{0, std::sin(v.y / 2), 0, std::cos(v.y / 2)}, z{0, 0, std::sin(v.z / 2), std::cos(v.z / 2)};
    v4(r) = qpor(qpor(y, x), z);
}

// ---- anclas ----
static void ponAncla(Obj *o, float (Sitio::*c)[2], iptr v) { Sitio *s = sitio(o); V2 &x = *(V2 *)(s->*c); if (x.x == v2(v).x && x.y == v2(v).y) return; x = v2(v); recalcula(s); }
static void ponLimite(Obj *o, int i, iptr v) { Sitio *s = sitio(o); V2 &x = *(V2 *)s->anc[i]; if (x.x == v2(v).x && x.y == v2(v).y) return; x = v2(v); recalcula(s); }
void n_UnityEngine_RectTransform_get_anchorMin_Injected(Obj *o, iptr r) { v2(r) = *(V2 *)sitio(o)->anc[0]; }
void n_UnityEngine_RectTransform_set_anchorMin_Injected(Obj *o, iptr v) { ponLimite(o, 0, v); }
void n_UnityEngine_RectTransform_get_anchorMax_Injected(Obj *o, iptr r) { v2(r) = *(V2 *)sitio(o)->anc[1]; }
void n_UnityEngine_RectTransform_set_anchorMax_Injected(Obj *o, iptr v) { ponLimite(o, 1, v); }
void n_UnityEngine_RectTransform_get_anchoredPosition_Injected(Obj *o, iptr r) { v2(r) = *(V2 *)sitio(o)->ancPos; }
void n_UnityEngine_RectTransform_set_anchoredPosition_Injected(Obj *o, iptr v) { ponAncla(o, &Sitio::ancPos, v); }
void n_UnityEngine_RectTransform_get_sizeDelta_Injected(Obj *o, iptr r) { v2(r) = *(V2 *)sitio(o)->delta; }
void n_UnityEngine_RectTransform_set_sizeDelta_Injected(Obj *o, iptr v) { ponAncla(o, &Sitio::delta, v); }
void n_UnityEngine_RectTransform_get_pivot_Injected(Obj *o, iptr r) { v2(r) = *(V2 *)sitio(o)->piv; }
void n_UnityEngine_RectTransform_set_pivot_Injected(Obj *o, iptr v) { ponAncla(o, &Sitio::piv, v); }
void n_UnityEngine_RectTransform_get_rect_Injected(Obj *o, iptr r) { Sitio *s = sitio(o); v4(r) = {-s->piv[0] * s->tam[0], -s->piv[1] * s->tam[1], s->tam[0], s->tam[1]}; }
void n_UnityEngine_RectTransformUtility_PixelAdjustRect_Injected(Obj *o, Obj *, iptr r) { n_UnityEngine_RectTransform_get_rect_Injected(o, r); }
struct Margen { int32_t l, r, t, b; };
static Margen &margen(Obj *o) { return *(Margen *)CAMPO(iptr, UnityEngine_RectOffset, "UnityEngine.RectOffset", m_Ptr, nn(o)); }
iptr n_UnityEngine_RectOffset_InternalCreate() { return (iptr) new Margen{}; }
int32_t n_UnityEngine_RectOffset_get_left(Obj *o) { return margen(o).l; }
int32_t n_UnityEngine_RectOffset_get_right(Obj *o) { return margen(o).r; }
int32_t n_UnityEngine_RectOffset_get_top(Obj *o) { return margen(o).t; }
int32_t n_UnityEngine_RectOffset_get_bottom(Obj *o) { return margen(o).b; }
int32_t n_UnityEngine_RectOffset_get_horizontal(Obj *o) { return margen(o).l + margen(o).r; }
int32_t n_UnityEngine_RectOffset_get_vertical(Obj *o) { return margen(o).t + margen(o).b; }
Obj *Des::margen(Clase *k) { Obj *o = nuevo(k); Margen *m = new Margen; m->l = i32(); m->r = i32(); m->t = i32(); m->b = i32(); CAMPO(iptr, UnityEngine_RectOffset, "UnityEngine.RectOffset", m_Ptr, o) = (iptr)m; return o; }

// ---- lienzos ----
static Lienzo *lien(Obj *o) { return (Lienzo *)comp(o); }
int32_t n_UnityEngine_Canvas_get_additionalShaderChannels(Obj *o) { return lien(o)->canales; }
void n_UnityEngine_Canvas_set_additionalShaderChannels(Obj *o, int32_t v) { lien(o)->canales = v; }
uint8_t n_UnityEngine_Canvas_get_overrideSorting(Obj *o) { return lien(o)->sobre; }
void n_UnityEngine_Canvas_set_overrideSorting(Obj *o, uint8_t v) { lien(o)->sobre = v; }
uint8_t n_UnityEngine_Canvas_get_pixelPerfect(Obj *) { return 0; }
float n_UnityEngine_Canvas_get_referencePixelsPerUnit(Obj *) { return 100; }
float n_UnityEngine_Canvas_get_scaleFactor(Obj *) { return 1; }
int32_t n_UnityEngine_Canvas_get_renderMode(Obj *o) { return lien(o)->modo; }
int32_t n_UnityEngine_Canvas_get_renderOrder(Obj *o) { return lien(o)->orden; }
int32_t n_UnityEngine_Canvas_get_sortingOrder(Obj *o) { return lien(o)->orden; }
void n_UnityEngine_Canvas_set_sortingOrder(Obj *o, int32_t v) { lien(o)->orden = v; }
int32_t n_UnityEngine_Canvas_get_sortingLayerID(Obj *o) { return lien(o)->capaId; }
Obj *n_UnityEngine_Canvas_get_worldCamera(Obj *) { return nullptr; }
Obj *n_UnityEngine_Canvas_get_rootCanvas(Obj *o) { Lienzo *r = lien(o); for (Sitio *s = r->nodo->sitio->padre; s; s = s->padre) for (auto &c : s->nodo->comps) if (c->clase == 223 && !c->rota) r = (Lienzo *)c.get(); return man(r); }
Obj *n_UnityEngine_Canvas_GetDefaultCanvasMaterial() { return man(W->materialUI()); }
Obj *n_UnityEngine_Canvas_GetETC1SupportedCanvasMaterial() { return man(W->materialUI()); }
float n_UnityEngine_CanvasGroup_get_alpha(Obj *o) { return ((Grupo *)comp(o))->alfa; }
void n_UnityEngine_CanvasGroup_set_alpha(Obj *o, float v) { ((Grupo *)comp(o))->alfa = std::min(1.f, std::max(0.f, v)); }
uint8_t n_UnityEngine_CanvasGroup_get_interactable(Obj *o) { return ((Grupo *)comp(o))->inter; }
void n_UnityEngine_CanvasGroup_set_interactable(Obj *o, uint8_t v) { ((Grupo *)comp(o))->inter = v; mandaRama(comp(o)->nodo, M_GRUPO, true); }
uint8_t n_UnityEngine_CanvasGroup_get_blocksRaycasts(Obj *o) { return ((Grupo *)comp(o))->bloquea; }
void n_UnityEngine_CanvasGroup_set_blocksRaycasts(Obj *o, uint8_t v) { ((Grupo *)comp(o))->bloquea = v; }
uint8_t n_UnityEngine_CanvasGroup_get_ignoreParentGroups(Obj *o) { return ((Grupo *)comp(o))->ignora; }
static Pintor *pint(Obj *o) { return (Pintor *)comp(o); }
void n_UnityEngine_CanvasRenderer_Clear(Obj *o) { Malla &m = pint(o)->m; m.pos.clear(); m.uv.clear(); m.col.clear(); m.ind.clear(); }
void n_UnityEngine_CanvasRenderer_SetMesh(Obj *o, Obj *p) {
    Malla &d = pint(o)->m; const Malla *m = (const Malla *)cosaONada(p);
    if (!m) { n_UnityEngine_CanvasRenderer_Clear(o); return; }
    d.pos = m->pos; d.uv = m->uv; d.col = m->col; d.ind = m->ind;
}
void n_UnityEngine_CanvasRenderer_GetColor_Injected(Obj *o, iptr r) { memcpy((void *)r, pint(o)->color, 16); }
void n_UnityEngine_CanvasRenderer_SetColor_Injected(Obj *o, iptr v) { memcpy(pint(o)->color, (void *)v, 16); }
void n_UnityEngine_CanvasRenderer_SetMaterial__Material_i4(Obj *o, Obj *m, int32_t i) { if (!i) pint(o)->mat = (Material *)cosaONada(m); }
void n_UnityEngine_CanvasRenderer_SetTexture(Obj *o, Obj *t) { pint(o)->tex = (Textura *)cosaONada(t); }
void n_UnityEngine_CanvasRenderer_SetAlphaTexture(Obj *, Obj *) {}
void n_UnityEngine_CanvasRenderer_set_materialCount(Obj *, int32_t) {}
void n_UnityEngine_CanvasRenderer_set_popMaterialCount(Obj *, int32_t) {}
uint8_t n_UnityEngine_CanvasRenderer_get_cull(Obj *o) { return pint(o)->oculto; }
void n_UnityEngine_CanvasRenderer_set_cull(Obj *o, uint8_t v) { pint(o)->oculto = v; }
uint8_t n_UnityEngine_CanvasRenderer_get_cullTransparentMesh(Obj *o) { return pint(o)->sinTransparentes; }
void n_UnityEngine_CanvasRenderer_set_cullTransparentMesh(Obj *o, uint8_t v) { pint(o)->sinTransparentes = v; }

// ---- mallas ----
static Malla *malla(Obj *o) { return (Malla *)cosa(o); }
void n_UnityEngine_Mesh_Internal_Create(Obj *o) { auto m = std::make_unique<Malla>(); m->clase = 43; m->man = o; Cosa *c = W->anade(std::move(m)); ob(o)->f_m_CachedPtr = (iptr)c; }
void n_UnityEngine_Mesh_ClearImpl(Obj *o, uint8_t) { Malla *m = malla(o); m->pos.clear(); m->uv.clear(); m->col.clear(); m->ind.clear(); }
void n_UnityEngine_Mesh_MarkDynamicImpl(Obj *) {}
uint8_t n_UnityEngine_Mesh_get_canAccess(Obj *) { return 1; }
int32_t n_UnityEngine_Mesh_get_subMeshCount(Obj *) { return 1; }
void n_UnityEngine_Mesh_RecalculateBoundsImpl(Obj *o, int32_t) {
    Malla *m = malla(o); float a[3] = {0, 0, 0}, b[3] = {0, 0, 0};
    for (size_t i = 0; i < m->pos.size(); i++) { int k = i % 3; a[k] = i < 3 ? m->pos[i] : std::min(a[k], m->pos[i]); b[k] = i < 3 ? m->pos[i] : std::max(b[k], m->pos[i]); }
    for (int k = 0; k < 3; k++) { m->lim[k] = (a[k] + b[k]) / 2; m->lim[k + 3] = (b[k] - a[k]) / 2; }
}
void n_UnityEngine_Mesh_get_bounds_Injected(Obj *o, iptr r) { memcpy((void *)r, malla(o)->lim, 24); }
void n_UnityEngine_Mesh_set_bounds_Injected(Obj *o, iptr v) { memcpy(malla(o)->lim, (void *)v, 24); }
void n_UnityEngine_Mesh_SetArrayForChannelImpl(Obj *o, int32_t canal, int32_t formato, int32_t dim, Obj *v, int32_t, int32_t ini, int32_t n, int32_t) {
    Malla *m = malla(o); Arr *a = (Arr *)v;
    if (canal != 0 && canal != 3 && canal != 4) return;  // normales y canales extra: no los usa el dibujo 2D
    if (!a) n = 0;
    if (canal == 3) {
        m->col.resize(n);
        if (n && formato == 2) memcpy(m->col.data(), a->d() + ini * 4, n * 4);
        else for (int i = 0; i < n; i++) { const float *f = (float *)a->d() + (ini + i) * 4; uint32_t c = 0; for (int k = 0; k < 4; k++) c |= (uint32_t)(std::min(1.f, std::max(0.f, f[k])) * 255 + .5f) << 8 * k; m->col[i] = c; }
        return;
    }
    int q = canal ? 2 : 3; auto &d = canal ? m->uv : m->pos;
    d.assign((size_t)n * q, 0);
    for (int i = 0; i < n; i++) for (int k = 0; k < std::min(q, (int)dim); k++) d[i * q + k] = ((float *)a->d())[(ini + i) * dim + k];
}
void n_UnityEngine_Mesh_SetIndicesImpl(Obj *o, int32_t, int32_t, int32_t formato, Obj *v, int32_t ini, int32_t n, uint8_t, int32_t base) {
    Malla *m = malla(o); Arr *a = (Arr *)v;
    m->ind.resize(a ? n : 0);
    for (size_t i = 0; i < m->ind.size(); i++) m->ind[i] = base + (formato == 0 ? ((uint16_t *)a->d())[ini + i] : ((int32_t *)a->d())[ini + i]);
}

// ---- materiales y texturas ----
static Material *mat(Obj *o) { return (Material *)cosa(o); }
int32_t n_UnityEngine_Shader_PropertyToID(Obj *s) { return propiedad(texto_de(s)); }
void n_UnityEngine_Material_CreateWithMaterial(Obj *o, Obj *p) { auto m = std::make_unique<Material>(*mat(p)); m->man = o; Cosa *c = W->anade(std::move(m)); ob(o)->f_m_CachedPtr = (iptr)c; }
void n_UnityEngine_Material_CreateWithShader(Obj *o, Obj *s) { auto m = std::make_unique<Material>(); m->clase = 21; m->sombraC = cosa(s); m->sombra = m->sombraC->nombre; m->man = o; Cosa *c = W->anade(std::move(m)); ob(o)->f_m_CachedPtr = (iptr)c; }
void n_UnityEngine_Material_CopyPropertiesFromMaterial(Obj *o, Obj *p) { Material *a = mat(o), *b = mat(p); a->tex = b->tex; a->num = b->num; a->col = b->col; }
Obj *n_UnityEngine_Material_get_shader(Obj *o) { return man(mat(o)->sombraC); }
int32_t n_UnityEngine_Material_ComputeCRC(Obj *o) { return cosa(o)->id; }
int32_t n_UnityEngine_Material_GetFirstPropertyNameIdByAttribute(Obj *, int32_t) { return -1; }
uint8_t n_UnityEngine_Material_HasProperty__i4(Obj *o, int32_t p) { Material *m = mat(o); return m->tex.count(p) || m->num.count(p) || m->col.count(p); }
float n_UnityEngine_Material_GetFloatImpl(Obj *o, int32_t p) { auto &n = mat(o)->num; auto it = n.find(p); return it == n.end() ? 0 : it->second; }
void n_UnityEngine_Material_SetFloatImpl(Obj *o, int32_t p, float v) { mat(o)->num[p] = v; }
void n_UnityEngine_Material_GetColorImpl_Injected(Obj *o, int32_t p, iptr r) { auto &n = mat(o)->col; auto it = n.find(p); v4(r) = it == n.end() ? V4{0, 0, 0, 0} : *(V4 *)it->second.data(); }
void n_UnityEngine_Material_SetColorImpl_Injected(Obj *o, int32_t p, iptr v) { memcpy(mat(o)->col[p].data(), (void *)v, 16); }
Obj *n_UnityEngine_Material_GetTextureImpl(Obj *o, int32_t p) { auto &n = mat(o)->tex; auto it = n.find(p); return it == n.end() ? nullptr : man(it->second); }
void n_UnityEngine_Material_SetTextureImpl(Obj *o, int32_t p, Obj *t) { mat(o)->tex[p] = (Textura *)cosaONada(t); }
Obj *n_UnityEngine_Material_GetShaderKeywords(Obj *) { return nuevo_arr(claseLista(&K_System_String), 0); }
void n_UnityEngine_Material_SetShaderKeywords(Obj *, Obj *) {}
void n_UnityEngine_Material_EnableKeyword(Obj *, Obj *) {}
void n_UnityEngine_Material_DisableKeyword(Obj *, Obj *) {}
static const Textura *tex(Obj *o) { return (Textura *)cosa(o); }
int32_t n_UnityEngine_Texture_GetDataWidth(Obj *o) { return tex(o)->ancho; }
int32_t n_UnityEngine_Texture_GetDataHeight(Obj *o) { return tex(o)->alto; }
int32_t n_UnityEngine_RenderTexture_get_width(Obj *o) { return tex(o)->ancho; }
int32_t n_UnityEngine_RenderTexture_get_height(Obj *o) { return tex(o)->alto; }
int32_t n_UnityEngine_Texture_get_wrapMode(Obj *o) { return tex(o)->repU; }
void n_UnityEngine_Texture_get_texelSize_Injected(Obj *o, iptr r) { v2(r) = {1.f / tex(o)->ancho, 1.f / tex(o)->alto}; }
Obj *n_UnityEngine_Texture2D_get_whiteTexture() { return man(W->blanca()); }
uint8_t n_UnityEngine_Texture2D_get_isReadable(Obj *) { return 0; }
uint8_t n_UnityEngine_SystemInfo_SupportsTextureFormatNative(int32_t) { return 1; }
int32_t n_UnityEngine_SortingLayer_GetLayerValueFromID(int32_t id) { return W->ordenDeCapa(id); }
int32_t n_UnityEngine_Rendering_SortingGroup_get_invalidSortingGroupID() { return 1048575; }

// ---- imagenes ----
static const Imagen *ima(Obj *o) { return (Imagen *)cosa(o); }
Obj *n_UnityEngine_Sprite_get_texture(Obj *o) { return man(const_cast<Textura *>(ima(o)->tex)); }
Obj *n_UnityEngine_Sprite_get_associatedAlphaSplitTexture(Obj *) { return nullptr; }
int32_t n_UnityEngine_Sprite_GetPacked(Obj *) { return 0; }
float n_UnityEngine_Sprite_get_pixelsPerUnit(Obj *o) { return ima(o)->ppu; }
void n_UnityEngine_Sprite_get_rect_Injected(Obj *o, iptr r) { memcpy((void *)r, ima(o)->rect, 16); }
void n_UnityEngine_Sprite_get_border_Injected(Obj *o, iptr r) { memcpy((void *)r, ima(o)->borde, 16); }
void n_UnityEngine_Sprite_get_pivot_Injected(Obj *o, iptr r) { const Imagen *s = ima(o); v2(r) = {s->pivote[0] * s->rect[2], s->pivote[1] * s->rect[3]}; }
static V4 relleno(const Imagen *s) { return {s->tdesp[0], s->tdesp[1], s->rect[2] - s->trect[2] - s->tdesp[0], s->rect[3] - s->trect[3] - s->tdesp[1]}; }
void n_UnityEngine_Sprite_GetPadding_Injected(Obj *o, iptr r) { v4(r) = relleno(ima(o)); }
void n_UnityEngine_Sprite_GetOuterUVs_Injected(Obj *o, iptr r) { const Imagen *s = ima(o); float w = (float)s->tex->ancho, h = (float)s->tex->alto; v4(r) = {s->trect[0] / w, s->trect[1] / h, (s->trect[0] + s->trect[2]) / w, (s->trect[1] + s->trect[3]) / h}; }
void n_UnityEngine_Sprite_GetInnerUVs_Injected(Obj *o, iptr r) {
    const Imagen *s = ima(o); float w = (float)s->tex->ancho, h = (float)s->tex->alto; V4 p = relleno(s); const float *b = s->borde;
    v4(r) = {(s->trect[0] + b[0] - p.x) / w, (s->trect[1] + b[1] - p.y) / h, (s->trect[0] + s->trect[2] - b[2] + p.z) / w, (s->trect[1] + s->trect[3] - b[3] + p.w) / h};
}
void n_UnityEngine_SpriteRenderer_get_size_Injected(Obj *o, iptr r) { v2(r) = *(V2 *)((Dibujable *)comp(o))->tam; }
void n_UnityEngine_SpriteRenderer_set_size_Injected(Obj *o, iptr v) { *(V2 *)((Dibujable *)comp(o))->tam = v2(v); }

// ---- camara y pantalla ----
static Camara *cam(Obj *o) { return (Camara *)comp(o); }
Obj *n_UnityEngine_Camera_get_main() { for (auto &n : W->nodos) if (n->visible && !n->rota && n->etiqueta == 5) for (auto &c : n->comps) if (c->clase == 20 && c->enc && !c->rota) return man(c.get()); return nullptr; }
float n_UnityEngine_Camera_get_depth(Obj *o) { return cam(o)->profundidad; }
static V3 aMundo(Camara *c, float u, float v, float z) { float h = c->tamOrto, w = h * kAn / kAl; return punto(mundoDe(c->nodo->sitio), {(u * 2 - 1) * w, (v * 2 - 1) * h, z}); }
void n_UnityEngine_Camera_WorldToViewportPoint_Injected(Obj *o, iptr p, int32_t, iptr r) { Camara *c = cam(o); V3 q = punto(inversa(mundoDe(c->nodo->sitio)), v3(p)); float h = c->tamOrto, w = h * kAn / kAl; v3(r) = {(q.x / w + 1) / 2, (q.y / h + 1) / 2, q.z}; }
void n_UnityEngine_Camera_WorldToScreenPoint_Injected(Obj *o, iptr p, int32_t e, iptr r) { n_UnityEngine_Camera_WorldToViewportPoint_Injected(o, p, e, r); v3(r).x *= kAn; v3(r).y *= kAl; }
void n_UnityEngine_Camera_ViewportToWorldPoint_Injected(Obj *o, iptr p, int32_t, iptr r) { V3 q = v3(p); v3(r) = aMundo(cam(o), q.x, q.y, q.z); }
void n_UnityEngine_Camera_ScreenToWorldPoint_Injected(Obj *o, iptr p, int32_t, iptr r) { V3 q = v3(p); v3(r) = aMundo(cam(o), q.x / kAn, q.y / kAl, q.z); }
void n_UnityEngine_Camera_ScreenPointToRay_Injected(Obj *o, iptr p, int32_t, iptr r) { V3 q = v3(p); Camara *c = cam(o); ((V3 *)r)[0] = aMundo(c, q.x / kAn, q.y / kAl, 0); ((V3 *)r)[1] = gira(giroDe(c->nodo->sitio), {0, 0, 1}); }
void n_UnityEngine_Physics_get_defaultPhysicsScene_Injected(iptr r) { *(int32_t *)r = 0; }
uint8_t n_UnityEngine_PhysicsScene_Internal_Raycast_Injected(iptr, iptr, float, iptr, int32_t, int32_t) { return 0; }  // solo lo usa el raton
void n_UnityEngine_Screen_get_currentResolution_Injected(iptr r) { int32_t *p = (int32_t *)r; p[0] = 960; p[1] = 540; p[2] = 60; }
int32_t n_UnityEngine_Screen_get_width() { return 960; }
int32_t n_UnityEngine_Screen_get_height() { return 540; }
void n_UnityEngine_Screen_SetResolution(int32_t, int32_t, int32_t, int32_t) {}  // la pantalla de la Vita es fija
uint8_t n_UnityEngine_Screen_get_fullScreen() { return 1; }
int32_t n_UnityEngine_Screen_get_fullScreenMode() { return 1; }
void n_UnityEngine_QualitySettings_set_vSyncCount(int32_t) {}
void n_UnityEngine_Cursor_set_visible(uint8_t) {}
void n_UnityEngine_Application_Quit(int32_t) { motorSalir = true; }
uint8_t n_UnityEngine_Application_get_isPlaying() { return 1; }
uint8_t n_UnityEngine_Application_get_isFocused() { return 1; }
uint8_t n_UnityEngine_Application_get_isBatchMode() { return 0; }
Obj *n_UnityEngine_Application_get_version() { return cad_de("1.0.2.1"); }
Obj *n_UnityEngine_Application_get_persistentDataPath() { return cad_de(motorPartida.c_str()); }

// ---- buscar componentes ----
static void enNodo(Nodo *n, Clase *k, std::vector<Obj *> &v) { for (size_t i = 0; i < n->comps.size(); i++) if (!n->comps[i]->rota) { Obj *o = man(n->comps[i].get()); if (es(o, k)) v.push_back(o); } }
// Como Unity (comprobado en UnityPlayer.dll): el primero se mira siempre; en los hijos cuenta su propio interruptor, no el de sus padres.
static void enHijos(Nodo *n, Clase *k, bool apagados, std::vector<Obj *> &v) { if (n->rota) return; enNodo(n, k, v); for (Sitio *h : n->sitio->hijos) if (apagados || h->nodo->activo) enHijos(h->nodo, k, apagados, v); }
static void llenaLista(Obj *l, const std::vector<Obj *> &v) {
    Lista *x = (Lista *)nn(l); Arr *a = (Arr *)nn(x->datos);
    if (a->n < (int)v.size()) x->datos = a = (Arr *)nuevo_arr(a->k, (iptr)v.size() * 2);
    memset(a->d(), 0, a->n * sizeof(Obj *));
    if (!v.empty()) memcpy(a->o(), v.data(), v.size() * sizeof(Obj *));
    x->n = (int)v.size(); x->version++;
}
void n_UnityEngine_Component_GetComponentsForListInternal(Obj *o, Obj *t, Obj *l) { std::vector<Obj *> v; enNodo(comp(o)->nodo, deTipo(t), v); llenaLista(l, v); }
Obj *n_UnityEngine_GameObject_GetComponentInChildren__Type_bool(Obj *o, Obj *t, uint8_t ap) { std::vector<Obj *> v; enHijos(nodo(o), deTipo(t), ap, v); return v.empty() ? nullptr : v[0]; }
Obj *n_UnityEngine_GameObject_GetComponentInParent(Obj *o, Obj *t, uint8_t ap) { Clase *k = deTipo(t); for (Sitio *s = nodo(o)->sitio; s; s = s->padre) if (ap || s->nodo->visible) if (Obj *r = buscaComp(s->nodo, k)) return r; return nullptr; }
Obj *n_UnityEngine_GameObject_GetComponentsInternal(Obj *o, Obj *t, uint8_t suTipo, uint8_t recur, uint8_t ap, uint8_t arriba, Obj *l) {
    Clase *k = deTipo(t); Nodo *n = nodo(o); std::vector<Obj *> v;
    if (!recur) enNodo(n, k, v);
    else if (arriba) { for (Sitio *s = n->sitio; s; s = s->padre) if (ap || s->nodo->visible) enNodo(s->nodo, k, v); }
    else enHijos(n, k, ap, v);
    if (l) { llenaLista(l, v); return nullptr; }
    Arr *a = (Arr *)nuevo_arr(claseLista(suTipo ? k : claseUnity("Component")), (iptr)v.size());
    if (!v.empty()) memcpy(a->o(), v.data(), v.size() * sizeof(Obj *));
    return a;
}
Obj *n_UnityEngine_Object_FindObjectsOfType__Type_bool(Obj *t, uint8_t ap) {
    Clase *k = deTipo(t); std::vector<Obj *> v;
    for (size_t i = 0; i < W->nodos.size(); i++) { Nodo *n = W->nodos[i].get(); if (n->rota || (!ap && !n->visible)) continue; if (es(man(n), k)) v.push_back(man(n)); enNodo(n, k, v); }
    Arr *a = (Arr *)nuevo_arr(claseLista(claseUnity("Object")), (iptr)v.size());
    if (!v.empty()) memcpy(a->o(), v.data(), v.size() * sizeof(Obj *));
    return a;
}
Obj *n_UnityEngine_NoAllocHelpers_ExtractArrayFromList(Obj *l) { return ((Lista *)nn(l))->datos; }
int32_t n_UnityEngine_Object_GetOffsetOfInstanceIDInCPlusPlusObject() { static Cosa c; return (int32_t)((char *)&c.id - (char *)&c); }
Obj *n_UnityEngine_Object_FindObjectFromInstanceID(int32_t id) { return man(W->porId(id)); }
Obj *n_UnityEngine_ResourcesAPIInternal_Load(Obj *r, Obj *t) { std::string s = texto_de(r); for (Cosa *c : W->recursoTodos(s, false)) { Obj *o = man(c); if (es(o, deTipo(t))) return o; } anota("Resources.Load sin resultado: %s", s.c_str()); return nullptr; }
Obj *n_UnityEngine_ResourcesAPIInternal_LoadAll(Obj *r, Obj *t) {
    std::vector<Obj *> v; std::string s = texto_de(r); Clase *k = deTipo(t);
    for (char &c : s) if (c == '\\') c = '/';
    for (Cosa *c : W->recursoTodos(s, true)) { Obj *o = man(c); if (es(o, k)) v.push_back(o); }
    Arr *a = (Arr *)nuevo_arr(claseLista(claseUnity("Object")), (iptr)v.size());
    if (!v.empty()) memcpy(a->o(), v.data(), v.size() * sizeof(Obj *));
    return a;
}
Obj *n_UnityEngine_ResourcesAPIInternal_FindShaderByName(Obj *) { return nullptr; }
void n_UnityEngine_ScriptableObject_CreateScriptableObject(Obj *o) { if (ob(o)->f_m_CachedPtr) return; auto s = std::make_unique<Suelto>(); s->clase = 114; s->man = o; Cosa *c = W->anade(std::move(s)); ob(o)->f_m_CachedPtr = (iptr)c; }
Obj *n_UnityEngine_TextAsset_get_text(Obj *o) { const std::string &s = ((Escrito *)cosa(o))->datos; return cad_de(s.c_str() + (s.compare(0, 3, "\xef\xbb\xbf") ? 0 : 3)); }
int32_t n_UnityEngine_TextCore_LowLevel_FontEngine_LoadFontFace_With_Size_FromFont_Internal(Obj *, int32_t) { return 1; }  // solo letras ya dibujadas en la fuente original
uint8_t n_UnityEngine_U2D_SpriteAtlas_CanBindTo(Obj *, Obj *) { return 0; }

// ---- escenas ----
Obj *n_UnityEngine_SceneManagement_SceneManagerAPIInternal_LoadSceneAsyncNameIndexInternal_Injected(Obj *n, int32_t i, iptr, uint8_t) { pideEscena(texto_de(n), i); return nullptr; }
int32_t n_UnityEngine_SceneManagement_SceneManager_get_sceneCount() { return 1; }
void n_UnityEngine_SceneManagement_SceneManager_GetSceneAt_Injected(int32_t, iptr r) { *(int32_t *)r = 1; }
int32_t n_UnityEngine_SceneManagement_Scene_GetBuildIndexInternal(int32_t) { return escenaActual(); }

// ---- textos ----
static Textos &textos() { static Textos t(W->carpeta()); return t; }
static void avisosTextos() { for (auto &a : textos().avisos) anota("AVISO %s", a.c_str()); textos().avisos.clear(); }
Obj *n_UnityEngine_Localization_VitaTextos_Idioma(int32_t i) { auto &v = textos().idiomas(); avisosTextos(); return i < (int)v.size() ? cad_de(v[i].c_str()) : nullptr; }
Obj *n_UnityEngine_Localization_VitaTextos_DelSistema() { return cad_de(motorIdioma.c_str()); }
Obj *n_UnityEngine_Localization_VitaTextos_Busca(Obj *i, Obj *t, int64_t id, Obj *k) { const std::string *s = textos().busca(texto_de(i), texto_de(t), id, texto_de(k)); avisosTextos(); return s ? cad_de(s->c_str()) : nullptr; }

// ---- sonido: la musica es el paso siguiente; por ahora, silencio ----
float n_UnityEngine_AudioClip_get_length(Obj *o) { return ((Sonido *)cosa(o))->largo; }
static Fuente *fue(Obj *o) { return (Fuente *)comp(o); }
static audio::Pista pistaDe(const Cosa *c) { const Sonido *s = (const Sonido *)c; return {s->archivo, s->desp, s->tam, s->hz, s->canales}; }
void n_UnityEngine_AudioSource_PlayHelper(Obj *o, uint64_t) { Fuente *f = fue(o); if (!f->clip) return; audio::volumen(f, f->vol); audio::toca(f, pistaDe(f->clip), f->bucle, f->musica); }
void n_UnityEngine_AudioSource_PlayOneShotHelper(Obj *o, Obj *c, float v) { Fuente *f = fue(o); if (!c) return; audio::volumen(f, f->vol); audio::unaVez(f, pistaDe(cosa(c)), v, f->musica); }
void n_UnityEngine_AudioSource_Stop(Obj *o, uint8_t) { audio::para(fue(o)); }
Obj *n_UnityEngine_AudioSource_get_clip(Obj *o) { return man(fue(o)->clip); }
void n_UnityEngine_AudioSource_set_clip(Obj *o, Obj *c) { fue(o)->clip = cosaONada(c); }
uint8_t n_UnityEngine_AudioSource_get_isPlaying(Obj *o) { return audio::sonando(fue(o)); }
float n_UnityEngine_AudioSource_get_volume(Obj *o) { return fue(o)->vol; }
void n_UnityEngine_AudioSource_set_volume(Obj *o, float v) { v = v < 0 ? 0 : v > 1 ? 1 : v; fue(o)->vol = v; audio::volumen(fue(o), v); }
void n_UnityEngine_AudioSource_set_loop(Obj *o, uint8_t v) { fue(o)->bucle = v; audio::bucle(fue(o), v); }
void n_UnityEngine_AudioSource_set_spatialBlend(Obj *, float) {}
uint8_t n_UnityEngine_Audio_AudioMixer_SetFloat(Obj *, Obj *n, float v) { std::string s = texto_de(n); int g = s == "masterVolume" ? 0 : s == "musicVolume" ? 1 : s == "soundEffectsVolume" ? 2 : -1; if (g < 0) return 0; audio::grupo(g, v); return 1; }
void n_UnityEngine_Audio_AudioMixer_TransitionToSnapshotInternal(Obj *, Obj *, float) {}
Obj *n_UnityEngine_Audio_AudioMixerSnapshot_get_audioMixer(Obj *) { return nullptr; }
// Los dos estados del mezclador original solo cambian el filtro de la musica: 1500 Hz en pausa, abierto al jugar.
void n_UnityEngine_Audio_AudioMixerSnapshot_TransitionTo(Obj *o, float t) { audio::corte(cosa(o)->nombre == "Paused" ? 1500.f : 22000.f, t); }

// ---- varios ----
void n_UnityEngine_TouchScreenKeyboard_set_text(Obj *, Obj *) {}
uint8_t n_UnityEngine_ColorUtility_DoTryParseHtmlColor(Obj *s, iptr r) {
    std::string t = texto_de(s); uint8_t *c = (uint8_t *)r;
    static const struct { const char *n; uint32_t v; } kC[] = {{"red", 0xff0000ff}, {"cyan", 0x00ffffff}, {"blue", 0x0000ffff}, {"darkblue", 0x0000a0ff}, {"lightblue", 0xadd8e6ff}, {"purple", 0x800080ff}, {"yellow", 0xffff00ff}, {"lime", 0x00ff00ff}, {"fuchsia", 0xff00ffff}, {"white", 0xffffffff},
        {"silver", 0xc0c0c0ff}, {"grey", 0x808080ff}, {"black", 0x000000ff}, {"orange", 0xffa500ff}, {"brown", 0xa52a2aff}, {"maroon", 0x800000ff}, {"green", 0x008000ff}, {"olive", 0x808000ff}, {"navy", 0x000080ff}, {"teal", 0x008080ff}, {"aqua", 0x00ffffff}, {"magenta", 0xff00ffff}};
    uint32_t v = 0xffffffff; bool ok = false;
    if (!t.empty() && t[0] == '#') {
        std::string h = t.substr(1);
        ok = (h.size() == 3 || h.size() == 4 || h.size() == 6 || h.size() == 8) && h.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
        if (ok) { if (h.size() < 5) { std::string d; for (char x : h) { d += x; d += x; } h = d; } if (h.size() == 6) h += "ff"; v = (uint32_t)strtoul(h.c_str(), nullptr, 16); }
    } else for (auto &x : kC) if (t == x.n) { v = x.v; ok = true; }
    for (int i = 0; i < 4; i++) c[i] = (uint8_t)(v >> (24 - 8 * i));
    return ok;
}
uint8_t n_UnityEngine_Mathf_IsPowerOfTwo(int32_t v) { return (v & (v - 1)) == 0; }
int32_t n_UnityEngine_Mathf_NextPowerOfTwo(int32_t v) { uint32_t p = 1; while (p < (uint32_t)v) p <<= 1; return (int32_t)p; }
// Mismo generador que Unity (Xorshift128).
static uint32_t azar[4];
static uint32_t sigAzar() {
    if (!(azar[0] | azar[1] | azar[2] | azar[3])) { azar[0] = (uint32_t)hora(); for (int i = 1; i < 4; i++) azar[i] = azar[i - 1] * 1812433253u + 1; }
    uint32_t t = azar[0] ^ azar[0] << 11; azar[0] = azar[1]; azar[1] = azar[2]; azar[2] = azar[3];
    return azar[3] = azar[3] ^ azar[3] >> 19 ^ t ^ t >> 8;
}
int32_t n_UnityEngine_Random_RandomRangeInt(int32_t a, int32_t b) { if (a == b) return a; uint32_t n = sigAzar(); return a < b ? a + (int32_t)(n % (uint32_t)(b - a)) : a - (int32_t)(n % (uint32_t)(a - b)); }
float n_UnityEngine_Random_Range__r4_r4(float a, float b) { float t = (sigAzar() & 0x7fffff) * (1 / 8388607.f); return t * a + (1 - t) * b; }
void n_UnityEngine_Collider_set_enabled(Obj *o, uint8_t v) { comp(o)->enc = v; }
void n_UnityEngine_UISystemProfilerApi_AddMarker(Obj *, Obj *) {}
void n_UnityEngine_UISystemProfilerApi_BeginSample(int32_t) {}
void n_UnityEngine_UISystemProfilerApi_EndSample(int32_t) {}
iptr n_Unity_Profiling_LowLevel_Unsafe_ProfilerUnsafeUtility_CreateMarker(Obj *, uint16_t, uint16_t, int32_t) { return 0; }
void n_UnityEngine_DebugLogHandler_Internal_LogException(Obj *e, Obj *) { anota("JUEGO: excepcion %s: %s", e ? e->k->nombre : "?", e ? texto_de(CAMPO(Obj *, System_Exception, "System.Exception", _message, e)).c_str() : ""); }
// Sin Steam: el juego sigue su camino normal de "no conectado".
uint8_t n_Steamworks_SteamAPI_Init() { return 0; }
uint8_t n_Steamworks_SteamAPI_RestartAppIfNecessary(V_Steamworks_AppId_t) { return 0; }
void n_Steamworks_SteamAPI_RunCallbacks() {}
void n_Steamworks_SteamAPI_Shutdown() {}
uint8_t n_Steamworks_Packsize_Test() { return 1; }
uint8_t n_Steamworks_DllCheck_Test() { return 1; }
uint8_t n_Steamworks_SteamUtils_IsSteamRunningOnSteamDeck() { return 0; }
