#include "vita/pinta_vita.h"

#include <vitaGL.h>
#include <vitashark.h>
#include <zlib.h>

#include <sys/stat.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

void anota(const char *f, ...);
static Mundo *W;
static std::map<const Textura *, std::pair<GLuint, int>> gl;  // y la version que se subio
static std::vector<uint8_t> px;
static EstadoPinta est;
// Medida por etapas: con opciones.txt "medir" se espera a la grafica tras cada etapa (mas lento, solo para pruebas).
#include <psp2/kernel/processmgr.h>
FILE *abrePrueba(const char *n);  // main_vita.cpp
bool pintaMide = false;
double pintaEtapa[16];
static uint64_t marca;
static void etapa(int i) { if (!pintaMide) return; glFinish(); uint64_t t = sceKernelGetProcessTimeWide(); if (i >= 0) pintaEtapa[i] += (t - marca) / 1000.0; marca = t; }

// ---- programas ----
// En el dialecto que entiende el traductor de vitaGL: una instruccion por linea (lo parte adapta) y sin bucles.
#define PASA "varying vec2 vUv; varying vec2 vLuz; varying vec4 vCol; varying vec2 vPix;"
static const std::string kPunto = "attribute vec2 pos; attribute vec2 uv; attribute vec2 luz; attribute vec4 col; uniform vec4 esc;" PASA
    "void main() { gl_Position = vec4(pos.x * esc.x - 1.0, 1.0 - pos.y * esc.y, 0.0, 1.0); vUv = uv; vLuz = vec2(luz.x, 1.0 - luz.y); vCol = col; vPix = pos; }";
static const std::string kLuzF = "uniform sampler2D tex;" PASA "void main() { gl_FragColor = texture2D(tex, vUv) * vCol; }";
// half: numeros cortos, que en esta grafica cuestan la mitad.
#define COLOR "uniform sampler2D tex; uniform sampler2D luces;"
#define UNA "half4 c = half4(texture2D(tex, vUv)) * half4(vCol); half3 l = half3(texture2D(luces, vLuz).rgb); c.rgb = c.rgb * l * half3(2.0);"
// Ajuste final: suma el halo, oscurece los bordes y pasa por la tabla de color. Todo en gamma 2: sqrt(c*c + h) evita ir y volver a luz lineal.
#define AJUSTE "uniform sampler2D halo; uniform sampler2D tabla; uniform vec4 q; uniform vec4 r;"
#define TABLA "x = min(x, half3(1.0)) * half(15.0); half b = min(floor(x.b), half(14.0)); vec2 t = vec2((b * 16.0 + x.r + 0.5) / 256.0, (x.g + 0.5) / 16.0);" \
    "half3 t0 = half3(texture2D(tabla, t).rgb); half3 t1 = half3(texture2D(tabla, t + vec2(0.0625, 0.0)).rgb);"
#define BORDE "vec2 v = abs(vH - vec2(0.5)) * r.x; x = x * half(pow(clamp(1.0 - dot(v, v), 0.0, 1.0), r.y));"
static const std::string kNormal = COLOR PASA "void main() { " UNA "gl_FragColor = c; }";
#define MASCARA "vec3 z = vec3(vPix.x, vPix.y, 1.0); half m = half(step(0.2, texture2D(forma, vec2(dot(fa, z), dot(fb, z))).a)); c.a = c.a * m;"
static const std::string kForma = COLOR "uniform sampler2D forma; uniform vec3 fa; uniform vec3 fb;" PASA "void main() { " UNA MASCARA "gl_FragColor = c; }";
static std::string cambio(const char *antes, const char *fin) {
    std::string s = COLOR; s += antes;
    for (int i = 0; i < 12; i++) { std::string n = std::to_string(i); s += "uniform vec4 de" + n + "; uniform vec4 en" + n + ";"; }
    s += PASA "void main() { vec4 t9 = texture2D(tex, vUv); vec3 o = t9.rgb; vec3 k = o; vec3 d;";
    for (int i = 0; i < 12; i++) { std::string n = std::to_string(i); s += "d = abs(o - de" + n + ".rgb); k = mix(en" + n + ".rgb, k, step(0.006, max(d.r, max(d.g, d.b))));"; }
    return s + "half3 l = half3(texture2D(luces, vLuz).rgb); half4 c = half4(vec4(k, t9.a) * vCol); c.rgb = c.rgb * l * half3(2.0);" + fin + "}";
}
// Los mismos, con el ajuste final puesto: para lo que se dibuja ya en la pantalla. q.xy: de pixel a halo; q.z: exposicion.
#define AJUSTA "vec2 vH = vec2(vPix.x * q.x, 1.0 - vPix.y * q.y); half3 h = half3(texture2D(halo, vH).rgb) * half(q.w); half3 x = sqrt(c.rgb * c.rgb + h) * half(q.z);"
#define PON "gl_FragColor = vec4(mix(t0, t1, x.b - b), c.a);"
static const std::string kNormalA = COLOR AJUSTE PASA "void main() { " UNA AJUSTA TABLA PON "}";
static const std::string kNormalB = COLOR AJUSTE PASA "void main() { " UNA AJUSTA BORDE TABLA PON "}";
static const std::string kFormaA = COLOR AJUSTE "uniform sampler2D forma; uniform vec3 fa; uniform vec3 fb;" PASA "void main() { " UNA MASCARA AJUSTA TABLA PON "}";
static const std::string kCopia = "uniform sampler2D tex;" PASA "void main() { gl_FragColor = vec4(texture2D(tex, vUv).rgb, 1.0); }";
static const std::string kLleno = "attribute vec2 pos; varying vec2 vUv; void main() { gl_Position = vec4(pos.x * 2.0 - 1.0, pos.y * 2.0 - 1.0, 0.0, 1.0); vUv = pos; }";
static const std::string kFiltra = "uniform sampler2D tex; uniform vec4 q; uniform vec4 r; varying vec2 vUv;"
    "void main() { half3 c = half3(texture2D(tex, vUv).rgb); half m = max(c.r, max(c.g, c.b)); half s = clamp(m - half(q.x) + half(q.y), half(0.0), half(q.z)); s = s * s * half(q.w); gl_FragColor = vec4(c * max(m - half(q.x), s) / max(m, half(0.001)) * half(r.x), 1.0); }";
// Nueve muestras con el mismo ancho de borron que las 25 de Unity (varianza 2,8 pixeles por eje).
static std::string baja() {
    std::string s = "uniform sampler2D tex; uniform vec2 paso; varying vec2 vUv; void main() { half3 c = half3(0.0);";
    static const float o[] = {-1.95f, 0, 1.95f}, g[] = {.37f, .26f, .37f};
    for (int y = 0; y < 3; y++) for (int x = 0; x < 3; x++) { char b[140]; snprintf(b, sizeof b, "c = c + half3(texture2D(tex, vUv + vec2(%.2f, %.2f) * paso).rgb) * half(%.5f);", o[x], o[y], g[x] * g[y]); s += b; }
    return s + "gl_FragColor = vec4(c, 1.0); }";
}
static const std::string kSube = "uniform sampler2D tex; uniform float k; varying vec2 vUv; void main() { gl_FragColor = vec4(texture2D(tex, vUv).rgb, k); }";
// Junta los cinco tamanos del halo de una vez (Unity los suma de dos en dos): cada cambio de lamina cuesta 0,7 ms en la Vita.
static std::string junta() {
    std::string s = "uniform sampler2D n0; uniform sampler2D n1; uniform sampler2D n2; uniform sampler2D n3; uniform sampler2D n4; uniform vec4 q; uniform vec4 r; varying vec2 vUv; void main() {"
        "half3 c = half3(texture2D(n0, vUv).rgb) * half(q.x) + half3(texture2D(n1, vUv).rgb) * half(q.y) + half3(texture2D(n2, vUv).rgb) * half(q.z);";
    for (int n = 3; n < 5; n++) { std::string k = std::to_string(n), o = n == 3 ? "o3" : "o4", w = n == 3 ? "q.w" : "r.x";  // los pequenos, con muestras repartidas para que no se vean cuadros
        s += "vec2 " + o + " = vec2(" + (n == 3 ? "0.0166, 0.0294" : "0.0333, 0.0625") + ");";
        for (const char *d : {"vec2(1.0, 1.0)", "vec2(-1.0, 1.0)", "vec2(1.0, -1.0)", "vec2(-1.0, -1.0)"}) s += "c = c + half3(texture2D(n" + k + ", vUv + " + o + " * " + d + ").rgb) * half(" + w + ");"; }
    return s + "gl_FragColor = vec4(c, 1.0); }";
}
// q.x: escala vertical del halo, q.y: su desplazamiento, q.z: exposicion; r: borde.
#define LLENA "varying vec2 vUv; void main() { half3 c = half3(texture2D(tex, vUv).rgb); vec2 vH = vec2(vUv.x, vUv.y * q.x + q.y); half3 h = half3(texture2D(halo, vH).rgb) * half(q.w); half3 x = sqrt(c * c + h) * half(q.z);"
static const std::string kFinal = "uniform sampler2D tex;" AJUSTE LLENA TABLA "gl_FragColor = vec4(mix(t0, t1, x.b - b), 1.0); }";
static const std::string kFinalB = "uniform sampler2D tex;" AJUSTE LLENA BORDE TABLA "gl_FragColor = vec4(mix(t0, t1, x.b - b), 1.0); }";
// Los dos ajustes (juego y pantalla) seguidos, sin lamina intermedia. s: halo y exposicion del primero.
static std::string doble(bool borde) {
    std::string s = "uniform sampler2D tex; uniform sampler2D halo1; uniform sampler2D tabla1; uniform vec4 prim;" AJUSTE "varying vec2 vUv; void main() { half3 c = half3(texture2D(tex, vUv).rgb);"
        "half3 jue = sqrt(c * c + half3(texture2D(halo1, vUv).rgb) * half(prim.x)) * half(prim.y); jue = min(jue, half3(1.0)) * half(15.0); half b1 = min(floor(jue.b), half(14.0)); vec2 uj = vec2((b1 * 16.0 + jue.r + 0.5) / 256.0, (jue.g + 0.5) / 16.0);"
        "half3 uu0 = half3(texture2D(tabla1, uj).rgb); half3 uu1 = half3(texture2D(tabla1, uj + vec2(0.0625, 0.0)).rgb); c = mix(uu0, uu1, jue.b - b1);"
        "vec2 vH = vec2(vUv.x, vUv.y * q.x + q.y); half3 h = half3(texture2D(halo, vH).rgb) * half(q.w); half3 x = sqrt(c * c + h) * half(q.z);";
    if (borde) s += BORDE;
    return s + TABLA "gl_FragColor = vec4(mix(t0, t1, x.b - b), 1.0); }";
}
static const std::string kLiso = PASA "void main() { gl_FragColor = vCol; }";
static std::string adapta(const std::string &t) { std::string o; for (char c : t) { if (c == ' ' && !o.empty() && o.back() == '\n') continue; o += c; if (c == ';' || c == '{' || c == '}') o += '\n'; } return o; }

struct Prog { GLuint id = 0; GLint esc, q, r, s, k, fa, fb, de[12], a[12]; };
static Prog pLuz, pNormal, pForma, pCambio, pNormalA, pNormalB, pFormaA, pCambioA, pCopia, pLiso, pFiltra, pBaja, pJunta, pSube, pFinal, pFinalB, pDoble, pDobleB;
static GLuint sombra(GLenum t, const std::string &x) {
    std::string y = adapta(x); const char *s = y.c_str(); GLuint h = glCreateShader(t); glShaderSource(h, 1, &s, nullptr); glCompileShader(h);
    GLint ok = 0; glGetShaderiv(h, GL_COMPILE_STATUS, &ok);
    if (!ok) { char b[400] = ""; glGetShaderInfoLog(h, sizeof b, nullptr, b); anota("ERROR: programa grafico sin compilar: %s", b); }
    return h;
}
// Compilar cada programa cuesta 0,5-1 s en la Vita: la primera vez se guardan hechos en ux0:data/shogunshowdown/graficos.
static const char *const kGraf = "ux0:data/shogunshowdown/graficos";
static GLuint guardada(GLenum t, uint32_t clave) {
    char n[96]; snprintf(n, sizeof n, "%s/%08x_%c.bin", kGraf, (unsigned)clave, t == GL_VERTEX_SHADER ? 'v' : 'f'); FILE *f = fopen(n, "rb"); if (!f) return 0;
    std::vector<uint8_t> b(256 * 1024); size_t k = fread(b.data(), 1, b.size(), f); fclose(f);
    uint32_t c[2]; if (k < 16) return 0;
    memcpy(c, b.data(), 8); if (c[0] != k - 8 || c[1] != crc32(0, &b[8], (uInt)(k - 8))) return 0;
    GLuint h = glCreateShader(t); glShaderBinary(1, &h, 0, &b[8], (GLsizei)(k - 8));
    if (GLenum e = glGetError()) { anota("AVISO programa guardado sin usar (%x)", e); glDeleteShader(h); return 0; }
    return h;
}
static void guarda(GLuint h, GLenum t, uint32_t clave) {
    std::vector<uint8_t> b(256 * 1024); GLsizei k = 0; vglGetShaderBinary(h, (GLsizei)b.size() - 8, &k, &b[8]); if (k <= 0) return;
    uint32_t c[2] = {(uint32_t)k, (uint32_t)crc32(0, &b[8], (uInt)k)}; memcpy(b.data(), c, 8);
    char n[96]; snprintf(n, sizeof n, "%s/%08x_%c.bin", kGraf, (unsigned)clave, t == GL_VERTEX_SHADER ? 'v' : 'f'); if (FILE *f = fopen(n, "wb")) { fwrite(b.data(), 1, (size_t)k + 8, f); fclose(f); }
}
static Prog prog(const std::string &f, bool puntos) {
    vglSetSemanticBindingMode(VGL_MODE_SHADER_PAIR);
    const std::string todo = (puntos ? kPunto : kLleno) + "|" + f; const uint32_t clave = (uint32_t)crc32(1, (const Bytef *)todo.data(), (uInt)todo.size());
    GLuint v = guardada(GL_VERTEX_SHADER, clave), g = v ? guardada(GL_FRAGMENT_SHADER, clave) : 0;
    if (!g) { v = sombra(GL_VERTEX_SHADER, puntos ? kPunto : kLleno); g = sombra(GL_FRAGMENT_SHADER, f); guarda(v, GL_VERTEX_SHADER, clave); guarda(g, GL_FRAGMENT_SHADER, clave); }
    Prog p; p.id = glCreateProgram(); glAttachShader(p.id, v); glAttachShader(p.id, g);
    glBindAttribLocation(p.id, 0, "pos"); if (puntos) { glBindAttribLocation(p.id, 1, "uv"); glBindAttribLocation(p.id, 2, "luz"); glBindAttribLocation(p.id, 3, "col"); }
    glLinkProgram(p.id); GLint ok = 0; glGetProgramiv(p.id, GL_LINK_STATUS, &ok); anota("programa %u: %s", (unsigned)p.id, ok ? "bien" : "SIN ENLAZAR"); glUseProgram(p.id);
    int i = 0; for (const char *n : {"tex", "luces", "forma"}) { GLint u = glGetUniformLocation(p.id, n); if (u >= 0) glUniform1i(u, i); i++; }
    i = 1; for (const char *n : {"halo", "tabla"}) { GLint u = glGetUniformLocation(p.id, n); if (u >= 0) glUniform1i(u, puntos ? i + 2 : i); i++; }
    i = 3; for (const char *n : {"halo1", "tabla1"}) { GLint u = glGetUniformLocation(p.id, n); if (u >= 0) glUniform1i(u, i); i++; }
    i = 0; for (const char *n : {"n0", "n1", "n2", "n3", "n4"}) { GLint u = glGetUniformLocation(p.id, n); if (u >= 0) glUniform1i(u, i); i++; }
    p.esc = glGetUniformLocation(p.id, "esc"); p.q = glGetUniformLocation(p.id, "q"); p.r = glGetUniformLocation(p.id, "r"); p.s = glGetUniformLocation(p.id, "prim"); p.k = glGetUniformLocation(p.id, "k"); if (p.k < 0) p.k = glGetUniformLocation(p.id, "paso");
    p.fa = glGetUniformLocation(p.id, "fa"); p.fb = glGetUniformLocation(p.id, "fb"); for (int j = 0; j < 12; j++) { p.de[j] = glGetUniformLocation(p.id, ("de" + std::to_string(j)).c_str()); p.a[j] = glGetUniformLocation(p.id, ("en" + std::to_string(j)).c_str()); }
    return p;
}

// ---- laminas ----
struct Hoja { GLuint tex = 0, fbo = 0; int w = 0, h = 0; };
static GLuint textura(int w, int h, const void *d, int filtro, int borde) {
    GLuint t; glGenTextures(1, &t); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, d);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filtro); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filtro);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, borde); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, borde);
    return t;
}
static Hoja hoja(int w, int h) {
    anota("lamina %dx%d", w, h); Hoja o; o.w = w; o.h = h; o.tex = textura(w, h, nullptr, GL_LINEAR, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &o.fbo); glBindFramebuffer(GL_FRAMEBUFFER, o.fbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, o.tex, 0);
    GLenum e = glCheckFramebufferStatus(GL_FRAMEBUFFER); if (e != GL_FRAMEBUFFER_COMPLETE) anota("ERROR: lamina de %dx%d sin preparar (%x)", w, h, e);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return o;
}
static Hoja hLuz, hBaja, hBaja2, hAlta, hFondo;
struct Halo { std::vector<Hoja> h; Hoja sal; bool listo = false; };  // cinco tamanos y el resultado
static Halo haBaja, haAlta;
static GLuint tablas[2], negro; static Efectos deTabla[2]; static bool hayTabla[2]; static uint8_t bTabla[2][16 * 16 * 16 * 4];
static Halo halo(int w, int h) { Halo r; for (int i = 1; i <= 5; i++) r.h.push_back(hoja(std::max(1, w >> i), std::max(1, h >> i))); r.sal = hoja(w / 2, h / 2); return r; }

// Con 16 colores van dos pixeles por byte. Cual va primero se comprueba al arrancar pintando uno (consola y emulador podrian diferir).
static bool parAlto = false;
static GLuint paleta(int bits, int w, int h, std::vector<uint8_t> &d, int f) {
    if (bits == 4 && parAlto) for (size_t i = 64; i < d.size(); i++) d[i] = (uint8_t)(d[i] << 4 | d[i] >> 4);
    GLuint id; glGenTextures(1, &id); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, id);
    glCompressedTexImage2D(GL_TEXTURE_2D, 0, bits == 4 ? GL_PALETTE4_RGBA8_OES : GL_PALETTE8_RGBA8_OES, w, h, 0, (GLsizei)d.size(), d.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return id;
}
static void compruebaPares() {  // primer pixel de cada fila en blanco, lo demas negro
    std::vector<uint8_t> d(64 + 16 * 16 / 2, 0); for (int i = 0; i < 16; i++) d[i * 4 + 3] = 255;
    d[4] = d[5] = d[6] = 255; for (int y = 0; y < 16; y++) d[64 + y * 8] = 1;
    GLuint t = paleta(4, 16, 16, d, GL_NEAREST); Hoja h = hoja(16, 16); uint8_t q[16 * 16 * 4] = {};
    glBindFramebuffer(GL_FRAMEBUFFER, h.fbo); glViewport(0, 0, 16, 16); glDisable(GL_BLEND); glEnableVertexAttribArray(0);
    glUseProgram(pSube.id); glUniform1f(pSube.k, 1); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, t);
    static const float v[8] = {0, 0, 1, 0, 0, 1, 1, 1}; glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, v); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); glFinish();
    glReadPixels(0, 0, 16, 16, GL_RGBA, GL_UNSIGNED_BYTE, q); const int x0 = q[8 * 64], x1 = q[8 * 64 + 4]; parAlto = x1 > x0;
    anota("orden de los pares de pixeles: %d %d -> %s", x0, x1, x0 == x1 ? "SIN SABER" : parAlto ? "primero el alto" : "primero el bajo");
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glDeleteTextures(1, &t); glDeleteFramebuffers(1, &h.fbo); glDeleteTextures(1, &h.tex);
}
static GLuint sube(const Textura *t) {
    auto it = gl.find(t); if (it != gl.end()) { if (it->second.second == t->version) return it->second.first; if (it->second.first) glDeleteTextures(1, &it->second.first); }
    GLuint id = 0;
    const int bits = t->propios.empty() ? W->compacta(*t, px) : 0;
    if ((bits == 4 && t->ancho % 16 == 0) || (bits == 8 && t->ancho % 8 == 0)) {  // con paleta: de 4 a 8 veces menos memoria (vitaGL no rellena las filas de otros anchos)
        id = paleta(bits, t->ancho * t->mult, t->alto * t->mult, px, t->filtro == 0 ? GL_NEAREST : GL_LINEAR);
        if (GLenum e = glGetError()) anota("ERROR: textura con paleta %s %dx%d (%x)", t->nombre.c_str(), t->ancho, t->alto, e);
    } else if (W->pixeles(*t, px)) { int f = t->filtro == 0 ? GL_NEAREST : GL_LINEAR; id = textura(t->ancho * t->mult, t->alto * t->mult, px.data(), f, GL_CLAMP_TO_EDGE); if (GLenum e = glGetError()) anota("ERROR: textura %s (%x)", t->nombre.c_str(), e); }
    gl[t] = {id, t->version}; return id;
}
void pintaSube() { W->recursos([&](Cosa *c) { if (c->clase == 28) sube((Textura *)c); }); px = {}; }
void pintaInicia(Mundo &w) {
    W = &w; shark_install_log_cb([](const char *m, shark_log_level n, int l) { if (n != SHARK_LOG_INFO) anota("grafica %s linea %d: %s", n == SHARK_LOG_ERROR ? "ERROR" : "aviso", l, m); });
    mkdir(kGraf, 0777);
    pLuz = prog(kLuzF, true); pNormal = prog(kNormal, true); pForma = prog(kForma, true); pCambio = prog(cambio("", "gl_FragColor = c;"), true);
    pNormalA = prog(kNormalA, true); pNormalB = prog(kNormalB, true); pFormaA = prog(kFormaA, true); pCambioA = prog(cambio(AJUSTE, AJUSTA TABLA PON), true); pCopia = prog(kCopia, true); pLiso = prog(kLiso, true);
    pFiltra = prog(kFiltra, false); pBaja = prog(baja(), false); pSube = prog(kSube, false); pFinal = prog(kFinal, false); pFinalB = prog(kFinalB, false);
    pJunta = prog(junta(), false); pDoble = prog(doble(false), false); pDobleB = prog(doble(true), false);
    hLuz = hoja(kLuzA, kLuzB); hBaja = hoja(kJuegoA, kJuegoB); hBaja2 = hoja(kJuegoA, kJuegoB); hFondo = hoja(kJuegoA, kJuegoB); hAlta = hoja(kAncho / 2, kAlto / 2);
    haBaja = halo(kJuegoA, kJuegoB); haAlta = halo(kAncho / 2, kAlto / 2);
    for (GLuint t : {hBaja2.tex, hFondo.tex}) { glBindTexture(GL_TEXTURE_2D, t); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); }
    negro = textura(8, 8, std::vector<uint8_t>(256, 0).data(), GL_NEAREST, GL_CLAMP_TO_EDGE);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); compruebaPares();
    if (GLenum e = glGetError()) anota("ERROR: grafica sin preparar (%x)", e);
}

static void usa(int u, GLuint t) { glActiveTexture(GL_TEXTURE0 + u); glBindTexture(GL_TEXTURE_2D, t); }
static void a(const Hoja &h) { glBindFramebuffer(GL_FRAMEBUFFER, h.fbo); glViewport(0, 0, h.w, h.h); }
static void lleno() { static const float q[8] = {0, 0, 1, 0, 0, 1, 1, 1}; glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, q); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); }
static void plano() { glDisable(GL_BLEND); for (int i = 1; i < 4; i++) glDisableVertexAttribArray(i); glEnableVertexAttribArray(0); }

// ---- brillo y color ----
// Se guarda multiplicado por su maximo posible, para aprovechar los 8 bits: si no, lo oscuro sale a cuadros.
static float gana(const Efectos &e) { return 1 / std::max(.05f, 1 - std::pow(e.umbral, 2.2f)); }
static void hazHalo(const Hoja &de, const Efectos &e, Halo &h, int et) {  // halo de lo mas claro; se usa en los cuadros siguientes
    h.listo = e.brillo > 0; if (!h.listo) return;
    plano();
    const float u = std::pow(e.umbral, 2.2f), q[4] = {u, u * .5f, u, 1 / (2 * u + .0001f)}, k = .05f + .9f * e.reparto, m = 1 - k;
    glUseProgram(pFiltra.id); glUniform4fv(pFiltra.q, 1, q); const float g[4] = {gana(e), 0, 0, 0}; glUniform4fv(pFiltra.r, 1, g); usa(0, de.tex); a(h.h[0]); lleno(); etapa(et);
    glUseProgram(pBaja.id);
    for (size_t i = 1; i < h.h.size(); i++) { const float s[2] = {1.f / h.h[i].w, 1.f / h.h[i].h}; glUniform2fv(pBaja.k, 1, s); usa(0, h.h[i - 1].tex); a(h.h[i]); lleno(); }
    etapa(et + 1);
    const float f[4] = {m, m * k, m * k * k, m * k * k * k / 4}, z[4] = {k * k * k * k / 4, 0, 0, 0};
    glUseProgram(pJunta.id); glUniform4fv(pJunta.q, 1, f); glUniform4fv(pJunta.r, 1, z); for (int i = 0; i < 5; i++) usa(i, h.h[i].tex); a(h.sal); lleno(); etapa(et + 2);
}
static GLuint texHalo(const Halo &h) { return h.listo ? h.sal.tex : negro; }
static int hazTabla(const Efectos &e, int propia) {
    const float t[] = {e.contraste, e.filtro[0], e.filtro[1], e.filtro[2], e.tono, e.satura};
    for (int i = 0; i < 2; i++) { const Efectos &o = deTabla[i]; const float x[] = {o.contraste, o.filtro[0], o.filtro[1], o.filtro[2], o.tono, o.satura}; if (hayTabla[i] && !memcmp(t, x, sizeof t)) return i; }
    int n = propia; uint8_t *b = bTabla[n]; tablaColor(e, b, 16); usa(0, tablas[n]);
    if (!tablas[n]) tablas[n] = textura(256, 16, b, GL_LINEAR, GL_CLAMP_TO_EDGE); else glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 16, GL_RGBA, GL_UNSIGNED_BYTE, b);
    deTabla[n] = e; hayTabla[n] = true; return n;
}
static float expo(const Efectos &e) { return std::exp2(e.expo / 2.2f); }
// Ajuste final de una lamina de 480x270. En pantalla: el halo es de 960x544, con el juego centrado.
static void final(const Hoja &de, const Hoja &sal, const Efectos &e, GLuint h, int tab, bool pantalla, int et) {
    plano(); const Prog &p = e.vFuerza > 0 ? pFinalB : pFinal; glUseProgram(p.id);
    const float q[4] = {pantalla ? 540.f / kAlto : 1, pantalla ? 2.f / kAlto : 0, expo(e), e.brillo / gana(e)}, r[4] = {e.vFuerza * 3, std::max(0.01f, e.vSuave * 5) / 2.2f, 0, 0};
    glUniform4fv(p.q, 1, q); if (e.vFuerza > 0) glUniform4fv(p.r, 1, r);
    a(sal); usa(0, de.tex); usa(1, h); usa(2, tablas[tab]); lleno(); etapa(et);
}

static void finalDoble(const Efectos &e, int tab, const Efectos &e2, int tab2, int et) {  // de hBaja a hFondo
    plano(); const Prog &p = e2.vFuerza > 0 ? pDobleB : pDoble; glUseProgram(p.id);
    const float s[4] = {e.brillo / gana(e), expo(e), 0, 0}, q[4] = {540.f / kAlto, 2.f / kAlto, expo(e2), e2.brillo / gana(e2)}, r[4] = {e2.vFuerza * 3, std::max(0.01f, e2.vSuave * 5) / 2.2f, 0, 0};
    glUniform4fv(p.s, 1, s); glUniform4fv(p.q, 1, q); if (e2.vFuerza > 0) glUniform4fv(p.r, 1, r);
    a(hFondo); usa(0, hBaja.tex); usa(1, texHalo(haAlta)); usa(2, tablas[tab2]); usa(3, texHalo(haBaja)); usa(4, tablas[tab]); lleno(); etapa(et);
}

// ---- figuras ----
// aj: null = sin ajuste final; si no, se aplica en cada figura (halo h, tabla tab) y el fondo ya viene ajustado en hFondo.
static void lamina(const Pintura &p, const Lamina &l, float ancho, float alto, bool luces, const Efectos *aj = nullptr, GLuint h = 0, int tab = 0) {
    float f[3] = {l.fondo[0], l.fondo[1], l.fondo[2]};
    if (aj) { int c[3]; for (int i = 0; i < 3; i++) c[i] = (int)(std::clamp(f[i], 0.f, 1.f) * 15 + .5f); const uint8_t *b = &bTabla[tab][(c[1] * 256 + c[2] * 16 + c[0]) * 4]; for (int i = 0; i < 3; i++) f[i] = b[i] / 255.f; }
    glClearColor(luces ? 0 : f[0], luces ? 0 : f[1], luces ? 0 : f[2], 1); glClear(GL_COLOR_BUFFER_BIT);
    est.tandas += (int)l.t.size(); est.puntos += (int)l.p.size();
    if (l.p.empty()) return;
    glEnable(GL_BLEND);
    for (int i = 0; i < 4; i++) glEnableVertexAttribArray(i);
    const GLsizei s = sizeof(Punto);
    const Prog *q = nullptr; int suma = -1;
    if (!luces) usa(1, hLuz.tex);
    if (aj) { usa(3, h); usa(4, tablas[tab]); }
    for (const Tanda &t : l.t) {
        const bool copia = aj && t.tex->pantalla;
        // Velos de un solo color y sin luz: ni ajuste ni texturas (los hay a pantalla completa casi siempre).
        const bool liso = !luces && !t.suma && t.forma < 0 && !t.cambio && t.tex == W->blanca() && l.p[t.ini].lx * kLuzA > kLuzA - 9 && l.p[t.ini].ly * kLuzB > kLuzB - 9;
        const bool pone = aj && !t.suma && !liso;
        GLuint id = t.tex->pantalla ? (aj ? hFondo.tex : hBaja2.tex) : sube(t.tex);
        if (!id) continue;
        const Prog *n = luces ? &pLuz : copia ? &pCopia : liso ? &pLiso : t.forma >= 0 ? (pone ? &pFormaA : &pForma) : t.cambio ? (pone ? &pCambioA : &pCambio) : pone ? (aj->vFuerza > 0 ? &pNormalB : &pNormalA) : &pNormal;
        if (n != q) {
            q = n; glUseProgram(q->id); const float e[4] = {2.f / ancho, 2.f / alto, 0, 0}; glUniform4fv(q->esc, 1, e);
            if (pone && !copia) { const float a[4] = {1.f / ancho, 1.f / alto, expo(*aj), aj->brillo / gana(*aj)}, r[4] = {aj->vFuerza * 3, std::max(0.01f, aj->vSuave * 5) / 2.2f, 0, 0}; glUniform4fv(q->q, 1, a); if (q == &pNormalB) glUniform4fv(q->r, 1, r); }
        }
        const int mezcla = copia ? 2 : t.suma;
        if (suma != mezcla) { if (mezcla == 2) glDisable(GL_BLEND); else { if (suma == 2) glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, mezcla ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA); } suma = mezcla; }
        if (t.forma >= 0) { const Forma &f = p.formas[t.forma]; usa(2, sube(f.tex)); glUniform3fv(q->fa, 1, f.a); glUniform3fv(q->fb, 1, f.b); }
        if (t.cambio && (q == &pCambio || q == &pCambioA)) {
            static std::map<const Material *, std::array<float, 96>> tb; auto it = tb.find(t.cambio);
            if (it == tb.end()) {
                std::array<float, 96> x; x.fill(9);
                for (int i = 0; i < 12; i++) { auto o = t.cambio->col.find(propiedad("_Original_" + std::to_string(i))), r = t.cambio->col.find(propiedad("_Replacement_" + std::to_string(i))); if (o != t.cambio->col.end() && r != t.cambio->col.end()) { memcpy(&x[i * 4], o->second.data(), 16); memcpy(&x[48 + i * 4], r->second.data(), 16); } }
                it = tb.emplace(t.cambio, x).first;
            }
            for (int i = 0; i < 12; i++) { glUniform4fv(q->de[i], 1, &it->second[i * 4]); glUniform4fv(q->a[i], 1, &it->second[48 + i * 4]); }
        }
        usa(0, id);
        const Punto *b = &l.p[t.ini];
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, s, &b->x); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, s, &b->u); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, s, &b->lx); glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, s, b->c);
        glDrawArrays(GL_TRIANGLES, 0, t.n);
    }
}
void pintaCuadro(const Pintura &p) {
    int t = est.tandas, n = est.puntos; est.tandas = est.puntos = 0;
    auto pantalla = [] { glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, kAncho, kAlto); };
    etapa(-1); a(hLuz); lamina(p, p.luces, hLuz.w, hLuz.h, true); etapa(0);
    // Los halos salen con uno o dos cuadros de retraso, uno en cada cuadro: no se nota y ahorra la mitad.
    static int turno = 0; turno ^= 1;
    const bool fondo = !p.baja.t.empty(); int t1 = 0; const int t2 = hazTabla(p.efAlta, 1);
    if (fondo) {
        a(hBaja); lamina(p, p.baja, kJuegoA, kJuegoB, false); etapa(1);
        t1 = hazTabla(p.efBaja, 0); finalDoble(p.efBaja, t1, p.efAlta, t2, 10);
    }
    pantalla(); lamina(p, p.alta, kAncho, kAlto, false, &p.efAlta, texHalo(haAlta), t2); etapa(11);
    if (turno && fondo) hazHalo(hBaja, p.efBaja, haBaja, 2);
    if (!turno || !fondo) {
        if (p.efAlta.brillo > 0) { if (fondo) final(hBaja, hBaja2, p.efBaja, texHalo(haBaja), t1, false, 5); a(hAlta); lamina(p, p.alta, kAncho, kAlto, false); etapa(6); }
        hazHalo(hAlta, p.efAlta, haAlta, 7);
    }
    static int ver = -1; if (ver < 0) { ver = 0; if (FILE *f = abrePrueba("ver.txt")) { ver = 9; fclose(f); } }
    if (ver == 9) {  // para buscar fallos: todas las laminas a la vez
        pantalla(); glClearColor(0.3f, 0, 0.3f, 1); glClear(GL_COLOR_BUFFER_BIT); plano(); glUseProgram(pSube.id); glUniform1f(pSube.k, 1); int i = 0;
        for (GLuint x : {hLuz.tex, hBaja.tex, hBaja2.tex, hAlta.tex, haAlta.sal.tex, hFondo.tex, haBaja.sal.tex, tablas[0], haAlta.h[1].tex}) { glViewport(i % 3 * 320, i / 3 * 181, 316, 178); usa(0, x); lleno(); i++; }
    }
    est.tandas = std::max(t, est.tandas); est.puntos = std::max(n, est.puntos);
}
// Banco de pruebas (opciones.txt "banco"): cuanto cuesta cada cosa por separado.
void pintaBanco() {
    Hoja g = hoja(kAncho, kAlto), mini = hoja(16, 8), mini2 = hoja(16, 8);
    auto mide = [](const char *n, int veces, auto f) {
        glFinish(); uint64_t t = sceKernelGetProcessTimeWide(); for (int i = 0; i < veces; i++) f(i); uint64_t c = sceKernelGetProcessTimeWide(); glFinish(); uint64_t e = sceKernelGetProcessTimeWide();
        anota("banco %s: %.3f ms cada una (de ellos ordenes %.3f)", n, (e - t) / 1000.0 / veces, (c - t) / 1000.0 / veces);
    };
    plano(); glUseProgram(pSube.id); glUniform1f(pSube.k, 1);
    auto pant = [] { glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, kAncho, kAlto); };
    for (int v = 0; v < 2; v++) {
        mide("nada", 20, [](int) {});
        mide("lamina 16x8", 40, [&](int i) { usa(0, (i & 1 ? mini : mini2).tex); a(i & 1 ? mini2 : mini); lleno(); });
        mide("lamina 16x8 limpiando", 40, [&](int i) { usa(0, (i & 1 ? mini : mini2).tex); a(i & 1 ? mini2 : mini); glClear(GL_COLOR_BUFFER_BIT); lleno(); });
        mide("copia a 480x270", 20, [&](int i) { usa(0, (i & 1 ? hBaja : hBaja2).tex); a(i & 1 ? hBaja2 : hBaja); lleno(); });
        mide("copia a 960x544", 10, [&](int i) { usa(0, hBaja2.tex); a(i & 1 ? hAlta : g); lleno(); });
        mide("pantalla limpia", 4, [&](int) { pant(); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_FALSE); });
        mide("pantalla copia", 4, [&](int) { usa(0, hBaja2.tex); pant(); lleno(); vglSwapBuffers(GL_FALSE); });
        mide("pantalla copia limpiando", 4, [&](int) { usa(0, hBaja2.tex); pant(); glClear(GL_COLOR_BUFFER_BIT); lleno(); vglSwapBuffers(GL_FALSE); });
        mide("pantalla copia sin entregar", 4, [&](int) { usa(0, hBaja2.tex); a(mini); lleno(); pant(); lleno(); });
        mide("10 capas en 480x270", 10, [&](int) { usa(0, hBaja2.tex); a(hBaja); for (int j = 0; j < 10; j++) lleno(); });
        glEnable(GL_BLEND); mide("10 capas mezcladas en 480x270", 10, [&](int) { usa(0, hBaja2.tex); a(hBaja); for (int j = 0; j < 10; j++) lleno(); }); glDisable(GL_BLEND);
    }
    glDeleteFramebuffers(1, &g.fbo); glDeleteTextures(1, &g.tex);
}
// Fotos de prueba: fotos.txt trae los cuadros; cada uno se guarda como foto_<cuadro>.bmp junto a el.
void pintaFoto(int cuadro) {
    static std::vector<int> v; static bool leido = false;
    if (!leido) { leido = true; if (FILE *f = abrePrueba("fotos.txt")) { int n; while (fscanf(f, "%d", &n) == 1) v.push_back(n); fclose(f); } }
    if (std::find(v.begin(), v.end(), cuadro) == v.end()) return;
    std::vector<uint8_t> b(kAncho * kAlto * 4), o(kAncho * kAlto * 3 + 54);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glReadPixels(0, 0, kAncho, kAlto, GL_RGBA, GL_UNSIGNED_BYTE, b.data());
    auto p32 = [&](int i, uint32_t x) { for (int j = 0; j < 4; j++) o[i + j] = x >> 8 * j; };
    o[0] = 'B'; o[1] = 'M'; p32(2, (uint32_t)o.size()); p32(10, 54); p32(14, 40); p32(18, kAncho); p32(22, kAlto); o[26] = 1; o[28] = 24;
    for (size_t i = 0; i < (size_t)kAncho * kAlto; i++) { o[54 + i * 3] = b[i * 4 + 2]; o[55 + i * 3] = b[i * 4 + 1]; o[56 + i * 3] = b[i * 4]; }
    char n[80]; snprintf(n, sizeof n, "ux0:data/shogunshowdown/foto_%d.bmp", cuadro);
    if (FILE *f = fopen(n, "wb")) { fwrite(o.data(), 1, o.size(), f); fclose(f); anota("foto del cuadro %d", cuadro); }
}
EstadoPinta pintaEstado() { EstadoPinta r = est; r.texturas = (int)gl.size(); est.tandas = est.puntos = 0; return r; }
