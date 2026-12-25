// Pinta las listas de src/dibujo con vitaGL: luces, imagen a 480x270, efectos, imagen final y efectos.
#pragma once
#include "dibujo/cuadro.h"
void pintaInicia(Mundo &w);              // prepara programas y laminas; hace falta libshacccg.suprx
void pintaSube();                        // sube a la grafica todo lo leido, antes de que haga falta
void pintaCuadro(const Pintura &p);
struct EstadoPinta { int texturas, tandas, puntos; };
EstadoPinta pintaEstado();               // maximos desde la ultima vez
void pintaFoto(int cuadro);              // antes de mostrar el cuadro
extern bool pintaMide;
extern double pintaEtapa[16];  // 0 luces, 1 juego, 2-4 su halo, 5 su ajuste, 6 letreros a la mitad, 7-9 su halo, 10 ajuste del fondo, 11 pantalla
void pintaBanco();
