// PERFIL=archivo: mira cada milisegundo por donde va el programa y lo apunta. Se resume con tools/perfil.py.
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <map>
#include <vector>
extern "C" char __ImageBase;
static std::vector<std::vector<unsigned long long>> muestras;
static DWORD WINAPI mira(void *h) {
    static CONTEXT c; char *b = &__ImageBase;
    for (;;) {
        Sleep(1);
        if (SuspendThread(h) == (DWORD)-1) continue;
        c.ContextFlags = CONTEXT_FULL; std::vector<unsigned long long> v;
        unsigned long long tmp[64]; int n = 0;
        if (GetThreadContext(h, &c)) {
            for (; n < 48 && c.Rip; n++) {
                tmp[n] = c.Rip;
                DWORD64 base; auto *f = RtlLookupFunctionEntry(c.Rip, &base, nullptr);
                if (!f) { c.Rip = *(DWORD64 *)c.Rsp; c.Rsp += 8; }
                else { void *hd; DWORD64 es; RtlVirtualUnwind(0, base, c.Rip, f, &c, &hd, &es, nullptr); }
            }
        }
        ResumeThread(h);
        for (int i = 0; i < n; i++) if (tmp[i] > (DWORD64)b && tmp[i] < (DWORD64)b + 0x4000000) v.push_back(tmp[i] - (DWORD64)b + 0x140000000ull);
        muestras.push_back(v);
    }
}
static void guarda() { FILE *f = fopen(getenv("PERFIL"), "w"); if (!f) return; for (auto &v : muestras) { for (auto x : v) fprintf(f, "%llx ", x); fputs("\n", f); } fclose(f); }
void perfila() { HANDLE h; DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &h, 0, FALSE, DUPLICATE_SAME_ACCESS); atexit(guarda); CreateThread(nullptr, 0, mira, h, 0, nullptr); }
