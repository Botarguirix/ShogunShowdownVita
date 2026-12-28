// Vida de los guiones y funciones internas de UnityEngine que usa la logica traducida.
#include "rt/motor.h"

#include <algorithm>
#include <map>

#include "audio/audio.h"
#include "rt/motor_int.h"
#include "mods/mods.h"
#include "unity/polvo.h"

#ifndef MAQUINA
extern Clase *const clases_guion[];
extern Clase *const clases_todas[];
#endif
Mundo *W;
double motorAhora;
float motorPaso;
static double &ahora = motorAhora, ahoraReal;
static float &paso = motorPaso;
float motorPasoReal;
static float &pasoReal = motorPasoReal, escala = 1;
static double fijo;
static int cuadro, errores, omitidos;
size_t motorLimiteMemoria = 6 * 1024 * 1024;
long long motorHoraFija = 0;
time_t hora() { return motorHoraFija ? (time_t)motorHoraFija : time(nullptr); }

// ---- parejas entre el motor y la logica ----
#ifdef MAQUINA
Clase *claseUnity(const char *n) { static std::map<std::string, Clase *> m; auto i = m.find(n); return i != m.end() ? i->second : m[n] = vm::claseUnity(n); }
static bool esGuion(Clase *k) { return vm::esGuion(k); }
#else
static bool esGuion(Clase *k) { for (Clase *const *g = clases_guion; *g; g++) if (*g == k) return true; return false; }
Clase *claseUnity(const char *n) {
    static std::map<std::string, Clase *> m;
    if (m.empty()) for (Clase *const *k = clases_todas; *k; k++) if (!strncmp((*k)->ns ? (*k)->ns : "", "UnityEngine", 11)) m[(*k)->nombre] = *k;
    auto it = m.find(n);
    return it == m.end() ? nullptr : it->second;
}
#endif
static const struct { int id; const char *n; } kNombres[] = {{1, "GameObject"}, {4, "Transform"}, {20, "Camera"}, {23, "MeshRenderer"}, {28, "Texture2D"}, {33, "MeshFilter"},
    {50, "Rigidbody2D"}, {61, "BoxCollider2D"}, {81, "AudioListener"}, {82, "AudioSource"}, {95, "Animator"}, {198, "ParticleSystem"}, {199, "ParticleSystemRenderer"},
    {21, "Material"}, {43, "Mesh"}, {48, "Shader"}, {49, "TextAsset"}, {65, "BoxCollider"}, {74, "AnimationClip"}, {83, "AudioClip"}, {84, "RenderTexture"}, {96, "TrailRenderer"}, {128, "Font"},
    {241, "AudioMixer"}, {245, "AudioMixerSnapshot"}, {687078895, "SpriteAtlas"}, {212, "SpriteRenderer"}, {213, "Sprite"}, {222, "CanvasRenderer"}, {223, "Canvas"}, {224, "RectTransform"}, {225, "CanvasGroup"}};
static Clase *claseGuion(const std::string &esp, const std::string &nom) {
    static std::map<std::string, Clase *> m;
#ifdef MAQUINA
    if (!m.count(esp + "." + nom)) m[esp + "." + nom] = vm::claseGuion(esp, nom);
#else
    if (m.empty()) for (Clase *const *k = clases_guion; *k; k++) m[std::string((*k)->ns) + "." + (*k)->nombre] = *k;
#endif
    auto it = m.find(esp + "." + nom);
    return it == m.end() ? nullptr : it->second;
}
template <class F> static bool protege(const char *donde, F f);
// Los datos sueltos se nombran unos a otros: se crean al nombrarlos y se rellenan despues, por turno.
static std::vector<Cosa *> cola;
static int leyendo;
static void leeCola() {
    leyendo++;
    while (!cola.empty()) {
        Cosa *s = cola.back(); cola.pop_back();
        const Archivo *de = s->esComp() ? ((Guion *)s)->de : ((Suelto *)s)->de;
        Des r{de->lector(s->esComp() ? ((Guion *)s)->datos : ((Suelto *)s)->datos), de};
        r.l.salta(12 + 4 + 12); r.l.cadena();
        Clase *k = ((Obj *)s->man)->k;
        if (guardable(k)) protege(k->nombre, [&] { leeDatos(k, s->man, r); });
        if (r.l.mal || r.l.p != r.l.fin) anota("AVISO datos de %s (%s): sobran %d bytes%s", k->nombre, s->nombre.c_str(), (int)(r.l.fin - r.l.p), r.l.mal ? " (mal leidos)" : "");
    }
    leyendo--;
}
static Obj *manSuelto(Suelto *s) {
    Clase *k = claseGuion(s->espacio, s->guion);
    if (!k) { static std::map<std::string, bool> d; if (!d[s->guion]) { d[s->guion] = true; anota("datos aun sin traducir: %s", s->guion.c_str()); } return nullptr; }
    Obj *o = nuevo(k);
    ob(o)->f_m_CachedPtr = (iptr)(Cosa *)s; s->man = o;
    if (k->ctor) protege(k->nombre, [&] { construye(k, o); });
    cola.push_back(s);
    if (!leyendo) leeCola();
    return o;
}
static bool creaGuion(Guion *g, Clase *k);
static Obj *manMolde(Guion *g) {  // los guiones de un molde se leen cuando alguien los nombra
    if (!g->nodo || !g->nodo->molde || !g->de) return nullptr;
    Clase *k = claseGuion(g->espacio, g->nombre);
    if (!k) return nullptr;
    creaGuion(g, k);
    cola.push_back(g);
    if (!leyendo) leeCola();
    return (Obj *)g->man;
}
Obj *man(Cosa *c) {
    if (!c || c->rota) return nullptr;
    if (c->man) return (Obj *)c->man;
    if (c->clase == 114) return c->esComp() ? manMolde((Guion *)c) : manSuelto((Suelto *)c);
    Clase *k = nullptr;
    for (auto &x : kNombres) if (x.id == c->clase) k = claseUnity(x.n);
    if (!k && c->clase == 224) k = claseUnity("Transform");
    if (!k || !k->nvt) return nullptr;
    Obj *o = nuevo(k);
    ob(o)->f_m_CachedPtr = (iptr)c;
    c->man = o;
    return o;
}
Cosa *cosa(Obj *o) { Cosa *c = (Cosa *)ob(nn(o))->f_m_CachedPtr; if (!c) lanza(E_NULO, "el objeto ya no existe"); return c; }

Obj *Des::ref(Clase *k) {
    Ref r = l.ref();
    Obj *o = r.id ? man(W->cosa(a, r)) : nullptr;
    return es(o, k) ? o : nullptr;
}

// ---- llamadas protegidas a la logica ----
static void cuenta(Obj *e, const char *donde) {
    errores++;
    if (errores <= 50) anota("EXCEPCION en %s: %s: %s", donde, e->k->nombre, texto_de(CAMPO(Obj *, System_Exception, "System.Exception", _message, e)).c_str());
}
template <class F> CON_CAPTURA static bool protege(const char *donde, F f) {
    Marco x0;
#ifdef MAQUINA
    uint64_t *const base = vm::entra();
#endif
    MARCO(0);
    if (SJ(x0.jb)) {
        cima_exc = x0.prev;
#ifdef MAQUINA
        vm::sale(base);
#endif
        cuenta(exc_act, donde); exc_act = nullptr; return false;
    }
    f();
    cima_exc = x0.prev;
    return true;
}
static const Mensaje *mensaje(Clase *k, int t) { for (int i = 0; i < k->nmsg; i++) if (k->msg[i].tipo == t) return &k->msg[i]; return nullptr; }

void motorProtege(const char *donde, const std::function<void()> &f) { protege(donde, f); }

// ---- corrutinas ----
struct Corrutina { Guion *g; Obj *it, *co; double hasta; Corrutina *espera; bool fin; };
static std::vector<Corrutina *> corr;
static Corrutina *lanzaCorr(Guion *g, Obj *it);
static void avanzaCorr(Corrutina *c) {
    c->hasta = -1; c->espera = nullptr;
    Obj *v = nullptr;
    bool sigue = false;
    protege(c->it->k->nombre, [&] {
        void *const *t = itf(c->it->k, &K_System_Collections_IEnumerator);
        sigue = logica<uint8_t>(t[0], c->it) != 0;
        if (sigue) v = logica<Obj *>(t[1], c->it);
    });
    if (!sigue || c->g->rota) { c->fin = true; return; }
    if (!v) return;  // siguiente cuadro
    static Clase *kSeg = claseUnity("WaitForSeconds"), *kCor = claseUnity("Coroutine");
    if (kSeg && es(v, kSeg)) c->hasta = ahora + CAMPO(float, UnityEngine_WaitForSeconds, "UnityEngine.WaitForSeconds", m_Seconds, v);
    else if (kCor && es(v, kCor)) { for (Corrutina *o : corr) if (o->co == v && !o->fin) c->espera = o; }
    else if (es(v, &K_System_Collections_IEnumerator)) c->espera = lanzaCorr(c->g, v);
    else if (!strcmp(v->k->nombre, "WaitForEndOfFrame")) {}  // siguiente cuadro
    else if (!strcmp(v->k->nombre, "WaitForFixedUpdate")) c->hasta = ahora + 0.02;
    else { static std::map<Clase *, bool> d; if (!d[v->k]) { d[v->k] = true; anota("SIN HACER: espera %s", v->k->nombre); } }
}
static Corrutina *lanzaCorr(Guion *g, Obj *it) {
    Corrutina *c = new Corrutina{g, it, nullptr, -1, nullptr, false};
    c->co = nuevo(&K_UnityEngine_Coroutine);
    CAMPO(iptr, UnityEngine_Coroutine, "UnityEngine.Coroutine", m_Ptr, c->co) = (iptr)c;
    corr.push_back(c);
    avanzaCorr(c);
    return c;
}
static void paraCorr(Guion *g) { for (Corrutina *c : corr) if (c->g == g) c->fin = true; }
static void corrutinas() {
    size_t n = corr.size();  // las que nacen ahora ya han dado su primer paso
    for (size_t i = 0; i < n; i++) {
        Corrutina *c = corr[i];
        if (c->fin || ahora < c->hasta || (c->espera && !c->espera->fin)) continue;
        avanzaCorr(c);
    }
}
static void sueltaCorr() {
    for (Corrutina *c : corr) {
        if (c->g->rota) c->fin = true;
        if (c->espera && c->espera->fin) { c->espera = nullptr; c->hasta = 0; }
    }
    corr.erase(std::remove_if(corr.begin(), corr.end(), [](Corrutina *c) { if (!c->fin) return false; CAMPO(iptr, UnityEngine_Coroutine, "UnityEngine.Coroutine", m_Ptr, c->co) = 0; delete c; return true; }), corr.end());
}

// ---- vida de los guiones ----
void manda(Guion *g, int t) {
    Clase *k = (Clase *)g->k;
    const Mensaje *m = mensaje(k, t);
    if (!m) return;
    Obj *o = (Obj *)g->man, *it = nullptr;
    protege(k->nombre, [&] { if (m->corrutina) it = logica<Obj *>(m->f, o); else logica<void>(m->f, o); });
    if (it) lanzaCorr(g, it);
}
static bool oye(Guion *g, int t) { if (!g->oye) { Clase *k = (Clase *)g->k; g->oye = 1u << 31; for (int i = 0; k && i < k->nmsg; i++) g->oye |= 1u << k->msg[i].tipo; } return g->oye >> t & 1; }
static bool vivo(Guion *g) { return !g->rota && g->man && g->enc && g->nodo->visible; }
static void revisa(Guion *g) {  // lleva el guion al estado que le toca
    if (g->rota || !g->man) return;
    if (g->nodo->visible && !g->despierto) { g->despierto = true; manda(g, M_AWAKE); }
    if (vivo(g) && !g->encendido) { g->encendido = true; manda(g, M_ENABLE); }
    else if (!vivo(g) && g->encendido) { g->encendido = false; manda(g, M_DISABLE); }
    if (!g->nodo->visible) paraCorr(g);
}
void mandaRama(Nodo *n, int t, bool hijos) {
    for (size_t i = 0; i < n->comps.size(); i++) if (n->comps[i]->clase == 114) { Guion *g = (Guion *)n->comps[i].get(); if (g->encendido && !g->rota) manda(g, t); }
    if (hijos) for (size_t i = 0; i < n->sitio->hijos.size(); i++) mandaRama(n->sitio->hijos[i]->nodo, t, true);
}
void revisaRama(Nodo *n) {
    for (size_t i = 0; i < n->comps.size(); i++) if (n->comps[i]->clase == 114) revisa((Guion *)n->comps[i].get());
    for (size_t i = 0; i < n->sitio->hijos.size(); i++) revisaRama(n->sitio->hijos[i]->nodo);
}
static bool creaGuion(Guion *g, Clase *k) {
    g->k = k; g->clase = 114;
    Obj *o = nuevo(k);
    g->man = o;
    ob(o)->f_m_CachedPtr = (iptr)g;
    return !k->ctor || protege(k->nombre, [&] { construye(k, o); });
}

static void iniciaNuevos() {  // guiones de la escena recien cargada
    std::map<std::string, int> fuera;
    std::vector<Guion *> v;
    omitidos = 0;
    for (Guion *g : W->guiones) if (!g->man && !g->rota) v.push_back(g);
    leyendo++;
    for (Guion *g : v) {
        Clase *k = claseGuion(g->espacio, g->nombre);
        if (!k) { fuera[g->nombre]++; omitidos++; } else creaGuion(g, k);
    }
    for (Guion *g : v) if (g->man) {
        Des r{g->de->lector(g->datos), g->de};
        r.l.salta(12 + 4 + 12); r.l.cadena();
        Clase *k = (Clase *)g->k;
        if (guardable(k)) protege(k->nombre, [&] { leeDatos(k, g->man, r); });
        if (r.l.mal || r.l.p != r.l.fin) anota("AVISO datos de %s: sobran %d bytes%s", k->nombre, (int)(r.l.fin - r.l.p), r.l.mal ? " (mal leidos)" : "");
    }
    leyendo--;
    leeCola();
    for (Guion *g : v) revisa(g);
    std::string s;
    for (auto &f : fuera) s += " " + f.first + (f.second > 1 ? " x" + std::to_string(f.second) : "");
    if (!s.empty()) anota("guiones aun sin traducir:%s", s.c_str());
}

// ---- cambio de escena ----
static const char *const kEscenas[] = {"GameInitialization", "TitleScreen", "Combat", "Credits", "Diorama", "ResetGameState"};
static int sigEscena = -1, escenaAct = 0;
void pideEscena(const std::string &nombre, int num) {
    if (!nombre.empty()) { num = -1; for (int i = 0; i < 6; i++) if (nombre == kEscenas[i]) num = i; }
    if (num < 0 || num > 5) { anota("JUEGO: no existe la escena %s", nombre.c_str()); return; }
    sigEscena = num;
}
int escenaActual() { return escenaAct; }
int motorEscena() { return escenaAct; }
static void tamanoCambiado(Nodo *n) { mandaRama(n, M_TAMANO, false); }
void motorInicia(Mundo &w, int num) { W = &w; escenaAct = num; alCambiarTamano = tamanoCambiado; iniTextos(); iniciaNuevos(); }

static void raicesMotor();
static void rompe(Nodo *n);
static void despide(Nodo *n) {
    for (size_t i = 0; i < n->comps.size(); i++) if (n->comps[i]->clase == 114) { Guion *g = (Guion *)n->comps[i].get(); if (g->man && g->despierto && !g->rota && !g->despedido) { g->despedido = true; manda(g, M_DESTROY); } }
    for (size_t i = 0; i < n->sitio->hijos.size(); i++) despide(n->sitio->hijos[i]->nodo);
}
static void rompe(Comp *c) {
    if (c->rota) return;
    if (c->clase == 114 && c->man) {
        Guion *g = (Guion *)c;
        if (g->encendido) { g->encendido = false; manda(g, M_DISABLE); }
        if (g->despierto && !g->despedido) { g->despedido = true; manda(g, M_DESTROY); }
        paraCorr(g);
    }
    if (c->clase == 82) audio::para(c);
    c->rota = W->sucio = true;
    if (c->man) ob(c->man)->f_m_CachedPtr = 0;
}
static void rompe(Nodo *n) {
    if (n->rota) return;
    // Primero se apaga la rama entera con todo aun vivo, como hace Unity; luego se avisa y se tira.
    if (n->visible) { n->activo = false; W->activa(n); revisaRama(n); }
    despide(n);
    for (size_t i = n->sitio->hijos.size(); i-- > 0;) rompe(n->sitio->hijos[i]->nodo);
    for (size_t i = n->comps.size(); i-- > 0;) rompe(n->comps[i].get());
    n->rota = W->sucio = true;
    if (n->man) ob(n->man)->f_m_CachedPtr = 0;
}
static std::vector<std::pair<Obj *, double>> porRomper;
static void rompeCosa(Cosa *c) {
    if (c->clase == 1) rompe((Nodo *)c);
    else if (c->esComp()) rompe((Comp *)c);
    else if (c->clase == 43 || c->clase == 21) {  // creados por el juego
        if (c->man) ob(c->man)->f_m_CachedPtr = 0;
        c->man = nullptr; c->rota = true;
        if (c->clase == 43) { Malla *m = (Malla *)c; m->pos = {}; m->uv = {}; m->col = {}; m->ind = {}; }
    }
}
void motorRompe(Cosa *c) { rompeCosa(c); }
struct Llamada { Guion *g; const Nombrado *n; double t; float rep; };
static std::vector<Llamada> llamadas;  // Invoke e InvokeRepeating
static void llama() {
    for (size_t i = 0; i < llamadas.size();) {
        Llamada &l = llamadas[i];
        if (l.g->rota) { llamadas.erase(llamadas.begin() + i); continue; }
        if (l.t > ahora) { i++; continue; }
        Guion *g = l.g; const Nombrado *n = l.n;
        if (l.rep > 0) { l.t += l.rep; i++; } else llamadas.erase(llamadas.begin() + i);
        protege(n->nombre, [&] { llamaNombrado(n, (Obj *)g->man, nullptr); });
    }
}
static void cambiaEscena() {
    int num = sigEscena; sigEscena = -1;
    for (size_t i = 0; i < W->nodos.size(); i++) { Nodo *n = W->nodos[i].get(); if (!n->sitio->padre && !n->eterno) rompe(n); }
    for (size_t i = 0; i < llamadas.size();) if (llamadas[i].g->rota) llamadas.erase(llamadas.begin() + i); else i++;
    sueltaCorr();
    W->barre();
    limpia(raicesMotor, true);  // con la pantalla en negro no se nota
    escenaAct = num;
    if (!W->cargaEscena("level" + std::to_string(num))) { anota("ERROR: no se pudo cargar la escena %s", kEscenas[num]); return; }
    iniciaNuevos();
    protege("sceneLoaded", [] { V_UnityEngine_SceneManagement_Scene s{}; s.f_m_Handle = 1; x_escena(s, 0); });
    for (auto &a : W->avisos) anota("AVISO %s", a.c_str());
    W->avisos.clear();
    anota("escena %s: %d objetos, %d guiones", kEscenas[num], (int)W->nodos.size(), (int)W->guiones.size());
}

// ---- mando ----
static float mando[28];
struct Pulsa { int desde, control, dura; };
static std::vector<Pulsa> pulsaciones;
static const char *const kControles[28] = {"buttonSouth", "buttonEast", "buttonWest", "buttonNorth", "dpad/up", "dpad/down", "dpad/left", "dpad/right", "leftShoulder", "rightShoulder", "leftTrigger", "rightTrigger",
    "start", "select", "leftStickPress", "rightStickPress", "leftStick/up", "leftStick/down", "leftStick/left", "leftStick/right", "rightStick/up", "rightStick/down", "rightStick/left", "rightStick/right", "vitaL", "vitaR", "toqueIzq", "toqueDer"};
static int botDesde = 0, botModo = -1, botPulsa = -1, botHasta = 0; static uint32_t botAzar;
static void juegaBot() {  // jugador automatico de src/cs/Bot.cs
    if (botModo < 0 || cuadro < botDesde || cuadro < botHasta) return;
    botAzar ^= botAzar << 13; botAzar ^= botAzar >> 17; botAzar ^= botAzar << 5;
    botPulsa = -1; protege("bot", [] { botPulsa = x_bot((int32_t)(botAzar >> 4 & 0xffffff), botModo); });
    botHasta = cuadro + (botPulsa < 0 ? 6 : botPulsa >= 100 ? 50 : 10); if (botPulsa >= 100) botPulsa -= 100;
}
void motorMando(const float *c) { memcpy(mando, c, sizeof mando); }
bool motorBotones(const std::string &ruta) {
    FILE *f = fopen(ruta.c_str(), "r");
    if (!f) return false;
    int d, n; char c[32];
    while (fscanf(f, "%d %31s %d", &d, c, &n) == 3) if (!strcmp(c, "BOT")) { botDesde = d; botModo = n; botAzar = (uint32_t)n * 7919 + 1; } else for (int i = 0; i < 28; i++) if (!strcmp(c, kControles[i])) pulsaciones.push_back({d, i, n});
    fclose(f);
    return true;
}
static float entrega[28];  // lo que ve el juego, una vez pasado el menu MODS
float n_UnityEngine_InputSystem_VitaMando_Lee(int32_t i) { return i == 28 ? mods.toque : i < 0 || i > 28 ? 0 : entrega[i]; }  // 28: si el tactil esta puesto
static float crudo(int i) {
    for (auto &p : pulsaciones) if (p.control == i && cuadro >= p.desde && cuadro < p.desde + p.dura) return 1;
    return mando[i];
}

static void raicesMotor() {
    for (auto *v : {&W->nodos, &W->moldes}) for (auto &n : *v) { marca((Obj *)n->man); for (auto &c : n->comps) marca((Obj *)c->man); }
    W->recursos([](Cosa *c) { marca((Obj *)c->man); });
    for (Corrutina *c : corr) { marca(c->it); marca(c->co); }
    for (auto &p : porRomper) marca(p.first);
}

void motorCuadro(float dt) {
    cuadro++;
    float c[28]; for (int i = 0; i < 28; i++) c[i] = crudo(i);
    if (modsCuadro(c, entrega)) return;  // menu MODS abierto: la partida espera
    pasoReal = dt; paso = dt * escala; ahora += paso; ahoraReal += dt;
    juegaBot();
    if (botPulsa >= 0 && botPulsa < 28 && cuadro < botHasta - 5) entrega[botPulsa] = 1;  // el jugador de pruebas no pasa por el retraso de SELECT
    protege("entrada", [] { x_entrada(); });
    auto &g = W->guiones;
    for (Guion *n : W->nuevos) g.insert(std::upper_bound(g.begin(), g.end(), n, [](const Guion *a, const Guion *b) { return a->turno < b->turno; }), n);
    W->nuevos.clear();
    for (size_t i = 0; i < g.size(); i++) if (vivo(g[i]) && !g[i]->empezado) { g[i]->empezado = true; manda(g[i], M_START); }
    for (fijo += paso; fijo >= 0.02; fijo -= 0.02) {
        for (size_t i = 0, n = g.size(); i < n; i++) if (oye(g[i], M_FIXED) && vivo(g[i]) && g[i]->empezado) manda(g[i], M_FIXED);
        fisica(0.02f);
    }
    for (int t : {(int)M_UPDATE, -1, (int)M_LATE}) {
        if (t < 0) { llama(); corrutinas(); animaciones(paso); particulas(paso); continue; }
        for (size_t i = 0, n = g.size(); i < n; i++) if (oye(g[i], t) && vivo(g[i]) && g[i]->empezado) manda(g[i], t);
    }
    for (size_t i = 0; i < porRomper.size();) {
        if (porRomper[i].second > ahora) { i++; continue; }
        Obj *o = porRomper[i].first;
        porRomper.erase(porRomper.begin() + i);
        Cosa *c = (Cosa *)ob(o)->f_m_CachedPtr;
        if (!c) continue;
        rompeCosa(c);
    }
    protege("lienzos", [] { x_lienzos(); });
    if (sigEscena >= 0) cambiaEscena();
    sueltaCorr();
    W->barre();
    if (!motorLimiteMemoria) limpia(raicesMotor, true);
    else if (barreMemoria(4000) && memoria.desde > motorLimiteMemoria) limpia(raicesMotor, false);
}
EstadoMotor motorEstado() {
    int n = 0;
    for (Guion *g : W->guiones) n += g->man != nullptr;
    return {n, omitidos, (int)corr.size(), errores, ahora, memoria.bytes, memoria.objetos, memoria.limpiezas};
}

// ==== copiar objetos en marcha (Instantiate) ====
Obj *Cop::ref(Obj *o) {
    if (!o) return nullptr;
    Cosa *c = (Cosa *)ob(o)->f_m_CachedPtr;
    if (!c) return nullptr;
    auto it = m.find(c);
    return it == m.end() ? o : man((Cosa *)it->second);
}
static Nodo *copiaRama(Nodo *n, Sitio *padre, Cop &r, std::vector<std::pair<Guion *, Guion *>> &g) {
    auto u = std::make_unique<Nodo>();
    Nodo *x = u.get();
    x->clase = 1; x->id = W->nuevoId(); x->nombre = n->nombre; x->activo = n->activo; x->visible = false; x->capa = n->capa; x->etiqueta = n->etiqueta;
    r.m[n] = x;
    W->nodos.push_back(std::move(u));
    for (size_t i = 0; i < n->comps.size(); i++) {
        Comp *c = n->comps[i].get();
        if (c->rota) continue;
        if (c->clase == 114) man(c);
        std::unique_ptr<Comp> d(c->copia());
        d->man = nullptr; d->id = 0;
        r.m[c] = d.get();
        if (c == n->sitio) { x->sitio = (Sitio *)d.get(); x->sitio->hijos.clear(); x->sitio->padre = padre; if (padre) padre->hijos.push_back(x->sitio); }
        else if (c->clase == 114) { Guion *e = (Guion *)d.get(); e->despedido = e->despierto = e->encendido = e->empezado = false; g.push_back({(Guion *)c, e}); }
        else if (c->clase == 95) { Animador *a = (Animador *)d.get(); a->pistas.clear(); a->par.clear(); a->listo = a->enlazado = false; }
        else if (c->clase == 198) { Polvo *p = (Polvo *)d.get(); p->m.clear(); p->viva = false; p->az = 0; }
        else if (c->clase == 222) ((Pintor *)d.get())->m = Malla();
        else if (c->clase == 223) ((Lienzo *)d.get())->lista.clear();
        W->pon(x, std::move(d));
    }
    for (size_t i = 0; i < n->sitio->hijos.size(); i++) copiaRama(n->sitio->hijos[i]->nodo, x->sitio, r, g);
    return x;
}
static Obj *copiaObj(Obj *o, Obj *padre, bool quieto, const float *pos, const float *giro) {
    Cosa *c = cosa(o);
    if (c->clase != 1 && !c->esComp()) {
        if (c->clase == 21) { auto m = std::make_unique<Material>(*(Material *)c); m->man = nullptr; m->nombre += " (Instance)"; return man(W->anade(std::move(m))); }
        if (c->clase == 114) {
            auto s = std::make_unique<Suelto>(); s->clase = 114; s->nombre = c->nombre + "(Clone)";
            Obj *d = nuevo(o->k); Cosa *q = W->anade(std::move(s)); q->man = d; ob(d)->f_m_CachedPtr = (iptr)q;
            Cop r; r.m[c] = q;
            protege(o->k->nombre, [&] { construye(o->k, d); copiaDatos(o->k, d, o, r); });
            return d;
        }
        anota("SIN HACER: copiar %s", o->k->nombre);
        return o;
    }
    Nodo *n = c->clase == 1 ? (Nodo *)c : ((Comp *)c)->nodo;
    Cop r;
    std::vector<std::pair<Guion *, Guion *>> g;
    Nodo *x = copiaRama(n, nullptr, r, g);
    x->nombre += "(Clone)";
    leyendo++;  // la copia no puede quedar a medias: primero todos los guiones, luego sus datos
    for (auto &p : g) if (p.first->man) creaGuion(p.second, ((Obj *)p.first->man)->k);
    leyendo--;
    leeCola();
    for (auto &p : g) if (p.second->man) { Clase *k = ((Obj *)p.second->man)->k; protege(k->nombre, [&] { copiaDatos(k, p.second->man, p.first->man, r); }); }
    Obj *t = man(x->sitio);
    bool act = x->activo; x->activo = false;  // que nada despierte antes de estar en su sitio
    if (padre) n_UnityEngine_Transform_SetParent(t, padre, quieto);
    if (pos) n_UnityEngine_Transform_set_position_Injected(t, (iptr)pos);
    if (giro) n_UnityEngine_Transform_set_rotation_Injected(t, (iptr)giro);
    if (!padre) recalcula(x->sitio);
    for (auto &p : g) if (p.second->man) W->nuevos.push_back(p.second);
    x->activo = act; W->activa(x);
    revisaRama(x);
    return man((Cosa *)r.m[c]);
}
Obj *n_UnityEngine_Object_Internal_CloneSingle(Obj *o) { return copiaObj(o, nullptr, false, nullptr, nullptr); }
Obj *n_UnityEngine_Object_Internal_CloneSingleWithParent(Obj *o, Obj *p, uint8_t quieto) { return copiaObj(o, p, quieto, nullptr, nullptr); }
Obj *n_UnityEngine_Object_Internal_InstantiateSingle_Injected(Obj *o, iptr pos, iptr giro) { return copiaObj(o, nullptr, false, (float *)pos, (float *)giro); }
Obj *n_UnityEngine_Object_Internal_InstantiateSingleWithParent_Injected(Obj *o, Obj *p, iptr pos, iptr giro) { return copiaObj(o, p, false, (float *)pos, (float *)giro); }

// ==== funciones internas de UnityEngine ====
float n_UnityEngine_Time_get_deltaTime() { return paso; }
float n_UnityEngine_Time_get_unscaledDeltaTime() { return pasoReal; }
float n_UnityEngine_Time_get_time() { return (float)ahora; }
float n_UnityEngine_Time_get_unscaledTime() { return (float)ahoraReal; }
float n_UnityEngine_Time_get_realtimeSinceStartup() { return (float)ahoraReal; }
float n_UnityEngine_Time_get_timeScale() { return escala; }
void n_UnityEngine_Time_set_timeScale(float v) { escala = v; }
int32_t n_UnityEngine_Time_get_frameCount() { return cuadro; }

void n_UnityEngine_DebugLogHandler_Internal_Log(int32_t nivel, int32_t, Obj *m, Obj *) { anota("JUEGO(%d): %s", (int)nivel, texto_de(m).c_str()); }

Obj *n_UnityEngine_Object_GetName(Obj *o) { Cosa *c = cosa(o); return cad_de(c->esComp() ? ((Comp *)c)->nodo->nombre.c_str() : c->nombre.c_str()); }
void n_UnityEngine_Object_SetName(Obj *o, Obj *n) { Cosa *c = cosa(o); (c->esComp() ? ((Comp *)c)->nodo : c)->nombre = texto_de(n); }
Obj *n_UnityEngine_Object_ToString__Object(Obj *o) { return cad_de((texto_de(n_UnityEngine_Object_GetName(o)) + " (UnityEngine." + o->k->nombre + ")").c_str()); }
int32_t n_UnityEngine_Object_get_hideFlags(Obj *) { return 0; }
void n_UnityEngine_Object_set_hideFlags(Obj *, int32_t) {}  // solo afecta al editor
void n_UnityEngine_Object_DontDestroyOnLoad(Obj *o) { Cosa *c = cosa(o); Sitio *s = (c->clase == 1 ? (Nodo *)c : ((Comp *)c)->nodo)->sitio; while (s->padre) s = s->padre; s->nodo->eterno = true; }
void n_UnityEngine_Object_Destroy__Object_r4(Obj *o, float t) { if (o && ob(o)->f_m_CachedPtr) porRomper.push_back({o, t > 0 ? ahora + t : 0}); }
void n_UnityEngine_Object_DestroyImmediate(Obj *o, uint8_t) { if (o && ob(o)->f_m_CachedPtr) rompeCosa(cosa(o)); }

Obj *n_UnityEngine_Component_get_gameObject(Obj *o) { return man(comp(o)->nodo); }
Obj *n_UnityEngine_Component_get_transform(Obj *o) { return man(comp(o)->nodo->sitio); }
Obj *buscaComp(Nodo *n, Clase *k) { for (auto &c : n->comps) if (!c->rota) { Obj *o = man(c.get()); if (es(o, k)) return o; } return nullptr; }
Clase *deTipo(Obj *t) { return ((TipoObj *)nn(t))->c; }
// Unity devuelve el resultado justo delante de la direccion recibida.
void n_UnityEngine_Component_GetComponentFastPath(Obj *o, Obj *t, iptr p) { ((Obj **)p)[-1] = buscaComp(comp(o)->nodo, deTipo(t)); }
void n_UnityEngine_GameObject_GetComponentFastPath(Obj *o, Obj *t, iptr p) { ((Obj **)p)[-1] = buscaComp(nodo(o), deTipo(t)); }
Obj *n_UnityEngine_GameObject_GetComponent__Type(Obj *o, Obj *t) { return buscaComp(nodo(o), deTipo(t)); }

void n_UnityEngine_GameObject_Internal_CreateGameObject(Obj *o, Obj *nom) { Nodo *n = W->nuevoNodo(nom ? texto_de(nom) : "New Game Object"); n->man = nn(o); ob(o)->f_m_CachedPtr = (iptr)(Cosa *)n; }
Obj *n_UnityEngine_GameObject_get_transform(Obj *o) { return man(nodo(o)->sitio); }
void n_UnityEngine_GameObject_set_isStatic(Obj *, uint8_t) {}
int32_t n_UnityEngine_GameObject_get_layer(Obj *o) { return nodo(o)->capa; }
void n_UnityEngine_GameObject_set_layer(Obj *o, int32_t v) { nodo(o)->capa = v; }
uint8_t n_UnityEngine_GameObject_get_activeSelf(Obj *o) { return nodo(o)->activo; }
uint8_t n_UnityEngine_GameObject_get_activeInHierarchy(Obj *o) { return nodo(o)->visible; }
void n_UnityEngine_GameObject_SetActive(Obj *o, uint8_t v) { Nodo *n = nodo(o); if (n->activo == (v != 0)) return; n->activo = v; W->activa(n); revisaRama(n); }
Obj *n_UnityEngine_GameObject_Internal_AddComponentWithType(Obj *o, Obj *t) {
    Nodo *n = nodo(o); Clase *k = deTipo(t);
    static Clase *kGraf = claseUnity("Graphic"), *kPin = claseUnity("CanvasRenderer"), *kTR = claseUnity("RectTransform");
    if (k == kTR || (kGraf && asignable(k, kGraf))) {  // la interfaz necesita anclas y pintor
        Sitio *s = n->sitio;
        if (!s->rect) { s->rect = true; s->clase = 224; if (s->man) ((Obj *)s->man)->k = kTR; desdePos(s); encaja(s); }
        if (k == kTR) return man(s);
        if (!buscaComp(n, kPin)) { auto p = std::make_unique<Pintor>(); p->clase = 222; W->pon(n, std::move(p)); }
    }
    if (esGuion(k)) {
        auto u = std::make_unique<Guion>(); Guion *p = u.get();
        p->nombre = k->nombre;
        W->pon(n, std::move(u)); W->nuevos.push_back(p);
        creaGuion(p, k); revisa(p);
        return man(p);
    }
    for (auto &x : kNombres) if (!strcmp(x.n, k->nombre)) {
        std::unique_ptr<Comp> c = x.id == 212 ? std::make_unique<Dibujable>() : nullptr;
        if (x.id == 222) c = std::make_unique<Pintor>(); else if (x.id == 223) c = std::make_unique<Lienzo>(); else if (x.id == 225) c = std::make_unique<Grupo>(); else if (x.id == 82) c = std::make_unique<Fuente>(); else if (!c) c = std::make_unique<Comp>();
        c->clase = x.id; Comp *p = c.get(); W->pon(n, std::move(c));
        return man(p);
    }
    anota("SIN HACER: AddComponent(%s)", k->nombre);
    return nullptr;
}
uint8_t n_UnityEngine_Behaviour_get_enabled(Obj *o) { return comp(o)->enc; }
void n_UnityEngine_Behaviour_set_enabled(Obj *o, uint8_t v) { Comp *c = comp(o); c->enc = v; if (c->clase == 114) revisa((Guion *)c); else if (c->clase == 223) mandaRama(c->nodo, M_LIENZO, true); }
uint8_t n_UnityEngine_Behaviour_get_isActiveAndEnabled(Obj *o) { Comp *c = comp(o); return c->enc && c->nodo->visible; }
uint8_t n_UnityEngine_Renderer_get_enabled(Obj *o) { return comp(o)->enc; }
void n_UnityEngine_Renderer_set_enabled(Obj *o, uint8_t v) { comp(o)->enc = v; }

uint8_t n_UnityEngine_MonoBehaviour_IsObjectMonoBehaviour(Obj *o) { return comp(o)->clase == 114; }
Obj *n_UnityEngine_MonoBehaviour_StartCoroutineManaged2(Obj *o, Obj *it) {
    Guion *g = (Guion *)comp(o);
    if (!g->nodo->visible) { anota("JUEGO: corrutina en un objeto apagado (%s)", g->nodo->nombre.c_str()); return nullptr; }
    Obj *co = lanzaCorr(g, nn(it))->co;
    return co;
}
void n_UnityEngine_MonoBehaviour_StopCoroutineManaged(Obj *, Obj *co) { if (auto *c = (Corrutina *)CAMPO(iptr, UnityEngine_Coroutine, "UnityEngine.Coroutine", m_Ptr, nn(co))) c->fin = true; }
void n_UnityEngine_MonoBehaviour_StopCoroutineFromEnumeratorManaged(Obj *o, Obj *it) { Guion *g = (Guion *)comp(o); for (Corrutina *c : corr) if (c->g == g && c->it == it) c->fin = true; }
void n_UnityEngine_MonoBehaviour_StopAllCoroutines(Obj *o) { paraCorr((Guion *)comp(o)); }
void n_UnityEngine_Coroutine_ReleaseCoroutine(iptr) {}

void n_UnityEngine_MonoBehaviour_Internal_CancelInvokeAll(Obj *o) { Comp *c = comp(o); llamadas.erase(std::remove_if(llamadas.begin(), llamadas.end(), [&](const Llamada &l) { return l.g == c; }), llamadas.end()); }
void n_UnityEngine_MonoBehaviour_InvokeDelayed(Obj *o, Obj *n, float t, float rep) {
    const Nombrado *m = buscaNombrado(o->k, texto_de(n));
    if (m) llamadas.push_back({(Guion *)comp(o), m, ahora + t, rep}); else anota("JUEGO: Invoke de %s sin metodo en %s", texto_de(n).c_str(), o->k->nombre);
}

Mat34 mundoDe(const Sitio *s) { Mat34 m = matrizDe(*s); for (s = s->padre; s; s = s->padre) m = por(matrizDe(*s), m); return m; }
void n_UnityEngine_Transform_get_localPosition_Injected(Obj *o, iptr r) { memcpy((void *)r, sitio(o)->pos, 12); }
void n_UnityEngine_Transform_set_localPosition_Injected(Obj *o, iptr v) { memcpy(sitio(o)->pos, (void *)v, 12); desdePos(sitio(o)); }
void n_UnityEngine_Transform_get_localScale_Injected(Obj *o, iptr r) { memcpy((void *)r, sitio(o)->esc, 12); }
void n_UnityEngine_Transform_set_localScale_Injected(Obj *o, iptr v) { memcpy(sitio(o)->esc, (void *)v, 12); }
void n_UnityEngine_Transform_get_localRotation_Injected(Obj *o, iptr r) { memcpy((void *)r, sitio(o)->giro, 16); }
void n_UnityEngine_Transform_set_localRotation_Injected(Obj *o, iptr v) { memcpy(sitio(o)->giro, (void *)v, 16); }
void n_UnityEngine_Transform_get_position_Injected(Obj *o, iptr r) { Mat34 m = mundoDe(sitio(o)); for (int i = 0; i < 3; i++) ((float *)r)[i] = m.m[i * 4 + 3]; }
void n_UnityEngine_Transform_set_position_Injected(Obj *o, iptr v) {
    Sitio *s = sitio(o); const float *p = (float *)v;
    if (!s->padre) { memcpy(s->pos, p, 12); desdePos(s); return; }
    Mat34 w = mundoDe(s->padre); const float *m = w.m;
    float d[3] = {p[0] - m[3], p[1] - m[7], p[2] - m[11]};
    float a = m[5] * m[10] - m[6] * m[9], b = m[2] * m[9] - m[1] * m[10], c = m[1] * m[6] - m[2] * m[5];
    float det = m[0] * a + m[4] * b + m[8] * c;
    if (det == 0) return;
    float k = 1 / det;
    s->pos[0] = (a * d[0] + b * d[1] + c * d[2]) * k;
    s->pos[1] = ((m[6] * m[8] - m[4] * m[10]) * d[0] + (m[0] * m[10] - m[2] * m[8]) * d[1] + (m[2] * m[4] - m[0] * m[6]) * d[2]) * k;
    s->pos[2] = ((m[4] * m[9] - m[5] * m[8]) * d[0] + (m[1] * m[8] - m[0] * m[9]) * d[1] + (m[0] * m[5] - m[1] * m[4]) * d[2]) * k;
    desdePos(s);
}

Obj *n_UnityEngine_SpriteRenderer_get_sprite(Obj *o) { return man(((Dibujable *)comp(o))->img); }
void n_UnityEngine_SpriteRenderer_set_sprite(Obj *o, Obj *s) { ((Dibujable *)comp(o))->img = s && ob(s)->f_m_CachedPtr ? (Imagen *)cosa(s) : nullptr; }
void n_UnityEngine_SpriteRenderer_set_flipX(Obj *o, uint8_t v) { ((Dibujable *)comp(o))->flipX = v; }
void n_UnityEngine_SpriteRenderer_get_color_Injected(Obj *o, iptr r) { memcpy((void *)r, ((Dibujable *)comp(o))->color, 16); }
void n_UnityEngine_SpriteRenderer_set_color_Injected(Obj *o, iptr v) { memcpy(((Dibujable *)comp(o))->color, (void *)v, 16); }
void n_UnityEngine_Sprite_get_bounds_Injected(Obj *o, iptr r) {
    const Imagen *s = (Imagen *)cosa(o); float *b = (float *)r;
    b[0] = (0.5f - s->pivote[0]) * s->rect[2] / s->ppu; b[1] = (0.5f - s->pivote[1]) * s->rect[3] / s->ppu; b[2] = 0;
    b[3] = s->rect[2] * 0.5f / s->ppu; b[4] = s->rect[3] * 0.5f / s->ppu; b[5] = 0.1f;
}

// Curvas de animacion: tramos de Hermite como los de Unity (sin tangentes con peso).
struct Clave { float t, v, ent, sal; int32_t modo; float pe, ps; };
struct Curva { std::vector<Clave> k; int pre = 8, post = 8; };
iptr n_UnityEngine_AnimationCurve_Internal_Create(Obj *ks) {
    Curva *c = new Curva;
    if (ks) { Arr *a = (Arr *)ks; c->k.assign((Clave *)a->d(), (Clave *)a->d() + a->n); }
    return (iptr)c;
}
int32_t n_UnityEngine_AnimationCurve_get_length(Obj *o) { const Curva *c = *(Curva **)(nn(o) + 1); return c ? (int)c->k.size() : 0; }
void n_UnityEngine_AnimationCurve_GetKey_Injected(Obj *o, int32_t i, iptr r) { const Curva *c = *(Curva **)(nn(o) + 1); if (!c || i < 0 || i >= (int)c->k.size()) lanza(E_RANGO, "index"); *(Clave *)r = c->k[i]; }
float n_UnityEngine_AnimationCurve_Evaluate(Obj *o, float t) {
    const Curva *c = *(Curva **)(nn(o) + 1);
    if (!c || c->k.empty()) return 0;
    if (t <= c->k.front().t) return c->k.front().v;
    if (t >= c->k.back().t) return c->k.back().v;
    size_t i = 1; while (c->k[i].t <= t) i++;
    const Clave &a = c->k[i - 1], &b = c->k[i];
    float d = b.t - a.t;
    if (std::isinf(a.sal) || std::isinf(b.ent)) return a.v;
    float u = (t - a.t) / d, u2 = u * u, u3 = u2 * u;
    return (2 * u3 - 3 * u2 + 1) * a.v + (u3 - 2 * u2 + u) * d * a.sal + (u3 - u2) * d * b.ent + (3 * u2 - 2 * u3) * b.v;
}
Obj *Des::curva(Clase *k) {
    Curva *c = new Curva;
    for (int i = l.cuenta(28); i > 0; i--) c->k.push_back(l.lee<Clave>());
    c->pre = i32(); c->post = i32(); i32();
    Obj *o = nuevo(k);
    *(Curva **)(o + 1) = c;
    return o;
}
