// Dibujos de los botones de la PS Vita, hechos por el proyecto: sustituyen en memoria a los del mando de PC.
// Tres laminas: GamepadGlyphs (botones sueltos), GamepadShape (el mando de Opciones) y ControlsButton (icono del boton de controles).
#include "unity/mundo.h"
#include <cmath>
#include <cstring>

namespace {
using Color = std::array<uint8_t, 4>;
constexpr Color BLANCO{235, 237, 233, 255}, BORDE{0, 0, 0, 219}, CUERPO{44, 45, 50, 255}, BRILLO{92, 94, 102, 255}, GRIS{122, 124, 130, 255}, HUNDIDO{66, 68, 74, 255}, NADA{235, 237, 233, 0};

struct Hoja {  // lamina con la fila 0 abajo; las piezas se dan por su esquina de abajo, y dentro de cada una la fila 0 es la de arriba
    std::vector<uint8_t> &p; int an, al, X = 0, Y = 0, w = 0, h = 0;
    void pieza(int x, int y, int an_, int al_, Color c = NADA) { X = x; Y = y; w = an_; h = al_; for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) pon(i, j, c); }
    uint8_t *en(int i, int j) { return &p[((Y + h - 1 - j) * an + X + i) * 4]; }
    void pon(int i, int j, Color c) { if (i >= 0 && j >= 0 && i < w && j < h) memcpy(en(i, j), c.data(), 4); }
    void letras(int x, int y, std::initializer_list<const char *> f, Color c) { for (const char *s : f) { for (int i = 0; s[i]; i++) if (s[i] == '#') pon(x + i, y, c); y++; } }
};
// Distancia a un rectangulo redondeado: negativa por dentro. r: arriba izq., arriba der., abajo der., abajo izq.
float lejos(float x, float y, float x0, float y0, float x1, float y1, const std::array<float, 4> &r) {
    const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, q = x < cx ? (y < cy ? r[0] : r[3]) : (y < cy ? r[1] : r[2]);
    const float dx = std::fabs(x - cx) - (x1 - x0) / 2 + q, dy = std::fabs(y - cy) - (y1 - y0) / 2 + q;
    return std::min(std::max(dx, dy), 0.f) + std::hypot(std::max(dx, 0.f), std::max(dy, 0.f)) - q;
}
void forma(Hoja &h, float x0, float y0, float x1, float y1, const std::array<float, 4> &r, Color borde, Color dentro, float grueso = 1) {
    for (int j = (int)y0; j < y1; j++) for (int i = (int)x0; i < x1; i++) { const float d = lejos(i + .5f, j + .5f, x0, y0, x1, y1, r); if (d < 0) h.pon(i, j, d > -grueso ? borde : dentro); }
}
void disco(Hoja &h, float cx, float cy, float r, Color borde, Color dentro, float grueso = 1) { forma(h, cx - r, cy - r, cx + r, cy + r, {r, r, r, r}, borde, dentro, grueso); }

// Figuras de los botones, en grande (color) y en pequeno (hueco sobre blanco).
void figura(Hoja &h, int cual, bool grande, Color c) {
    if (grande) switch (cual) {
        case 0: h.letras(4, 4, {"########", "#......#", "#......#", "#......#", "#......#", "#......#", "#......#", "########"}, c); break;
        case 1: h.letras(3, 3, {"....##....", "....##....", "...#..#...", "...#..#...", "..#....#..", "..#....#..", ".#......#.", "##########"}, c); break;
        case 2: h.letras(4, 4, {"..####..", ".#....#.", "#......#", "#......#", "#......#", "#......#", ".#....#.", "..####.."}, c); break;
        case 3: h.letras(4, 4, {"#......#", ".#....#.", "..#..#..", "...##...", "...##...", "..#..#..", ".#....#.", "#......#"}, c); break;
    } else switch (cual) {
        case 0: h.letras(2, 2, {"######", "#....#", "#....#", "#....#", "#....#", "######"}, c); break;
        case 1: h.letras(2, 2, {"..##..", "..##..", ".#..#.", ".#..#.", "######"}, c); break;
        case 2: h.letras(2, 2, {"..##..", ".#..#.", "#....#", "#....#", ".#..#.", "..##.."}, c); break;
        case 3: h.letras(2, 2, {"#....#", ".#..#.", "..##..", "..##..", ".#..#.", "#....#"}, c); break;
    }
}
void letra(Hoja &h, int x, int y, char q, Color c) {
    if (q == 'L') h.letras(x, y, {"#...", "#...", "#...", "#...", "####"}, c);
    else h.letras(x, y, {"###.", "#..#", "###.", "#.#.", "#..#"}, c);
}
void rotulo(Hoja &h, int x, int y, bool start, Color c) {
    if (start) h.letras(x, y, {"###.###.###", "#....#..#.#", "###..#..###", "..#..#..#.#", "###..#..#.#"}, c);
    else h.letras(x, y, {"###.###.#..", "#...#...#..", "###.##..#..", "..#.#...#..", "###.###.###"}, c);
}
// Un brazo de la cruceta de la Vita, que apunta al centro. lado: 0 arriba, 1 derecha, 2 abajo, 3 izquierda.
void brazo(Hoja &h, int lado, bool lleno) {
    static const char *const L[6] = {".####.", "######", "######", "######", ".####.", "..##.."}, *const V[6] = {".####.", "#....#", "#....#", "#....#", ".#..#.", "..##.."};
    for (int j = 0; j < 6; j++) for (int i = 0; i < 6; i++) if ((lleno ? L : V)[j][i] == '#') {
        const int a = 5 + i, b = j;
        if (lado == 0) h.pon(a, b, BLANCO); else if (lado == 1) h.pon(15 - b, a, BLANCO); else if (lado == 2) h.pon(a, 15 - b, BLANCO); else h.pon(b, a, BLANCO);
    }
}

void botones(Hoja h) {
    static const Color tinta[4] = {{226, 112, 200, 255}, {70, 204, 150, 255}, {236, 92, 92, 255}, {112, 172, 236, 255}};   // cuadrado, triangulo, circulo, equis
    for (int y : {240, 224, 208}) for (int k = 0; k < 4; k++) {  // las tres marcas de mando ensenan lo mismo
        h.pieza(k * 16, y, 16, 16); disco(h, 8, 8, 8, BORDE, CUERPO, 1.3f);
        for (int j = 1; j < 5; j++) for (int i = 0; i < 16; i++) { const float d = std::hypot(i + .5f - 8, j + .5f - 8); if (d < 6.7f && d > 5.7f) h.pon(i, j, BRILLO); }
        figura(h, k, true, tinta[k]);
        h.pieza(128 + k * 16, y + 6, 10, 10); disco(h, 5, 5, 5, BLANCO, BLANCO); figura(h, k, false, NADA);
    }
    h.pieza(64, 240, 16, 16); disco(h, 8, 8, 8, BLANCO, NADA, 1.3f);
    // L y R de la Vita: alargados, con la esquina de fuera redonda.
    for (int k = 0; k < 2; k++) {
        const std::array<float, 4> r = k ? std::array<float, 4>{2, 6, 3, 2} : std::array<float, 4>{2 + 4, 2, 2, 3}; const int d = k * 16; const char q = k ? 'R' : 'L';
        for (auto &z : {std::pair<int, int>{0, 192}, {32, 192}, {64, 208}, {64, 224}, {96, 224}}) { h.pieza(z.first + d, z.second, 16, 16); forma(h, 0, 3, 16, 13, r, BORDE, GRIS); for (int i = k ? 2 : 5; i < (k ? 11 : 14); i++) h.pon(i, 4, {168, 170, 176, 255}); letra(h, 6, 6, q, BLANCO); }
        for (int x : {64, 96}) { h.pieza(x + d, 192, 16, 16); forma(h, 0, 3, 16, 13, r, BLANCO, NADA); }
        for (auto &z : {std::pair<int, int>{128, 200}, {128, 184}, {192, 232}, {224, 232}}) { h.pieza(z.first + d, z.second, 16, 8); forma(h, 1, 0, 15, 8, k ? std::array<float, 4>{1, 5, 2, 1} : std::array<float, 4>{5, 1, 1, 2}, BLANCO, BLANCO); letra(h, 6, 2, q, NADA); }
        // SELECT y START: en pequeno usan los huecos de los gatillos de otra marca (S_InputGlyphs).
        h.pieza(192 + d, 216, 16, 8); forma(h, 0, 0, 16, 8, {4, 4, 4, 4}, BLANCO, BLANCO); rotulo(h, 3, 2, k, NADA);
    }
    for (auto &z : {std::array<int, 3>{16, 160, 0}, {0, 160, 1}, {96, 128, 1}, {96, 144, 1}}) { h.pieza(z[0], z[1], 16, 16); forma(h, 0, 4, 16, 13, {4, 4, 4, 4}, BORDE, CUERPO); rotulo(h, 3, 6, z[2], BLANCO); }
    for (int x : {64, 80}) { h.pieza(x, 160, 16, 16); forma(h, 0, 4, 16, 13, {4, 4, 4, 4}, BLANCO, NADA); }
    // Palancas vistas desde arriba, con su aro hundido.
    for (int k = 0; k < 2; k++) { h.pieza(k * 16, 128, 16, 32); h.pieza(k * 16, 137, 16, 16); disco(h, 8, 8, 8, BORDE, GRIS, 1.3f); disco(h, 8, 8, 5, HUNDIDO, HUNDIDO); letra(h, 6, 6, k ? 'R' : 'L', BLANCO); }
    h.pieza(64, 128, 16, 32); h.pieza(64, 137, 16, 16); disco(h, 8, 8, 8, BLANCO, NADA, 1.3f);
    // Cruceta: el brazo que se pulsa va lleno.
    const int filas[5] = {192, 160, 144, 128, 176};   // todos, arriba, derecha, abajo, izquierda
    for (int k = 0; k < 5; k++) { h.pieza(208, filas[k], 16, 16); for (int l = 0; l < 4; l++) brazo(h, l, k == 0 || l == k - 1); }
    // Pantalla tocada y L+R, en los huecos de pulsar las palancas, que la Vita no tiene.
    h.pieza(240, 112, 16, 16); forma(h, 0, 4, 16, 12, {2, 2, 2, 2}, BLANCO, NADA); h.letras(6, 6, {".##.", "####", "####", ".##."}, BLANCO);
    h.pieza(224, 112, 16, 16); h.letras(1, 5, {"#.........###.", "#......#..#..#", "#.....###.###.", "#......#..#.#.", "####......#..#"}, BLANCO);
}

void consola(Hoja h) {  // 160x96: la Vita de frente; los botones con letrero los pone el juego encima (S_ButtonPrompt)
    const Color linea{235, 237, 233, 120}, fondo{0, 0, 0, 120}, suave{153, 154, 151, 110}, negro{0, 0, 0, 200};
    h.pieza(0, 0, 160, 96);
    forma(h, 8, 12, 40, 30, {12, 3, 0, 0}, linea, fondo); forma(h, 120, 12, 152, 30, {3, 12, 0, 0}, linea, fondo);   // L y R
    forma(h, 0, 16, 160, 88, {31, 31, 31, 31}, linea, fondo);
    forma(h, 35, 27, 125, 78, {2, 2, 2, 2}, suave, negro);
    for (int l = 0; l < 4; l++) { const float x = 19 + (l == 1 ? 5.f : l == 3 ? -5.f : 0.f), y = 40 + (l == 0 ? -5.f : l == 2 ? 5.f : 0.f); forma(h, x - 2, y - 2, x + 3, y + 3, {1, 1, 1, 1}, suave, suave); }
    for (float x : {19.5f, 141.5f}) { disco(h, x, 64.5f, 6.5f, suave, negro); disco(h, x, 64.5f, 3.5f, suave, suave); }
    disco(h, 22.5f, 77.5f, 2, suave, suave); disco(h, 134, 77.5f, 1.5f, suave, suave); disco(h, 139, 77.5f, 1.5f, suave, suave);   // PS, SELECT y START
}

void icono(Hoja h) {  // 22x80, cuatro estados: el mando con cable pasa a ser una Vita, con los mismos colores de cada estado
    for (int k = 0; k < 4; k++) {
        h.X = 0; h.Y = 60 - 20 * k; h.w = 22; h.h = 20;
        auto es = [&](int i, int j, int a, int b, int c) { const uint8_t *q = h.en(i, j); return q[0] == a && q[1] == b && q[2] == c && q[3] == 255; };
        int sube = -1; for (int j = 0; j < 20 && sube < 0; j++) for (int i = 0; i < 22; i++) if (es(i, j, 222, 158, 65) || es(i, j, 117, 117, 117)) { sube = j - 8; break; }
        if (sube < 0 || sube > 3) continue;
        auto color = [&](int i, int j) { Color c; memcpy(c.data(), h.en(i, j + sube), 4); return c; };
        const Color b = color(9, 1 + 1), c = color(7, 6), d = color(7, 7), e = color(7, 8);
        for (int j = 3; j < 13; j++) for (int i = 3; i < 19; i++) { const Color q = color(i, j); if (q == c || q == d || q == e) h.pon(i, j + sube, b); }
        static const char *const f[8] = {".cccccccccccccc.", "cddccccccccccddc", "cedcbbbbbbbbcdec", "eeecbbbbbbbbcede", "cedcbbbbbbbbcdec", "cddcbbbbbbbbcddc", "cddccccccccccddc", ".cccccccccccccc."};
        for (int j = 0; j < 8; j++) for (int i = 0; i < 16; i++) if (f[j][i] != '.') h.pon(3 + i, 5 + j + sube, f[j][i] == 'b' ? b : f[j][i] == 'c' ? c : f[j][i] == 'd' ? d : e);
    }
}
}

int dibujoVita(const Textura &t) { return t.nombre == "GamepadGlyphs" && t.ancho == 256 && t.alto == 256 ? 1 : t.nombre == "GamepadShape" && t.ancho == 160 && t.alto == 96 ? 2 : t.nombre == "ControlsButton" && t.ancho == 22 && t.alto == 80 ? 3 : 0; }
void pintaVita(const Textura &t, std::vector<uint8_t> &p) { const int k = dibujoVita(t); Hoja h{p, t.ancho, t.alto}; if (k == 1) botones(h); else if (k == 2) consola(h); else if (k == 3) icono(h); }
