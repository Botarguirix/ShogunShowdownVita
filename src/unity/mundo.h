// Objetos vivos de una escena de Unity: jerarquia, imagenes, camaras y guiones.
#pragma once
#include <array>
#include <map>
#include <memory>

#include "unity/archivo.h"

struct Mat34 { float m[12]; };  // 3 filas x 4 columnas
// Todo lo que la logica del juego puede nombrar. "man" es su pareja en la logica traducida.
struct Cosa { int clase = 0; int32_t id = 0; void *man = nullptr; bool rota = false; std::string nombre; virtual ~Cosa() {} virtual bool esComp() const { return false; } };
struct Textura : Cosa { int ancho = 0, alto = 0, formato = 0, filtro = 0, repU = 0, repV = 0; int64_t desp = 0; uint32_t tam = 0; std::string archivo; const Archivo *dueno = nullptr; bool dentro = false, pantalla = false; mutable int8_t opaca = -1; mutable int mult = 1; int version = 0; std::vector<uint8_t> propios; };  // opaca: 1 si no tiene ningun punto transparente; -1 sin mirar. mult: los pixeles leidos son mult veces mas; version: crece cuando hay que volver a leerlos
int dibujoVita(const Textura &t);                                                      // laminas de botones que se redibujan (botones.cpp)
void pintaVita(const Textura &t, std::vector<uint8_t> &rgba);
extern int (*retocaTextura)(const Textura &t, int bits, std::vector<uint8_t> &d);  // los mods cambian aqui las laminas de letras; devuelve los bits nuevos
struct Imagen : Cosa { float borde[4] = {0, 0, 0, 0}, rect[4], pivote[2], ppu, trect[4], tdesp[2]; const Textura *tex = nullptr; };
struct Nodo;
struct Comp : Cosa { Nodo *nodo = nullptr; bool enc = true; bool esComp() const override { return true; } virtual Comp *copia() const { return new Comp(*this); } };
#define COPIA(T) Comp *copia() const override { return new T(*this); }
struct Sitio : Comp { COPIA(Sitio)  // Transform y RectTransform
    float pos[3] = {0, 0, 0}, giro[4] = {0, 0, 0, 1}, esc[3] = {1, 1, 1};
    Sitio *padre = nullptr;
    std::vector<Sitio *> hijos;
    bool rect = false;     // RectTransform: anclas (min y max), distancia al ancla, tamano extra, pivote y tamano final
    float anc[2][2] = {{.5f, .5f}, {.5f, .5f}}, ancPos[2] = {0, 0}, delta[2] = {100, 100}, piv[2] = {.5f, .5f}, tam[2] = {0, 0};
};
struct Nodo : Cosa {  // GameObject
    bool activo = true, visible = false, eterno = false, molde = false;  // visible: activo el y todos los de encima; molde: prefab, solo sirve para copiarlo
    int capa = 0, etiqueta = 0;
    Mat34 mundo;
    uint32_t ver = 0, verPadre = 0; float ult[10]; uint8_t lleva = 0;  // con que se calculo "mundo" (0: nunca); lleva: 1 piezas que cambian lo que cuelga, 2 piezas que se pintan
    Sitio *sitio = nullptr;
    const struct GrupoOrden *grupo = nullptr;  // el grupo de orden mas cercano, el o uno de encima
    std::vector<std::unique_ptr<Comp>> comps;  // el primero es su sitio
};
struct Malla : Cosa { std::vector<float> pos, uv; std::vector<uint32_t> col; std::vector<int32_t> ind; float lim[6] = {0, 0, 0, 0, 0, 0}; };  // 3, 2 y 1 por punto
struct Material : Cosa { std::string sombra; Cosa *sombraC = nullptr; std::map<int, Textura *> tex; std::map<int, float> num; std::map<int, std::array<float, 4>> col; bool pixel = false, iluminado = false; };
struct Pinta : Comp { COPIA(Pinta) int capaId = 0, capaOrden = 0, orden = 0, mascara = 0; Material *mat = nullptr; bool matPropio = false; };  // Renderer
struct Mascara : Pinta { COPIA(Mascara) Imagen *img = nullptr; bool rango = false; int capaA = 0, capaB = 0, ordenA = 0, ordenB = 0; };  // SpriteMask
struct GrupoOrden : Comp { COPIA(GrupoOrden) const GrupoOrden *padre = nullptr; int capaId = 0, capaOrden = 0, orden = 0; };  // SortingGroup
struct Dibujable : Pinta { COPIA(Dibujable) Imagen *img = nullptr; float color[4] = {1, 1, 1, 1}; bool flipX = false, flipY = false; int modo = 0, mosaico = 0; float tam[2] = {0, 0}; };
struct Suelto : Cosa { const Archivo *de = nullptr; Objeto datos{}; std::string espacio, guion; bool leido = false; };  // ScriptableObject
struct Pintor : Comp { COPIA(Pintor) Malla m; float color[4] = {1, 1, 1, 1}; Textura *tex = nullptr; Material *mat = nullptr; bool oculto = false, sinTransparentes = false, recorta = false; float recorte[4] = {0, 0, 0, 0}; };  // CanvasRenderer
struct Grupo : Comp { COPIA(Grupo) float alfa = 1; bool inter = true, bloquea = true, ignora = false; };  // CanvasGroup
struct Lienzo : Comp { COPIA(Lienzo) int modo = 2, canales = 0, capaId = 0, capaOrden = 0, orden = 0; bool sobre = false; std::vector<std::pair<const Pintor *, float>> lista; };  // Canvas; lista: lo que pinta este cuadro y su opacidad
struct Fuente : Comp { COPIA(Fuente) float vol = 1; Cosa *clip = nullptr; bool bucle = false, musica = false; };  // AudioSource
struct Sonido : Cosa { float largo = 0; std::string archivo; int64_t desp = 0, tam = 0; int hz = 44100, canales = 2; };
struct Cuerpo : Comp { COPIA(Cuerpo) int tipo = 0; float masa = 1, freno = 0, grav = 1, vel[2] = {0, 0}, fuerza[2] = {0, 0}, bote = 0, roce = 0.4f; bool quietoX = false, quietoY = false; };  // Rigidbody2D
struct Caja : Comp { COPIA(Caja) bool gatillo = false; float centro[3] = {0, 0, 0}, lado[3] = {1, 1, 1}; };  // BoxCollider2D y BoxCollider
struct Escrito : Cosa { std::string datos; };  // TextAsset
struct Control; struct Clip; struct Pista;
struct Animador : Comp { COPIA(Animador)
    const Control *c = nullptr; std::map<const Clip *, Clip *> cambio; std::vector<float> par; std::vector<std::shared_ptr<Pista>> pistas;
    int estado = 0, sig = -1; float t = 0, tSig = 0, mezcla = 0, dura = 0; bool listo = false, nuevo = false, enlazado = false, tiempoReal = false;
    const Clip *clip(const Clip *k) const { auto it = cambio.find(k); return it == cambio.end() ? k : it->second; }
};
struct Dibujo { const Comp *c; int n; struct N { int capa, orden; float z; const Comp *de; } k[5]; };  // k: grupos de orden, de fuera a dentro, y lo propio
struct Camara : Comp { COPIA(Camara) float fondo[4]; int limpiar; bool orto; float tamOrto, profundidad; uint32_t mascara; bool destino = false; };  // destino: pinta en la imagen de 480x270
struct Guion : Comp { COPIA(Guion) const Archivo *de = nullptr; Objeto datos{}; std::string espacio; int turno = 0; void *k = nullptr; bool despedido = false, despierto = false, encendido = false, empezado = false; uint32_t oye = 0; };  // oye: que avisos atiende; 0 = sin mirar

Mat34 matrizDe(const Sitio &s);
Mat34 por(const Mat34 &a, const Mat34 &b);
int propiedad(const std::string &nombre);  // numero fijo para cada nombre de propiedad de un material
void encaja(Sitio *s);                     // posicion y tamano segun las anclas
void desdePos(Sitio *s);                   // al reves: la distancia al ancla sale de la posicion
void recalcula(Sitio *s);                  // lo mismo para s y lo que cuelga de el, avisando de los cambios de tamano
extern void (*alCambiarTamano)(Nodo *n);

class Mundo {
public:
    explicit Mundo(std::string carpeta) : carpeta_(std::move(carpeta)) {}
    bool cargaEscena(const std::string &nombre);
    // De texturas.bin (tools/texturas.py). bits 4 u 8: 16 o 256 colores RGBA y luego los indices; 32: pixeles. 0 si no esta.
    int compacta(const Textura &t, std::vector<uint8_t> &sal);
    bool pixeles(const Textura &t, std::vector<uint8_t> &rgba);  // siempre RGBA8, fila 0 abajo
    Cosa *cosa(const Archivo *de, Ref r);   // objeto de la escena o imagen; nulo si aun no se sabe leer
    std::vector<Cosa *> recursoTodos(const std::string &ruta, bool carpeta);  // Resources.Load y LoadAll
    int etiqueta(const std::string &n);     // numero de una etiqueta (tag); -1 si no existe
    std::string nombreEtiqueta(int n);
    int capaPorNombre(const std::string &n);  // identificador de una capa de orden
    Textura *blanca();
    Material *materialUI();
    template <class T> T *anade(std::unique_ptr<T> c) { c->id = sigId_++; T *p = c.get(); otros_.push_back(std::move(c)); return p; }
    int32_t nuevoId() { return sigId_++; }
    Cosa *porId(int32_t id);
    const std::vector<Comp *> &deClase(int c);  // piezas vivas de una clase, sin contar moldes
    bool chocan(int capaA, int capaB);         // tabla de choques entre capas
    std::string nombreGuion(const Archivo *de, Ref r);
    int ordenDeCapa(int id);
    const std::string &carpeta() const { return carpeta_; }
    Nodo *nuevoNodo(const std::string &nombre);
    void pon(Nodo *n, std::unique_ptr<Comp> c);
    void activa(Nodo *n);                   // recalcula "visible" de n y lo que cuelga de el
    void prepara();                         // posiciones finales y listas de dibujo de este cuadro
    void barre();                           // suelta lo marcado como roto
    std::vector<Dibujo> dibujos;            // imagenes y lienzos, en orden de pintado
    std::vector<const Camara *> camaras;
    std::vector<std::unique_ptr<Nodo>> nodos, moldes;
    std::vector<Guion *> guiones, nuevos;   // en el orden en que deben despertar; los nacidos en marcha esperan al cuadro siguiente
    int cambios = 1;                        // crece cada vez que nace o muere una pieza
    bool sucio = false;                     // hay piezas rotas que soltar
    std::vector<std::string> avisos;
    size_t bytesArchivos() const;
    template <class F> void recursos(F f) { for (auto &t : texturas_) if (t.second) f((Cosa *)t.second.get()); for (auto &t : imagenes_) if (t.second) f((Cosa *)t.second.get()); for (auto &o : otros_) f(o.get()); }

private:
    const Archivo *abre(const std::string &nombre);
    const Objeto *busca(const Archivo *de, Ref r, const Archivo **en);
    const Textura *textura(const Archivo *de, Ref r);
    Imagen *imagen(const Archivo *de, Ref r);
    void leeNodos(const Archivo *a, const std::vector<int64_t> &ids, bool molde);
    void leeMolde(const Archivo *a, int64_t id);
    void leeEtiquetas();
    std::string carpeta_;
    int32_t sigId_ = 1;
    std::map<std::string, std::unique_ptr<Archivo>> archivos_;
    std::map<std::pair<const Archivo *, int64_t>, std::unique_ptr<Textura>> texturas_;
    std::map<std::pair<const Archivo *, int64_t>, std::unique_ptr<Imagen>> imagenes_;
    std::map<std::pair<const Archivo *, int64_t>, Cosa *> escena_, porRef_;
    std::vector<std::unique_ptr<Cosa>> otros_;
    std::multimap<std::string, Ref> rutas_;
    std::map<int, int> capas_;
    std::map<std::string, int> nomCapas_, etiquetas_;
    std::map<int, std::pair<int, std::vector<Comp *>>> porClase_;
    std::vector<uint32_t> choques_; std::vector<Dibujo> sueltos_; std::vector<Lienzo *> lienzos_; std::vector<std::pair<uint64_t, int>> turno_;
    void coloca(Sitio *t, Lienzo *l0, float alfa);
    Textura *blanca_ = nullptr;
    Material *matUI_ = nullptr;
};
