#include "unity/archivo.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#ifndef O_BINARY
#define O_BINARY 0
#endif

int64_t tamArchivo(const std::string &ruta) {
    struct stat st;
    return stat(ruta.c_str(), &st) == 0 ? (int64_t)st.st_size : -1;
}

bool leeTrozo(const std::string &ruta, int64_t desp, size_t n, std::vector<uint8_t> &sal) {
    int fd = open(ruta.c_str(), O_RDONLY | O_BINARY);
    if (fd < 0) return false;
    bool ok = lseek(fd, (off_t)desp, SEEK_SET) >= 0;
    sal.resize(n);
    size_t h = 0;
    while (ok && h < n) {
        auto r = read(fd, sal.data() + h, (unsigned)std::min<size_t>(n - h, 1 << 20));
        if (r <= 0) ok = false; else h += (size_t)r;
    }
    close(fd);
    return ok;
}

static uint64_t grande(const uint8_t *p, int n) { uint64_t v = 0; for (int i = 0; i < n; i++) v = v << 8 | p[i]; return v; }

bool Archivo::abrir(const std::string &carpeta, const std::string &nom) {
    nombre = nom;
    int64_t t = tamArchivo(carpeta + "/" + nom);
    return t >= 48 && leeTrozo(carpeta + "/" + nom, 0, (size_t)t, datos) && analiza();
}

bool Archivo::analiza() {
    int64_t t = (int64_t)datos.size();
    if (t < 48) return false;
    if (grande(&datos[8], 4) != 22 || datos[16] != 0) return false;
    int64_t base = (int64_t)grande(&datos[32], 8);
    Lector r(datos.data(), datos.size());
    r.salta(48);
    r.cadenaZ(); r.i32();
    bool arbol = r.lee<uint8_t>() != 0;  // los paquetes de textos llevan la descripcion de cada tipo; se salta
    std::vector<int32_t> tipos(r.cuenta(23));
    for (auto &c : tipos) {
        c = r.i32(); r.salta(3 + (c == 114 ? 16 : 0) + 16);
        if (arbol) { int32_t nn = r.i32(), ns = r.i32(); if (nn < 0 || ns < 0) return false; r.salta((size_t)nn * 32 + ns); r.salta((size_t)r.cuenta(4) * 4); }
    }
    int n = r.cuenta(20);
    objetos.reserve(n);
    for (int i = 0; i < n && !r.mal; i++) {
        r.alinea();
        int64_t id = r.lee<int64_t>(), d = r.lee<int64_t>();
        uint32_t tam = r.lee<uint32_t>();
        int32_t k = r.i32();
        if (k < 0 || k >= (int)tipos.size() || d < 0 || base + d + (int64_t)tam > t) return false;
        objetos[id] = {tipos[k], tam, base + d};
    }
    int g = r.cuenta(12);
    for (int i = 0; i < g; i++) { r.i32(); r.alinea(); r.lee<int64_t>(); }
    int e = r.cuenta(22);
    for (int i = 0; i < e; i++) {
        r.cadenaZ(); r.salta(20);
        std::string s = r.cadenaZ();
        size_t b = s.find_last_of('/');
        externos.push_back(b == std::string::npos ? s : s.substr(b + 1));
    }
    return !r.mal;
}
