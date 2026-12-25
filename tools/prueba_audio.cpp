// Comprueba tambien que al repetirse (ya guardado en memoria) suena igual y cuanto tarda.
// Descodifica enteros todos los sonidos de un .resource y cuenta los que fallan. Uso: prueba_audio <_Data> <carpeta de cabeceras>
#include "audio/audio.h"
#include <cstdio>
#include <cstring>
#include <vector>
#include <cmath>
#include <chrono>
#include <algorithm>
int main(int, char **v) {
    if (!audio::abre(v[1], v[2])) return puts("sin cabeceras"), 1;
    FILE *f = fopen((std::string(v[1]) + "/sharedassets0.resource").c_str(), "rb"); std::vector<unsigned char> b(80 << 20); b.resize(fread(b.data(), 1, b.size(), f)); fclose(f);
    int n = 0, mal = 0; double seg = 0; int peor = 0; double ms[2] = {};
    for (size_t p = 0; p + 76 < b.size();) {
        if (memcmp(&b[p], "FSB5", 4)) { p += 16; continue; }
        unsigned h[8]; memcpy(h, &b[p], 32); unsigned long long m; memcpy(&m, &b[p + 60], 8);
        static const int hz[] = {0, 8000, 11000, 11025, 16000, 22050, 24000, 32000, 44100, 48000};
        audio::Pista q{"sharedassets0.resource", (long long)p, 0, hz[m >> 1 & 15], (int)(m >> 5 & 3) + 1};
        long long total = (m >> 34) * 44100 / q.hz, hechas = 0; short s[2048]; double e = 0;
        std::vector<short> oido[2];
        for (int k = 0; k < 2; k++) {
            auto t0 = std::chrono::steady_clock::now(); hechas = 0; audio::toca(&n, q, false, false);
            while ((hechas == 0 || audio::sonando(&n)) && hechas < total + 9000) { audio::mezcla(s, 1024); hechas += 1024; oido[k].insert(oido[k].end(), s, s + 2048); }
            ms[k] += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        }
        for (short x : oido[0]) e += x * x;
        for (size_t i = 0; i < oido[0].size() && i < oido[1].size(); i++) peor = std::max(peor, std::abs(oido[0][i] - oido[1][i]));
        if (oido[0].size() != oido[1].size()) { mal++; printf("MAL: dura distinto al repetirse en %zu\n", p); }
        const char *a = audio::aviso(); bool ok = !a && std::llabs(hechas - total) <= 1100 && e > 0;
        if (!ok) { mal++; printf("MAL en %zu: %lld de %lld %s\n", p, hechas, total, a ? a : ""); }
        n++; seg += hechas / 44100.; p += 60 + h[3] + h[4] + h[5];
    }
    printf("%d sonidos, %.1f min, %d mal; al repetir, diferencia maxima %d de 32767; %.0f ms la primera vez, %.0f la segunda\n", n, seg / 60, mal, peor, ms[0], ms[1]);
}
