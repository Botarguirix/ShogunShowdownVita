// Sonido: descodifica los originales por trozos y los mezcla a 44100 Hz en estereo.
// Sin ayudante (PC) todo ocurre en mezcla(). Si otro hilo llama a ayuda(), el descodifica por delante y mezcla() solo suma.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace audio {
struct Pista { std::string archivo; int64_t desp = 0, tam = 0; int hz = 44100, canales = 2; };  // trozo FSB5 dentro de un .resource
bool abre(const std::string &carpeta, const std::string &cabeceras);  // falso si no hay cabeceras.bin
void toca(const void *fuente, const Pista &p, bool bucle, bool musica);
void unaVez(const void *fuente, const Pista &p, float vol, bool musica);
void para(const void *fuente);
void volumen(const void *fuente, float v);
void bucle(const void *fuente, bool b);
bool sonando(const void *fuente);
void grupo(int cual, float dB);            // 0 general, 1 musica, 2 efectos
void corte(float hz, float segundos);      // filtro de la musica (al pausar)
void mezcla(int16_t *sal, int n);          // la llama el hilo de sonido (o el PC, cuadro a cuadro)
bool ayuda();                              // un paso del hilo ayudante; falso si no habia nada que hacer
void prepara(std::vector<Pista> v);        // efectos que el ayudante puede ir dejando listos
int tardes();                              // veces que la musica no llego a tiempo desde la ultima pregunta
const char *aviso();                       // primer fallo encontrado, o nulo
// Pruebas: con un reloj (microsegundos) puesto, picos() cuenta en que se fue la vuelta mas larga de la mezcla desde la ultima vez.
extern uint64_t (*reloj)();
extern bool liberaEnMezcla;                // como antes: la mezcla cierra ella los sonidos que acaban (para comparar)
const char *picos();                       // nulo si ninguna paso de 1,4 ms (1 ms por cada cuadro de 1/60)
}
