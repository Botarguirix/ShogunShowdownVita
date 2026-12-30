#include "audio/audio.h"
#include "audio/cuentas.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <vector>
#include <vorbis/codec.h>

namespace audio {
constexpr int kSalida = 44100;
static std::string carpeta;
static std::map<uint32_t, std::vector<uint8_t>> cabeceras;
static std::atomic<const char *> fallo{nullptr};
const char *aviso() { return fallo.exchange(nullptr); }
static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

bool abre(const std::string &c, const std::string &cab) {
    carpeta = c;
    FILE *f = fopen((cab + "/cabeceras.bin").c_str(), "rb");
    if (!f) return false;
    uint8_t h[8];
    while (fread(h, 1, 8, f) == 8 && u32(h + 4) < 65536) { std::vector<uint8_t> v(u32(h + 4)); if (fread(v.data(), 1, v.size(), f) != v.size()) break; cabeceras[u32(h)] = std::move(v); }
    fclose(f);
    return !cabeceras.empty();
}

// Los libros de codigos se comparten entre voces: prepararlos es lo caro.
static vorbis_info *infoDe(uint32_t crc, int canales, int hz) {
    static std::map<std::array<int64_t, 3>, vorbis_info> m;
    auto [it, nuevo] = m.try_emplace({(int64_t)crc, canales, hz});
    vorbis_info *vi = &it->second;
    if (!nuevo) return vi->rate ? vi : nullptr;
    vorbis_info_init(vi);
    auto s = cabeceras.find(crc);
    if (s == cabeceras.end()) return nullptr;
    vorbis_comment vc; vorbis_comment_init(&vc);
    uint8_t id[30] = {1, 'v', 'o', 'r', 'b', 'i', 's', 0, 0, 0, 0, (uint8_t)canales, (uint8_t)hz, (uint8_t)(hz >> 8), (uint8_t)(hz >> 16)};
    id[28] = 0xb8; id[29] = 1;  // bloques de 256 y 2048, los que usa FMOD
    uint8_t co[16] = {3, 'v', 'o', 'r', 'b', 'i', 's', 0, 0, 0, 0, 0, 0, 0, 0, 1};
    ogg_packet p[3] = {{id, 30, 1, 0, 0, 0}, {co, 16, 0, 0, 0, 1}, {s->second.data(), (long)s->second.size(), 0, 0, 0, 2}};
    bool ok = true;
    for (auto &q : p) ok = ok && vorbis_synthesis_headerin(vi, &vc, &q) == 0;
    vorbis_comment_clear(&vc);
    if (!ok) { vorbis_info_clear(vi); vi->rate = 0; return nullptr; }
    return vi;
}

// Efectos cortos ya descodificados: al sonar solo hay que sumarlos. Los pide la mezcla y los hace el ayudante: con cerrojo.
using Hecho = std::vector<int16_t>;
using Clave = std::pair<std::string, int64_t>;
static std::mutex cHechos; static std::map<Clave, std::shared_ptr<Hecho>> hechos; static size_t bytesHechos = 0;
constexpr size_t kMaxHecho = 700 * 1024, kMaxHechos = 24 * 1024 * 1024;
constexpr size_t kReserva = 12288;  // muestras por delante cuando hay ayudante (0,28 s): un tiron de la tarjeta no se oye
static std::atomic<bool> hayAyudante{false};
static std::shared_ptr<Hecho> buscaHecho(const Pista &p) { std::lock_guard<std::mutex> g(cHechos); auto it = hechos.find({p.archivo, (int64_t)p.desp}); return it == hechos.end() ? nullptr : it->second; }

struct Voz {
    // --- de la mezcla
    const void *fuente = nullptr; Pista pista; std::atomic<bool> bucle{false}; bool musica = false, suelta = false; float vol = 1, volF = 1; int turno = 0;
    std::shared_ptr<Hecho> hecho; double fr = 0;
    // --- compartido con el ayudante
    std::mutex m; std::vector<float> pcm; size_t q = 0; bool seco = false; std::atomic<bool> fuera{false};  // pcm: estereo ya descodificado; seco: no vendra mas
    // --- del que descodifica (el ayudante o, sin el, la propia mezcla)
    FILE *f = nullptr; bool abierta = false;
    vorbis_dsp_state ds; vorbis_block vb; bool lista = false;
    int64_t datos = 0, fin = 0, pos = 0, total = 0, hechas = 0;  // posiciones en el archivo y muestras
    std::vector<uint8_t> buf; std::shared_ptr<Hecho> graba;
    ~Voz() { if (lista) { vorbis_block_clear(&vb); vorbis_dsp_clear(&ds); } if (f) fclose(f); }
    bool usaHecho() { if (!hecho && (hecho = buscaHecho(pista))) total = (int64_t)hecho->size() / 2; return hecho != nullptr; }
    bool abre() {
        abierta = true;
        uint8_t h[80];
        f = fopen((carpeta + "/" + pista.archivo).c_str(), "rb");
        if (!f || fseek(f, (long)pista.desp, SEEK_SET) || fread(h, 1, 76, f) != 76 || memcmp(h, "FSB5", 4) || u32(h + 24) != 15) return false;
        uint64_t m = u32(h + 60) | (uint64_t)u32(h + 64) << 32;
        if (!(m & 1) || u32(h + 68) >> 25 != 11) return false;
        total = (int64_t)(m >> 34);
        vorbis_info *vi = infoDe(u32(h + 72), pista.canales, pista.hz);
        if (!vi || vorbis_synthesis_init(&ds, vi)) return false;
        vorbis_block_init(&ds, &vb); lista = true;
        datos = pista.desp + 60 + u32(h + 12) + u32(h + 16); fin = datos + u32(h + 20);
        setvbuf(f, nullptr, _IOFBF, 32768);
        if (!musica && (size_t)total * 4 <= kMaxHecho && bytesHechos + total * 4 <= kMaxHechos) { graba = std::make_shared<Hecho>(); graba->reserve((size_t)total * 2); }
        return vuelve();
    }
    bool vuelve() { hechas = 0; pos = datos; return !fseek(f, (long)datos, SEEK_SET); }
    bool paquete(ogg_packet &k) {
        uint8_t l[2];
        if (pos + 2 > fin || fread(l, 1, 2, f) != 2) return false;
        size_t n = l[0] | l[1] << 8;
        if (!n) return false;
        buf.resize(n);
        if (fread(buf.data(), 1, n, f) != n) return false;
        pos += 2 + n;
        k = {buf.data(), (long)n, 0, 0, -1, 3};
        return true;
    }
    bool trozo(bool guarda) {  // descodifica al menos una muestra mas; falso si se acabo
        for (int vueltas = 0;;) {
            ogg_packet k;
            if (hechas >= total || !paquete(k)) {
                if (graba) { if (hechas >= total && total) { std::lock_guard<std::mutex> g(cHechos); if (hechos.emplace(Clave(pista.archivo, (int64_t)pista.desp), graba).second) bytesHechos += graba->size() * 2; } graba.reset(); }
                if (!bucle || ++vueltas > 1) return false;
                vorbis_synthesis_restart(&ds);
                if (!vuelve()) return false;
                continue;
            }
            if (vorbis_synthesis(&vb, &k) == 0) vorbis_synthesis_blockin(&ds, &vb);
            float **c; int n; bool hay = false;
            while ((n = vorbis_synthesis_pcmout(&ds, &c)) > 0) {
                const int u = (int)std::min<int64_t>(n, total - hechas);
                const float *a = c[0], *b = c[pista.canales > 1 ? 1 : 0];
                if (graba) { const size_t o = graba->size(); graba->resize(o + u * 2); int16_t *d = graba->data() + o; for (int i = 0; i < u; i++) { d[i * 2] = (int16_t)std::lrintf(std::clamp(a[i], -2.f, 2.f) * 16000.f); d[i * 2 + 1] = (int16_t)std::lrintf(std::clamp(b[i], -2.f, 2.f) * 16000.f); } }
                if (guarda) {
                    std::lock_guard<std::mutex> g(m);
                    if (q > 4096) { pcm.erase(pcm.begin(), pcm.begin() + q * 2); q = 0; }
                    const size_t o = pcm.size(); pcm.resize(o + u * 2); float *d = pcm.data() + o;
                    for (int i = 0; i < u; i++) { d[i * 2] = a[i]; d[i * 2 + 1] = b[i]; }
                }
                hechas += u; hay = hay || u > 0; vorbis_synthesis_read(&ds, n);
            }
            if (hay) return true;
        }
    }
    // Suma n muestras en d. Falso cuando ya no queda nada.
    bool suma(float *d, float k, int n) {
        const double paso = (double)pista.hz / kSalida;
        if (hecho && paso == 1) {
            for (int j = 0; j < n;) {
                if (hechas >= total) { if (!bucle || !total) return false; hechas = 0; }
                const int u = (int)std::min<int64_t>(n - j, total - hechas); sumaEfecto(d + j * 2, hecho->data() + hechas * 2, k * (1 / 16000.f), u * 2); hechas += u; j += u;
            }
            return true;
        }
        std::unique_lock<std::mutex> g(m);
        for (int j = 0; j < n;) {
            const size_t hay = pcm.size() / 2 - q;
            if (hay < (paso == 1 ? 1u : 2u)) {
                if (hecho) {
                    if (hechas >= total) { if (!bucle || !total) return false; hechas = 0; }
                    const int u = (int)std::min<int64_t>(1024, total - hechas); const int16_t *a = hecho->data() + hechas * 2;
                    if (q > 4096) { pcm.erase(pcm.begin(), pcm.begin() + q * 2); q = 0; }
                    const size_t o = pcm.size(); pcm.resize(o + u * 2); for (int i = 0; i < u * 2; i++) pcm[o + i] = a[i] * (1 / 16000.f);
                    hechas += u; continue;
                }
                if (seco) return false;
                if (hayAyudante) { if (abierta && hechas) tarde++; return true; }  // aun no esta listo: este trozo queda en silencio
                g.unlock(); const bool mas = trozo(true); g.lock(); if (!mas) seco = true;
                continue;
            }
            const float *s = &pcm[q * 2];
            if (paso == 1) { const int u = (int)std::min<size_t>(hay, n - j); sumaVoz(d + j * 2, s, k, u * 2); q += u; j += u; }
            else {
                const float a = (float)fr; d[j * 2] += (s[0] + (s[2] - s[0]) * a) * k; d[j * 2 + 1] += (s[1] + (s[3] - s[1]) * a) * k;
                fr += paso; int e = (int)fr; fr -= e; q += e; j++;
                if (q * 2 > pcm.size()) q = pcm.size() / 2;
            }
        }
        return true;
    }
    static std::atomic<int> tarde;
};
std::atomic<int> Voz::tarde{0};
int tardes() { return Voz::tarde.exchange(0); }
using PVoz = std::shared_ptr<Voz>;
static std::mutex cVoces; static std::vector<PVoz> encargos;  // las que el ayudante tiene que ir llenando
static std::vector<Pista> porHacer;
// Cerrar un sonido (archivo y descodificador) puede esperar a la tarjeta: con ayudante, los acabados los cierra el, no la mezcla.
static std::vector<PVoz> muertas;
uint64_t (*reloj)() = nullptr;
bool liberaEnMezcla = false;
struct Pico { unsigned total = 0, ordenes = 0, voces = 0, cierra = 0, resto = 0; int nOrdenes = 0, nVoces = 0, nCierra = 0; };
static Pico pico; static std::mutex cPico;
const char *picos() {
    static char b[200]; Pico p; { std::lock_guard<std::mutex> g(cPico); p = pico; pico = Pico(); }
    if (p.total < 1400) return nullptr;
    snprintf(b, sizeof b, "vuelta de %u us: ordenes %u (%d), voces %u (%d), cerrar %u (%d), filtro y salida %u", p.total, p.ordenes, p.nOrdenes, p.voces, p.nVoces, p.cierra, p.nCierra, p.resto);
    return b;
}
struct Orden { enum { Toca, Una, Para, Vol, Bucle } que; const void *fuente; Pista p; float v; bool bucle, musica; int turno; };
static std::mutex cerrojo;
static std::vector<Orden> ordenes;
struct Estado { int pedido = 0, acabado = 0; float vol = 1; };
static std::map<const void *, Estado> estados;
static float gdB[3] = {0, 0, 0}, corteFin = 22000, cortePaso = 0;

static void pon(Orden o) { std::lock_guard<std::mutex> g(cerrojo); if (o.que == Orden::Toca) o.turno = ++estados[o.fuente].pedido; if (o.que == Orden::Para) estados[o.fuente].acabado = estados[o.fuente].pedido; ordenes.push_back(std::move(o)); }
void toca(const void *f, const Pista &p, bool b, bool m) { pon({Orden::Toca, f, p, 0, b, m, 0}); }
void unaVez(const void *f, const Pista &p, float v, bool m) { pon({Orden::Una, f, p, v, false, m, 0}); }
void para(const void *f) { pon({Orden::Para, f, {}, 0, false, false, 0}); }
void volumen(const void *f, float v) { std::lock_guard<std::mutex> g(cerrojo); estados[f].vol = v; }
void bucle(const void *f, bool b) { pon({Orden::Bucle, f, {}, 0, b, false, 0}); }
bool sonando(const void *f) { std::lock_guard<std::mutex> g(cerrojo); auto i = estados.find(f); return i != estados.end() && i->second.pedido > i->second.acabado; }
void grupo(int c, float d) { std::lock_guard<std::mutex> g(cerrojo); gdB[c] = d; }
static std::atomic<int> corteN{0};
void corte(float hz, float s) { std::lock_guard<std::mutex> g(cerrojo); corteFin = hz; cortePaso = s; corteN++; }

// Un paso del ayudante: llena la voz mas necesitada o, si todas van sobradas, prepara un efecto que aun no ha sonado.
static PVoz previa;
bool ayuda() {
    hayAyudante = true;
    { static std::vector<PVoz> fin; { std::lock_guard<std::mutex> g(cVoces); fin.swap(muertas); } fin.clear(); }  // se cierran aqui, sin cerrojo
    PVoz v; size_t peor = kReserva;
    {
        std::lock_guard<std::mutex> g(cVoces);
        for (size_t i = 0; i < encargos.size();) {
            PVoz &e = encargos[i]; size_t hay; bool seco;
            { std::lock_guard<std::mutex> h(e->m); hay = e->pcm.size() / 2 - e->q; seco = e->seco; }
            if (e->fuera || seco) { encargos.erase(encargos.begin() + i); continue; }  // si era la ultima referencia, se libera aqui y no en la mezcla
            if (hay < peor) { peor = hay; v = e; }
            i++;
        }
    }
    if (v) {
        bool mas = true;
        if (!v->abierta && !v->abre()) { fallo = "no se pudo abrir un sonido"; mas = false; }
        if (mas) mas = v->trozo(true);
        if (!mas) { std::lock_guard<std::mutex> g(v->m); v->seco = true; }
        return true;
    }
    if (!previa) {
        Pista p;
        { std::lock_guard<std::mutex> g(cVoces); if (porHacer.empty()) return false; p = porHacer.back(); porHacer.pop_back(); }
        if (buscaHecho(p)) return true;
        previa = std::make_shared<Voz>(); previa->pista = p;
        if (!previa->abre() || !previa->graba) previa.reset();
        return true;
    }
    if (!previa->trozo(false)) previa.reset();
    return true;
}
void prepara(std::vector<Pista> v) {  // de los que ocupan menos a los que mas; se sacan por detras
    static std::set<Clave> vistos;
    v.erase(std::remove_if(v.begin(), v.end(), [](const Pista &p) { return !vistos.insert(Clave(p.archivo, p.desp)).second; }), v.end());
    if (v.empty()) return;
    std::sort(v.begin(), v.end(), [](const Pista &a, const Pista &b) { return a.tam > b.tam; });
    std::lock_guard<std::mutex> g(cVoces); porHacer.insert(porHacer.begin(), v.begin(), v.end());
}

void mezcla(int16_t *sal, int n) {
    static std::vector<PVoz> voces;
    static std::vector<float> mz, mu; static std::vector<Orden> o;
    static float fc = 22000, fcPaso = 0; static int corteV = 0;
    float g[3]; float meta, dur; int cn; o.clear();
    Pico yo; const uint64_t t0 = reloj ? reloj() : 0;
    {
        std::lock_guard<std::mutex> l(cerrojo);
        o.swap(ordenes);
        for (int i = 0; i < 3; i++) g[i] = gdB[i] <= -80 ? 0 : std::pow(10.f, gdB[i] / 20);
        meta = corteFin; dur = cortePaso; cn = corteN;
    }
    // Quita una voz de la lista; si hay ayudante, la ultima referencia se la queda el.
    auto saca = [&](size_t i) {
        const uint64_t a = reloj ? reloj() : 0;
        if (hayAyudante && !liberaEnMezcla) { std::lock_guard<std::mutex> l(cVoces); muertas.push_back(std::move(voces[i])); }
        voces.erase(voces.begin() + i);
        if (reloj) { yo.cierra += (unsigned)(reloj() - a); yo.nCierra++; }
    };
    auto acaba = [&](Voz *v) { v->fuera = true; if (v->turno) { std::lock_guard<std::mutex> l(cerrojo); Estado &e = estados[v->fuente]; e.acabado = std::max(e.acabado, v->turno); } };
    auto quita = [&](const void *f) { for (size_t i = 0; i < voces.size();) if (!voces[i]->suelta && voces[i]->fuente == f) { voces[i]->fuera = true; saca(i); } else i++; };
    for (Orden &x : o) {
        if (x.que == Orden::Bucle) { for (auto &v : voces) if (!v->suelta && v->fuente == x.fuente) v->bucle = x.bucle; continue; }
        if (x.que == Orden::Para || x.que == Orden::Toca) quita(x.fuente);
        if (x.que == Orden::Para) continue;
        auto v = std::make_shared<Voz>();
        v->fuente = x.fuente; v->pista = x.p; v->bucle = x.bucle; v->musica = x.musica; v->suelta = x.que == Orden::Una; v->vol = v->suelta ? x.v : 1;
        if (!v->suelta) v->turno = x.turno;
        if (!v->usaHecho()) {
            if (hayAyudante) { std::lock_guard<std::mutex> l(cVoces); encargos.push_back(v); }
            else if (!v->abre()) { fallo = "no se pudo abrir un sonido"; acaba(v.get()); continue; }
        }
        if (voces.size() >= 24) for (size_t i = 0; i < voces.size(); i++) if (voces[i]->suelta) { voces[i]->fuera = true; saca(i); break; }
        voces.push_back(std::move(v));
    }
    const uint64_t t1 = reloj ? reloj() : 0; yo.nOrdenes = (int)o.size();
    { std::lock_guard<std::mutex> l(cerrojo); for (auto &v : voces) { auto e = estados.find(v->fuente); v->volF = e == estados.end() ? 0 : e->second.vol; } }
    mz.assign(n * 2, 0.f); mu.assign(n * 2, 0.f);
    for (size_t i = 0; i < voces.size();) {
        Voz &v = *voces[i];
        if (v.suma(v.musica ? mu.data() : mz.data(), v.vol * v.volF * g[0] * g[v.musica ? 1 : 2], n)) i++; else { acaba(&v); saca(i); }
    }
    const uint64_t t2 = reloj ? reloj() : 0; yo.nVoces = (int)voces.size();
    if (cn != corteV) { corteV = cn; fcPaso = dur > 0 ? (meta - fc) / (dur * kSalida) * n : 0; if (dur <= 0) fc = meta; }
    if (fc != meta) { fc += fcPaso; if ((fcPaso > 0) == (fc > meta) || fcPaso == 0) fc = meta; }
    if (fc < 21000) {  // paso bajo de segundo orden, resonancia 1
        static float z[2][2];
        float w = 2 * 3.14159265f * fc / kSalida, al = std::sin(w) / 2 * 1.41421356f, c = std::cos(w), a0 = 1 + al;
        float b1 = (1 - c) / a0, b0 = b1 / 2, a1 = -2 * c / a0, a2 = (1 - al) / a0;
        for (int i = 0; i < n * 2; i++) { float *s = z[i & 1], x = mu[i], y = b0 * x + s[0]; s[0] = b1 * x - a1 * y + s[1]; s[1] = b0 * x - a2 * y; mu[i] = y; }
    }
    aSalida(sal, mz.data(), mu.data(), n * 2);
    if (reloj) {
        const uint64_t t3 = reloj(); yo.total = (unsigned)(t3 - t0); yo.ordenes = (unsigned)(t1 - t0); yo.voces = (unsigned)(t2 - t1); yo.resto = (unsigned)(t3 - t2);
        std::lock_guard<std::mutex> l(cPico); if (yo.total > pico.total) pico = yo;
    }
}
}
