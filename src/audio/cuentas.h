// Las cuentas largas del sonido, de cuatro en cuatro.
#pragma once
#include <cstdint>
void sumaVoz(float *d, const float *s, float k, int n);            // d += s * k
void sumaEfecto(float *d, const int16_t *s, float k, int n);       // igual, desde muestras de 16 bits
void aSalida(int16_t *sal, const float *a, const float *b, int n);  // (a + b) a 16 bits, sin pasarse
