// Prepara los datos desde la copia del usuario: cabeceras.bin (sonido) y texturas.bin (imagenes con paleta).
// Es lo mismo que tools/prepara_datos.py, pero en C++: lo usa la propia Vita la primera vez (y el PC, para comprobarlo).
#pragma once
#include <string>
namespace prepara {
using Avance = void (*)(const char *paso, float parte);  // parte: 0 a 1
bool falta(const std::string &datos);                    // hace falta preparar algo
std::string version(const std::string &datos);  // "Steam 1.0.2.1 (build 20620547)", leida de los archivos del usuario
std::string revisaLogica(const std::string &datos);        // vacio si estan las librerias del juego (carpeta Managed)
std::string revisa(const std::string &juego, const std::string &datos);  // vacio si esta todo y es la version admitida; si no, que falta
std::string haz(const std::string &juego, const std::string &datos, Avance av);  // vacio si fue bien; si no, el motivo
}
