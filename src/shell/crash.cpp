// If the game stops by a fault: a report beside the settings, crash-<date>-<time>.txt, with where it was. Nothing is sent anywhere and no folder names are in it.
// tools/crash_lookup.sh REPORT PROGRAM names the places, with the program that still has its symbols. ATLANTIS_CRASH=N makes a fault at refresh N, for testing.
#include "shell.h"
#include "version.h"
#include <cstdio>
#include <cstdlib>
#include <exception>
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace atl { void describe_picture(char* to, size_t bytes); }
namespace shell {
namespace {
char folder[1024];
void place(std::FILE* f, const char* what, DWORD64 at) {        // as program+offset, which does not change from start to start
    HMODULE m = nullptr; char name[MAX_PATH] = "?"; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(at), &m); if (m) GetModuleFileNameA(m, name, MAX_PATH);
    const char* s = name; for (const char* p = name; *p; ++p) if (*p == '\\') s = p + 1;
    std::fprintf(f, "%s %s+0x%llx\n", what, s, static_cast<unsigned long long>(at - DWORD64(m)));
}
void report(const char* what, unsigned long code, DWORD64 at, CONTEXT c) {
    static volatile LONG once = 0; if (InterlockedExchange(&once, 1)) return;
    SYSTEMTIME t; GetLocalTime(&t); char name[80], file[1200]; std::snprintf(name, sizeof name, "crash-%04d%02d%02d-%02d%02d%02d.txt", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond); std::snprintf(file, sizeof file, "%s\\%s", folder, name);
    if (std::FILE* f = std::fopen(file, "w")) {
#ifdef ATLANTIS_EU
        const char* const region = "Europe"; constexpr uint32_t Block = 0x80096769;
#else
        const char* const region = "USA"; constexpr uint32_t Block = 0x800963e4;
#endif
        char picture[300] = ""; atl::describe_picture(picture, sizeof picture);
        std::fprintf(f, "Atlantis: ReSurfaced %s, %s\n%s 0x%08lx\ncode block %d\n%s\n", ATLANTIS_VERSION, region, what, code, int(read<int8_t>(Block)), picture);
        place(f, "at", at);
        for (int i = 0; i < 40 && c.Rip; ++i) {
            place(f, "from", c.Rip); DWORD64 base; PRUNTIME_FUNCTION e = RtlLookupFunctionEntry(c.Rip, &base, nullptr);
            if (e) { void* data; DWORD64 frame; RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, e, &c, &data, &frame, nullptr); }
            else { MEMORY_BASIC_INFORMATION m; if (!VirtualQuery(reinterpret_cast<void*>(c.Rsp), &m, sizeof m) || m.State != MEM_COMMIT) break; c.Rip = *reinterpret_cast<DWORD64*>(c.Rsp); c.Rsp += 8; }
        }
        std::fclose(f);
    }
    std::fprintf(stderr, "[crash] %s 0x%08lx, see %s\n", what, code, name); std::fflush(stderr);
    if (!options.hidden) { char say[400]; std::snprintf(say, sizeof say, "The game stopped because of a fault.\n\nA report was written: %s\nin %%APPDATA%%\\Atlantis. Nothing is sent anywhere; please attach it, and log.txt, if you report this.", name); MessageBoxA(nullptr, say, "Atlantis: ReSurfaced", MB_ICONERROR | MB_SETFOREGROUND); }
}
LONG WINAPI fault(EXCEPTION_POINTERS* p) { report("fault", p->ExceptionRecord->ExceptionCode, DWORD64(p->ExceptionRecord->ExceptionAddress), *p->ContextRecord); TerminateProcess(GetCurrentProcess(), 3); return EXCEPTION_EXECUTE_HANDLER; }
[[noreturn]] void ended() { CONTEXT c; RtlCaptureContext(&c); report("ended by the program", 0, c.Rip, c); TerminateProcess(GetCurrentProcess(), 3); std::abort(); }
}
void watch_for_faults() {
    std::snprintf(folder, sizeof folder, "%s", options.data.c_str()); ULONG spare = 65536; SetThreadStackGuarantee(&spare); SetUnhandledExceptionFilter(fault); std::set_terminate(ended);
}
void test_fault() {
    static const int when = [] { const char* e = std::getenv("ATLANTIS_CRASH"); return e ? std::atoi(e) : 0; }(); static int n = 0; if (when && ++n == when) *reinterpret_cast<volatile int*>(8) = 1;
}
}
