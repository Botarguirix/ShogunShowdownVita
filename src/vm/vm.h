// Maquina que ejecuta la logica leida de las librerias del usuario. Cada funcion se prepara la primera vez que se usa:
// sus instrucciones de pila pasan a operaciones sencillas sobre casillas de 8 bytes, y un bucle las ejecuta.
#pragma once
#include "rt/rt.h"
#include "vm/cil.h"

namespace vm {
enum Clas : uint8_t { K_I4, K_I8, K_R4, K_R8, K_P, K_O, K_V };                               // como se guarda en una casilla
enum Acc : uint8_t { C_U8, C_I8, C_U16, C_I16, C_32, C_64, C_F, C_D, C_S, C_N, C_P = sizeof(void *) == 8 ? C_64 : C_32 };  // como se guarda en memoria
struct Campo { Cam *c; T *t; uint32_t o; };
struct Hueco { const char *nombre; uint16_t ngen; const Ts *pars; T *ret; T *t; Met *m; Ts propios; };  // puesto de la tabla de metodos
struct Info {
    T *t; Clas k; Acc a; bool hecho, conVt, conItf, inst, conEst; uint32_t tam, util, al; std::vector<Campo> cam; std::vector<uint16_t> refs;
    Clase *kl; std::vector<Hueco> vt; Ts itf; char *est; std::vector<Campo> estCam;
};
union Dato { int32_t i; uint32_t u; int64_t l; float f; double d; void *p; struct { uint32_t a, b; } z; };
struct Op { uint16_t o, d, a, b; Dato m; };
struct Captura { Clase *k; uint32_t h, fin; };
struct Region2 { uint32_t ini, fin; bool final, fallo; uint16_t ex, guarda; uint32_t cini, cfin; std::vector<Captura> cl; };  // cini-cfin: tramo que la contiene
using Nativa = void (*)(uint64_t *);
enum Tipo : uint8_t { F_SIN, F_IL, F_NAT, F_DELEG, F_CEROS, F_CREA, F_GETGEN, F_SETGEN, F_SALTO, F_ELIGE, F_BUSCA, F_METE };
struct Fun {
    T *t; Met *m; Ts ma; Tipo tipo; bool desempaca, original, enLista, enMarcha; uint16_t nargs, nret, marco, nloc; Clas kret; Acc aret;
    const Op *ops; uint32_t nops; std::vector<Region2> *reg; Nativa nat; std::vector<Clase *> extra; T *x; Fun *salto; std::string *nombre; struct Dicc *dic;
};
struct Dicc { uint32_t cubos, entradas, cuenta, libres, version, compara, tam, codigo, sig, clave, valor, tv; };   // donde estan las piezas de una tabla con numeros como clave
Info *info(T *t);                  // clase de casilla y tamano
inline uint32_t casillas(T *t) { Info *i = info(t); return i->k == K_V ? (i->tam + 7) / 8 : 1; }
void dispone(Info *i);             // coloca los campos
inline uint32_t tamEn(T *t) { Info *i = info(t); if (i->k == K_O) return sizeof(void *); dispone(i); return i->tam; }   // lo que ocupa dentro de otro (de un objeto, solo su referencia)
T *baseEnum(Def *d); T *padreDe(T *t);
Campo *campoDe(T *t, Cam *c);
const Ts &itfsDe(T *t); const std::vector<Hueco> &tabla(T *t);
int ranura(T *t, Met *m);
bool implItf(T *t, T *it, Met *im, T *&rt, Met *&rm, Ts &ma);
bool deriva(T *t, const char *completo);
Clase *cl(T *t); Clase *instancia(T *t); T *tipoDe(Clase *k);
Campo *estatico(T *t, Cam *c, char *&base); Met *cctorDe(T *t);
Fun *usa(T *t, Met *m, const Ts &ma, bool original = false);
void prepara(Fun *f);              // la deja lista para ejecutar
void compila(Fun *f);
void corre(Fun *f, uint64_t *F);
const void *datoFijo(Cam *c);
Obj *cadFija(const uint16_t *s, int n);
uint64_t *entra(); void sale(uint64_t *);     // casillas libres para llamar desde el motor
void llama(void *f, const uint64_t *a, int n, uint64_t *r, int nr);   // desde el motor: n casillas de entrada y nr de vuelta
void marcaEstaticos();
extern void (*alPreparar)(Fun *);
// Funciones aprendidas de otras partidas (aprende.cpp)
void iniciaAprendidas(const std::string &defabrica, const std::string &propio);   // las dos listas; en la propia se apuntaran las nuevas
int adelanta(uint64_t (*reloj)(), uint64_t us);                                    // prepara unas cuantas, sin pasar mucho de us
int guardaAprendidas();
extern int funciones, operaciones, juntadas;
struct NatFila { const char *n; int pars; Nativa f; }; extern const NatFila nativas[];
}
