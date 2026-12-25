// Lector de archivos de datos de Unity 2021.3 (formato 22), sin arbol de tipos.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct Ref { int32_t archivo = 0; int64_t id = 0; };  // referencia a otro objeto

struct Lector {
    const uint8_t *ini, *p, *fin;
    bool mal = false;
    Lector(const uint8_t *d, size_t n) : ini(d), p(d), fin(d + n) {}
    template <class T> T lee() {
        T v{};
        if ((size_t)(fin - p) < sizeof(T)) { mal = true; p = fin; return v; }
        __builtin_memcpy(&v, p, sizeof(T));
        p += sizeof(T);
        return v;
    }
    int32_t i32() { return lee<int32_t>(); }
    float f() { return lee<float>(); }
    void salta(size_t n) { if ((size_t)(fin - p) < n) { mal = true; p = fin; } else p += n; }
    void alinea() { size_t r = (size_t)(p - ini) & 3; if (r) salta(4 - r); }
    int32_t cuenta(size_t tamMin) {  // numero de elementos, comprobado contra lo que queda
        int32_t n = i32();
        if (n < 0 || (tamMin && (size_t)n > (size_t)(fin - p) / tamMin)) { mal = true; return 0; }
        return n;
    }
    std::string cadena() { int32_t n = cuenta(1); std::string s((const char *)p, n); salta(n); alinea(); return s; }
    std::string cadenaZ() { std::string s; while (p < fin && *p) s += (char)*p++; salta(1); return s; }
    Ref ref() { Ref r; r.archivo = i32(); r.id = lee<int64_t>(); return r; }
};

struct Objeto { int32_t clase; uint32_t tam; int64_t desp; };

struct Archivo {
    std::string nombre;
    std::vector<uint8_t> datos;
    std::unordered_map<int64_t, Objeto> objetos;
    std::vector<std::string> externos;
    bool abrir(const std::string &carpeta, const std::string &nombre);
    bool analiza();                           // indice de "datos" ya leidos
    Lector lector(const Objeto &o) const { return Lector(datos.data() + o.desp, o.tam); }
};

// Lee [desp, desp+n) de un archivo; false si falta o es mas corto.
bool leeTrozo(const std::string &ruta, int64_t desp, size_t n, std::vector<uint8_t> &sal);
int64_t tamArchivo(const std::string &ruta);
