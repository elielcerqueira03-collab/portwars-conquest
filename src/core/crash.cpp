#include "crash.h"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "json.h"
#include "paths.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#elif defined(__linux__) && defined(__GLIBC__)
#include <execinfo.h>
#define PW_BACKTRACE 1
#endif

// tudo em memoria fixa: durante a falha nao da para confiar em alocacao
static char gPath[1024], gHead[256];
static char gNotes[12][96];
static int gNoteCount = 0;
static volatile std::sig_atomic_t gBusy = 0;

static void writeHead(FILE* f, const char* what, unsigned long code) {
    std::fputs(gHead, f);
    std::fprintf(f, "erro: %s 0x%lx\n", what, code);
    std::fputs("ultimos passos:\n", f);
    int n = gNoteCount < 12 ? gNoteCount : 12;
    for (int i = 0; i < n; i++) std::fprintf(f, "  %s\n", gNotes[(gNoteCount - n + i) % 12]);
}

#ifdef _WIN32
static LONG WINAPI onCrash(EXCEPTION_POINTERS* ep) {
    if (gBusy || !gPath[0]) return EXCEPTION_CONTINUE_SEARCH;
    gBusy = 1;
    FILE* f = std::fopen(gPath, "w");
    if (f) {
        writeHead(f, "excecao", ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionCode : 0);
        char* base = reinterpret_cast<char*>(GetModuleHandleW(nullptr));
        if (ep && ep->ExceptionRecord) std::fprintf(f, "em: jogo+0x%llx\n", (unsigned long long)(reinterpret_cast<char*>(ep->ExceptionRecord->ExceptionAddress) - base));
        void* st[32];
        USHORT n = CaptureStackBackTrace(0, 32, st, nullptr);
        for (USHORT i = 0; i < n; i++) std::fprintf(f, "  jogo+0x%llx\n", (unsigned long long)(reinterpret_cast<char*>(st[i]) - base));
        std::fclose(f);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
static void onAbort(int) {
    onCrash(nullptr);
    std::_Exit(3);
}
#else
#if PW_BACKTRACE
extern "C" char __executable_start;
#endif
static void onSignal(int sig) {
    if (!gBusy && gPath[0]) {
        gBusy = 1;
        FILE* f = std::fopen(gPath, "w");
        if (f) {
            writeHead(f, "sinal", (unsigned long)sig);
#if PW_BACKTRACE
            void* st[32];
            int n = backtrace(st, 32);
            for (int i = 0; i < n; i++) std::fprintf(f, "  jogo+0x%llx\n", (unsigned long long)(reinterpret_cast<char*>(st[i]) - &__executable_start));
#endif
            std::fclose(f);
        }
    }
    std::signal(sig, SIG_DFL);
    std::raise(sig);
}
#endif

void crashInit(const std::string& saveDir, const char* version, const char* platform) {
    std::snprintf(gPath, sizeof gPath, "%s", joinPath(saveDir, "crash.txt").c_str());
    std::snprintf(gHead, sizeof gHead, "PortWars: Conquest %s\nsistema: %s\n", version, platform);
#ifdef _WIN32
    SetUnhandledExceptionFilter(onCrash);
    std::signal(SIGABRT, onAbort);
#elif !defined(__SWITCH__)
    for (int s : {SIGSEGV, SIGABRT, SIGFPE, SIGILL, SIGBUS}) std::signal(s, onSignal);
#endif
}

void crashNote(const char* text) {
    std::snprintf(gNotes[gNoteCount % 12], sizeof gNotes[0], "%s", text);
    gNoteCount++;
}

std::string crashRead(const std::string& saveDir) {
    std::string t;
    if (!readTextFile(joinPath(saveDir, "crash.txt"), t)) return "";
    return t.substr(0, 4000);
}

void crashArchive(const std::string& saveDir) {
    std::string a = joinPath(saveDir, "crash.txt"), b = joinPath(saveDir, "crash_old.txt");
    std::remove(b.c_str());
    std::rename(a.c_str(), b.c_str());
}
