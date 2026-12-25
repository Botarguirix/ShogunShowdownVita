// Vida de los guiones traducidos dentro de una escena.
#pragma once
#include <ctime>
#include "unity/mundo.h"
void motorInicia(Mundo &w, int escena);        // crea, rellena y despierta los guiones de la escena cargada
void motorMando(const float *controles);  // 24 valores de 0 a 1, en el orden de Gamepad.Nombres (src/cs/Entrada.cs)
bool motorBotones(const std::string &ruta);  // pulsaciones de prueba: "cuadro control duracion" por linea
extern std::string motorPartida, motorIdioma;  // carpeta de guardado e idioma de la consola
extern bool motorSalir;            // el juego pidio cerrarse
void motorCuadro(float dt);        // un cuadro entero: empezar, actualizar, corrutinas, final
struct EstadoMotor { int guiones, omitidos, corrutinas, errores; double tiempo; size_t bytes, objetos; int limpiezas; };
EstadoMotor motorEstado();
int motorEscena();                 // numero de la escena actual
extern size_t motorLimiteMemoria;  // bytes nuevos que disparan una limpieza
extern long long motorHoraFija;  // 0 = la hora de verdad; otra cosa (AZAR= en PC) hace que cada prueba salga igual
time_t hora();
int pruebaEstaticos(const char *entrada, const char *salida);  // solo PC: compara con el codigo original
class Pintura;
void juntaLuces(Pintura &p);       // antes de Pintura::compone
void juntaEfectos(Pintura &p);
