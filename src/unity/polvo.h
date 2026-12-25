// Particulas y estelas: datos de Unity y su movimiento.
#pragma once
#include "unity/mundo.h"

struct CurvaU { struct K { float t, v, ent, sal; int32_t modo; float pe, ps; }; std::vector<K> k; float valor(float t, float vacia = 0) const; };
struct GradU { int modo = 0; std::vector<std::pair<float, std::array<float, 3>>> c; std::vector<std::pair<float, float>> a; void valor(float t, float *rgba) const; };
struct Rango { int modo = 0; float a = 0, b = 0; CurvaU c, d; float valor(float t, float azar) const; };  // MinMaxCurve
struct RangoColor { int modo = 0; float a[4], b[4]; GradU g, h; void valor(float t, float azar, float *rgba) const; };
struct DatosPolvo {
    float largo, vel, grosor, donut, angulo, radio, arco, pos[3], esc[3], giro[4], ruidoFrec; bool bucle, previo, solo, mundo, forma, conVel, velMundo, conColor, conTam, conRuido;
    int tipo, max; Rango espera, vida, rapidez, tam, giroIni, grav, porSeg, v[3], modVel, tamVida, ruido, ruidoRit; RangoColor color, colorVida;
    struct Golpe { float t; Rango n; int veces; float cada; }; std::vector<Golpe> golpes;
};
struct Mota { float p[3], v[3], edad, vida, tam, giro, col[4], az; };
struct Polvo : Comp { COPIA(Polvo)  // ParticleSystem; el que pinta es su vecino PintaPolvo
    std::shared_ptr<const DatosPolvo> d; std::vector<Mota> m; std::shared_ptr<RangoColor> colorPropio;
    float ritmo = 0, vel = 1, t = 0, resto = 0, reloj = 0; bool emite = true, conColor = false, viva = false; uint32_t az = 0;
    float azar() { az = az * 1664525u + 1013904223u; return (az >> 8) / 16777216.f; }
    void avanza(float dt, const Mat34 &w);
};
struct Estela : Pinta { COPIA(Estela) float dura = 1, ancho = 1, paso = 0.1f; CurvaU cw; GradU col; bool emite = true; struct P { float x, y, t; }; std::vector<P> v; void avanza(float dt, float x, float y); };
void leeCurva(Lector &r, CurvaU &c);
void leeGrad(Lector &r, GradU &g);
std::shared_ptr<const DatosPolvo> leePolvo(Lector r, bool &bien);
