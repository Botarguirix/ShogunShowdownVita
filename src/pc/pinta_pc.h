// Pinta las listas de src/dibujo sin tarjeta grafica: sirve de referencia para la version de Vita.
#pragma once
#include "dibujo/cuadro.h"
struct Lienzo2 { int w, h; std::vector<float> p; Lienzo2(int w, int h) : w(w), h(h), p((size_t)w * h * 3) {} };
void pintaFinal(Mundo &w, const Pintura &p, Lienzo2 &sal);  // 960x544
extern int pintaQue;  // 0 todo, 1 sin efectos, 2 solo la hoja de luces
