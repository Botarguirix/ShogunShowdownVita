// Menu MODS: fuente de las letras y recortes visuales. Nada de aqui cambia la logica del juego ni su azar.
#pragma once
#include "dibujo/cuadro.h"

struct Mods { int fuente = 0, particulas = 0; bool estelas = true, brillo = true, bordes = true, aire = true, toque = true, fps = false; };  // particulas: 0 original, 1 menos, 2 ninguna
extern Mods mods;
extern float modsFps;                 // lo que se ensena con "Ver FPS"; 0 = nada
void modsInicia(Mundo &w, const std::string &guardado, const std::string &propias);  // carpeta de mods.ini (y de fuentes/ del usuario) y carpeta de las fuentes del paquete
bool modsCuadro(const float *entra, float *sale);  // 28 controles; true: el menu esta abierto y el juego no avanza
void modsPinta(Pintura &p);           // despues de Pintura::compone
bool modsMota(const Mota &m, size_t cuantas);  // si esa particula se dibuja

// Una letra dibujada en grande: opacidad con la fila 0 arriba. arriba: distancia de la linea base al borde superior.
struct LetraGrande { int w = 0, h = 0, izq = 0, arriba = 0; std::vector<uint8_t> a; };
constexpr int kLetraGrande = 64;      // tamano al que se piden
bool ttfAbre(const std::string &ruta);
bool ttfLetra(uint32_t c, LetraGrande &l);
void ttfCierra();
extern bool (*sistemaAbre)(int estilo);  // fuentes de la consola: 1 negrita, 2 normal, 3 estrecha, 4 con remates; nulo en PC
extern bool (*sistemaLetra)(uint32_t c, LetraGrande &l);
