// Archivos de partida escritos por un hilo aparte: si la tarjeta tarda, el juego no espera. Se escriben en el orden en que se pidieron.
// Mientras algo no esta en la tarjeta, quien lo lea recibe lo ultimo que se pidio guardar.
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <deque>
#include <memory>
#include <mutex>

#include "rt/guardado.h"
#include "unity/archivo.h"

void anota(const char *f, ...);
namespace guardado {
namespace {
struct Orden { enum { Escribe, Borra, Anade } que; std::string ruta; std::shared_ptr<std::string> datos; };
std::mutex cerrojo, tarjeta;   // tarjeta: uno solo escribiendo, para no perder el orden
std::deque<Orden> cola; bool conHilo = false;

bool escribe(const std::string &p, const std::string &d) {   // primero a un archivo aparte: un corte no deja la partida a medias
    const std::string t = p + ".tmp"; FILE *f = fopen(t.c_str(), "wb");
    bool ok = f && fwrite(d.data(), 1, d.size(), f) == d.size();
    if (f && fclose(f)) ok = false;
    if (ok) { remove(p.c_str()); ok = rename(t.c_str(), p.c_str()) == 0; }
    return ok;
}
bool haz(const Orden &o) {
    if (o.que == Orden::Borra) { remove(o.ruta.c_str()); return true; }
    if (o.que == Orden::Escribe) return escribe(o.ruta, *o.datos);
    if (FILE *f = fopen(o.ruta.c_str(), "ab")) { fwrite(o.datos->data(), 1, o.datos->size(), f); fclose(f); }
    return true;
}
bool pide(Orden o) {
    { std::lock_guard<std::mutex> g(cerrojo); if (conHilo) { cola.push_back(std::move(o)); return true; } }
    return haz(o);
}
const Orden *ultima(const std::string &r) { for (size_t i = cola.size(); i--;) if (cola[i].ruta == r && cola[i].que != Orden::Anade) return &cola[i]; return nullptr; }
}

void empieza() { std::lock_guard<std::mutex> g(cerrojo); conHilo = true; }
bool paso() {   // lo llama el hilo: hace una orden; falso si no habia
    std::lock_guard<std::mutex> t(tarjeta); Orden o;
    { std::lock_guard<std::mutex> g(cerrojo); if (cola.empty()) return false; o = cola.front(); }   // sigue en la cola hasta estar hecha: asi se puede leer
    bool ok = false; for (int i = 0; i < 3 && !ok; i++) ok = haz(o);
    { std::lock_guard<std::mutex> g(cerrojo); cola.pop_front(); }
    if (!ok) anota("ERROR: no se pudo guardar %s", o.ruta.c_str());
    return true;
}
void vuelca() { while (paso()) {} }   // antes de salir

bool guarda(const std::string &r, std::string d) { return pide({Orden::Escribe, r, std::make_shared<std::string>(std::move(d))}); }
void borra(const std::string &r) { pide({Orden::Borra, r, nullptr}); }
void anade(const std::string &r, std::string d) { pide({Orden::Anade, r, std::make_shared<std::string>(std::move(d))}); }
bool existe(const std::string &r) {
    { std::lock_guard<std::mutex> g(cerrojo); if (const Orden *o = ultima(r)) return o->que == Orden::Escribe; }
    return tamArchivo(r) >= 0;
}
bool lee(const std::string &r, std::string &d) {
    { std::lock_guard<std::mutex> g(cerrojo); if (const Orden *o = ultima(r)) { if (o->que == Orden::Borra) return false; d = *o->datos; return true; } }
    const int64_t t = tamArchivo(r); std::vector<uint8_t> v; if (t < 0 || (t && !leeTrozo(r, 0, (size_t)t, v))) return false;
    d.assign(v.begin(), v.end()); return true;
}
}
