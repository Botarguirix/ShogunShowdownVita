// Animaciones de Unity: lo que se mueve (Clip) y cuando se cambia de una a otra (Control).
#pragma once
#include "unity/mundo.h"

struct Tramo { float t, c[4]; };  // valor = ((c0 dt + c1) dt + c2) dt + c3
struct Enlace { uint32_t ruta, prop; int clase, tipo; bool imagen; int ini, n; std::string guion; };  // que propiedad de que pieza mueve; ini: primera curva
struct Suceso { float t; std::string nombre, texto; float dec; int ent; };
struct Clip : Cosa {
    float dura = 0; bool bucle = false;
    std::vector<std::vector<Tramo>> curvas;
    std::vector<Enlace> enlaces;
    std::vector<Imagen *> imagenes;
    std::vector<Suceso> sucesos;
    float valor(int curva, float t) const;
};
struct Cond { int modo, par; float umbral; };
struct Paso { std::vector<Cond> cond; uint32_t dest; float dura, desf, sal; bool tieneSal, fija, aSi; };
struct Estado { std::vector<Paso> pasos; Clip *clip; uint32_t nombre, ruta; int parVel; float vel; std::vector<Cosa *> guiones; };
struct Control : Cosa {
    std::vector<Estado> estados; std::vector<Paso> todos; std::vector<std::vector<Paso>> selectores; int inicial = 0;
    struct Par { uint32_t id; int tipo; float valor; }; std::vector<Par> pars;  // 1 decimal, 3 entero, 4 si/no, 9 aviso
    int par(uint32_t id) const { for (size_t i = 0; i < pars.size(); i++) if (pars[i].id == id) return (int)i; return -1; }
};
uint32_t crc32(const std::string &s, uint32_t c = 0);
std::unique_ptr<Cosa> leeClip(Mundo &w, const Archivo *a, Lector r);
std::unique_ptr<Cosa> leeControl(Mundo &w, const Archivo *a, Lector r);
