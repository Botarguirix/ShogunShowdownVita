// Convierte la escena en listas de triangulos: luces, imagen a 480x270 e imagen final a 960x540.
#pragma once
#include "unity/polvo.h"

struct Punto { float x, y, u, v, lx, ly, c[4]; };  // en pixeles de su lamina; lx, ly: donde mira su luz
struct Forma { const Textura *tex; float a[3], b[3]; };  // mascara con dibujo: u = a.(x, y, 1), v = b.(x, y, 1)
struct Tanda { const Textura *tex; const Material *cambio; int forma, ini, n; bool suma; };  // cambio: colores sustituidos; forma: indice o -1
struct Lamina { std::vector<Punto> p; std::vector<Tanda> t; float fondo[4] = {0, 0, 0, 1}; void vacia() { p.clear(); t.clear(); } };
struct Efectos {  // suma de las zonas de efectos activas, con los valores neutros de Unity
    float umbral = 0.9f, brillo = 0, reparto = 0.7f, expo = 0, contraste = 0, filtro[3] = {1, 1, 1}, tono = 0, satura = 0, vColor[3] = {0, 0, 0}, vFuerza = 0, vSuave = 0.2f, cromo = 0, grano = 0;
    bool nulo() const { return brillo <= 0 && expo == 0 && contraste == 0 && filtro[0] == 1 && filtro[1] == 1 && filtro[2] == 1 && tono == 0 && satura == 0 && vFuerza <= 0 && cromo <= 0 && grano <= 0; }
};
struct Luz {  // Light2D; la rellena la logica
    int tipo, id, arriba = 0; float col[3], fuerza, volumen, dentro, fuera, borde, caida; const std::vector<float> *ruta; const Imagen *img; const Nodo *nodo; std::vector<int> capas;
};
constexpr int kAncho = 960, kAlto = 544, kJuegoA = 480, kJuegoB = 270, kLuzA = 1024, kLuzB = 512, kLuzX = 240, kLuzY = 135;
constexpr float kLuzMax = 2;  // las luces se guardan a la mitad para poder pasar de 1

class Pintura {
public:
    Lamina luces, baja, alta;       // luces: hoja de 1024x512 con cuadros de 240x135
    std::vector<Forma> formas;
    std::vector<Luz> luz;           // se rellena antes de compone()
    Efectos efBaja, efAlta;
    void compone(Mundo &w);
private:
    struct Vista { Lamina *l; const Camara *c; float cx, cy, esc, w, h; float ay() const { return w > kJuegoA ? 2.f : 0.f; } };  // 960x540 centrado en 960x544
    void camara(Mundo &w, const Camara &c, Vista v);
    void sprite(Mundo &w, const Vista &v, const Dibujable &d, const Dibujo &g);
    void lienzo(Mundo &w, const Vista &v, const Lienzo &l);
    void motas(const Vista &v, const Polvo &p, const Pinta &r, const Dibujo &g, const Textura *blanca);
    void estela(const Vista &v, const Estela &e, const Dibujo &g, const Textura *blanca);
    void cuadroLuz(Mundo &w, const Vista &v, int capa, const Pinta &r);
    void ponLuz(const Vista &v, const Luz &z, Lamina &sal, const float *k, float alfa, int ox, int oy, float dx, float dy, const float *lim);
    void pon(Lamina &l, const Textura *tex, const Punto *p, int n, const Material *cambio = nullptr, int forma = -1, bool suma = false);
    void alma(Punto &p) const { p.lx = (luzX_ + p.x * luzE_) / kLuzA; p.ly = (luzY_ + p.y * luzF_) / kLuzB; }
    const Textura *radial(Mundo &w, float dentro, float caida);
    std::vector<int> puestas_; std::vector<std::vector<int>> firmas_;
    float luzX_ = 0, luzY_ = 0, luzE_ = 0, luzF_ = 0; int capaLuz_ = 1 << 30; bool conLuz_ = false; std::vector<int> visibles_;
    std::map<std::pair<int, int>, const Textura *> radiales_;
    struct Malla2 { std::vector<float> p; std::vector<int> t; int n; }; std::map<int, std::pair<std::vector<float>, Malla2>> mallas_;
    struct Hueco { bool op; float r[4]; };  // mascara: si es un rectangulo lleno y, si no, el mayor rectangulo lleno que cabe (de 0 a 1)
    std::map<const Imagen *, Hueco> opaca_;
    struct Tapa { const Mascara *m; float lim[4], r[4]; const Hueco *h; int forma; };  // mascara ya colocada en su lamina
    std::vector<Tapa> tapas_; std::vector<const Mascara *> masc_; std::vector<const Tapa *> sirven_;
    bool opaca(const Textura &t);
    void colocaMascaras(const Vista &v);
    void quitaTapado(Lamina &l, const float *r, int forma);
    std::vector<Punto> tri_, triG_, vert_;
    const Textura *blancaL_ = nullptr; Mundo *mundo_ = nullptr;
    const Textura *radialL_(float d, float c) { return radial(*mundo_, d, c); }
};
int recorta(const Punto *t, const float *lim, Punto *sal);  // triangulo contra un rectangulo; devuelve puntos (multiplo de 3, hasta 21)
void tablaColor(const Efectos &e, uint8_t *rgba, int n);       // tabla n*n x n con el ajuste de color
