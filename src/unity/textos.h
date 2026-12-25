// Textos originales del juego en sus 12 idiomas, leidos de los paquetes de StreamingAssets.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>
class Textos {
public:
    explicit Textos(const std::string &carpetaData) : dir_(carpetaData + "/StreamingAssets/aa/StandaloneWindows64/") {}
    const std::vector<std::string> &idiomas();  // codigos, en el orden del juego
    const std::string *busca(const std::string &idioma, const std::string &tabla, int64_t id, const std::string &clave);
    std::vector<std::string> avisos;

private:
    struct Tabla { std::string nombre, guid; std::map<std::string, int64_t> claves; };
    void comunes();
    std::string dir_;
    bool listo_ = false;
    std::vector<std::string> idiomas_;
    std::vector<Tabla> tablas_;
    std::map<std::string, std::map<std::string, std::map<int64_t, std::string>>> textos_;  // idioma, tabla, id
};
