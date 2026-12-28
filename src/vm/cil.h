// Lector de librerias .NET (ECMA-335): tipos, metodos, firmas e instrucciones. Lee la copia del usuario; aqui no hay nada del juego.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

struct Clase;
namespace vm {
struct Asm; struct Def; struct T; struct Info; struct Fun;
enum Prim : uint8_t { P_VOID, P_BOOL, P_CHAR, P_I1, P_U1, P_I2, P_U2, P_I4, P_U4, P_I8, P_U8, P_R4, P_R8, P_STRING, P_TREF, P_I, P_U, P_OBJECT, P_N };
enum Forma : uint8_t { F_PRIM, F_CLASE, F_SZ, F_MD, F_PTR, F_REF, F_VAR, F_MVAR, F_FN };
using Ts = std::vector<T *>;
struct T {  // tipo unico: dos iguales son el mismo puntero
    Forma f; uint8_t prim; bool abierto; uint16_t n;  // n: numero de argumento generico o de dimensiones
    Def *d; T *e; Ts a; Info *i;
    bool es(Prim p) const { return f == F_PRIM && prim == p; }
};
struct Met {
    Def *de; const char *nombre; const uint8_t *sig; uint32_t fila, rva; uint16_t impl, flags, ngen; bool firmado, original; T *ret; Ts pars;
    bool estatico() const { return flags & 0x10; }
    bool virt() const { return flags & 0x40; }
    bool nuevo() const { return flags & 0x100; }
    bool abstracto() const { return flags & 0x400; }
    bool publico() const { return (flags & 7) == 6; }
};
struct Cam {
    Def *de; const char *nombre; const uint8_t *sig; uint32_t fila; uint16_t flags; T *t;
    bool estatico() const { return flags & 0x10; }
    bool literal() const { return flags & 0x40; }
};
struct Def {
    Asm *a; uint32_t fila, flags; const char *ns, *nombre; Def *dentro; uint16_t ngen, pack; uint32_t tam;
    bool listo, conPadre, conItf, conImpl; int8_t valor;
    std::vector<Def *> anidados; std::vector<Met> met; std::vector<Cam> cam;
    T *padre_; Ts itf_; struct Impl { T *t; Met *cuerpo; T *it; Met *decl; }; std::vector<Impl> impl_;
    void carga();                 // metodos y campos
    T *padre(); const Ts &itfs(); const std::vector<Impl> &impls();
    bool interfaz() const { return flags & 0x20; }
    bool abstracto() const { return flags & 0x80; }
    bool enumera(); bool esValor();
    bool es(const char *completo) const;
    std::string completo() const;
    Met *metodo(const char *n, int pars = -1);
};
struct RefMet { T *t = nullptr; Met *m = nullptr; Ts ma; const char *matriz = nullptr; T *ret = nullptr; Ts pars; };
struct RefCam { T *t = nullptr; Cam *c = nullptr; };
struct Region { uint32_t tipo, a, na, h, nh, ficha; };
struct Cuerpo { const uint8_t *il = nullptr; uint32_t n = 0; Ts loc; std::vector<Region> eh; };

struct Asm {
    std::string nombre; std::vector<uint8_t> b; std::vector<Def *> tipos; const uint8_t *str0, *us0, *blob0;
    uint32_t n[64] = {}; struct Col { uint16_t o; uint8_t tam; int8_t cod; }; struct Tab { uint32_t base = 0, fila = 0; std::vector<Col> c; } tab[64];
    std::vector<std::pair<uint32_t, Def *>> porNombre; std::vector<uint16_t> genMet;
    std::unordered_map<uint32_t, uint32_t> rvas, offsets;
    bool abre(const std::string &ruta);
    uint32_t v(int t, uint32_t fila, int col) const;                       // valor de una columna
    std::pair<int, uint32_t> cod(int t, uint32_t fila, int col) const;     // columna que apunta a varias tablas: (tabla, fila)
    const char *s(int t, uint32_t fila, int col) const { return (const char *)str0 + v(t, fila, col); }
    const uint8_t *blob(uint32_t i, uint32_t *largo = nullptr) const;
    uint32_t off(uint32_t rva) const;
    Def *busca(const char *completo) const;
    T *tipo(std::pair<int, uint32_t> c); T *ficha(uint32_t tk) { return tipo({(int)(tk >> 24), tk & 0xffffff}); }
    Def *refTipo(uint32_t i);
    const RefMet &metodo(uint32_t tk); const RefCam &campo(uint32_t tk);
    T *sigTipo(const uint8_t *&p);
    void sigMetodo(const uint8_t *p, int &ngen, T *&ret, Ts &pars);
    const uint16_t *cadena(uint32_t tk, int &n) const;
    void cuerpo(Met *m, Cuerpo &c);
    bool constante(uint32_t campo, long long &v) const;                    // valor de un literal entero
    bool atributo(int tabla, uint32_t fila, const char *completo);         // si lleva ese atributo
private:
    std::vector<std::pair<uint32_t, uint32_t>> secItf, secImpl, secAtr, secConst; std::vector<uint32_t> secs;
    std::unordered_map<uint32_t, RefMet> mMet; std::unordered_map<uint32_t, RefCam> mCam; std::vector<Def *> mRef; std::unordered_map<std::string, std::string> exporta; bool conAtr = false;
    friend struct Def;
};

extern std::vector<std::string> carpetas;             // la primera que tenga la libreria manda
extern std::string fallo;                             // ultimo error al leer (vacio = ninguno)
void falla(const std::string &q);
size_t bytesLibrerias(std::string *nombres = nullptr);  // lo que ocupan las ya abiertas
Asm *carga(const std::string &nombre);
Def *def(const char *completo, const char *asm_ = nullptr);
T *prim(Prim p); T *hazClase(Def *d, const Ts &a); T *hazDe(Forma f, T *e, int n = 0); T *hazVar(Forma f, int n);
T *simple(Def *d);
Def *defDe(T *t);
T *sustituye(T *t, const Ts &ta, const Ts &ma);
void firma(Met *m); T *tipoCampo(Cam *c);
std::string texto(T *t); std::string nombreMet(Met *m);
uint32_t num(const uint8_t *&p);

// Instrucciones
enum Arg : uint8_t { A_NADA, A_U1, A_U2, A_I1, A_I4, A_I8, A_R4, A_R8, A_FICHA, A_SALTO1, A_SALTO4, A_TABLA, A_MAL };
struct Inst { uint32_t pos, sig; uint16_t op; union { int64_t i; double r8; float r4; }; std::vector<uint32_t> *tabla; };  // los saltos ya son posiciones
bool instrucciones(const Cuerpo &c, std::vector<Inst> &v, std::vector<std::vector<uint32_t>> &tablas);
}
