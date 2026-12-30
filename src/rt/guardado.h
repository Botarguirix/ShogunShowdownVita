// Archivos de partida sin hacer esperar al juego (guardado.cpp).
#pragma once
#include <string>
namespace guardado {
void empieza();        // desde aqui escribe el hilo que llame a paso(); antes, en el momento
bool paso(); void vuelca();
bool guarda(const std::string &ruta, std::string datos);
void borra(const std::string &ruta); void anade(const std::string &ruta, std::string datos);
bool existe(const std::string &ruta); bool lee(const std::string &ruta, std::string &datos);
}
