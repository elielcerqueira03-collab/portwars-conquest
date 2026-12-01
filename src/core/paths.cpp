#include "paths.h"

#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

bool fileExists(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0;
}

std::string joinPath(const std::string& a, const std::string& b) {
    if (a.empty()) return b;
    char last = a.back();
    if (last == '/' || last == '\\') return a + b;
    return a + "/" + b;
}

bool makeDirs(const std::string& path) {
    std::string cur;
    for (size_t i = 0; i < path.size(); i++) {
        char c = path[i];
        cur += c;
        if ((c == '/' || c == '\\') && cur.size() > 1 && !(cur.size() == 3 && cur[1] == ':')) {
#ifdef _WIN32
            _mkdir(cur.c_str());
#else
            mkdir(cur.c_str(), 0755);
#endif
        }
    }
#ifdef _WIN32
    _mkdir(path.c_str());
#else
    mkdir(path.c_str(), 0755);
#endif
    return fileExists(path);
}

std::string executableDir() {
#if defined(__SWITCH__)
    std::string s = "romfs:/portwarsconquest";   // dados embutidos no .nro (diretorio = "romfs:")
#elif defined(_WIN32)
    char buf[MAX_PATH];
    DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    std::string s(buf, n);
#else
    char buf[4096];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
    std::string s = n > 0 ? std::string(buf, size_t(n)) : std::string(".");
#endif
    size_t k = s.find_last_of("/\\");
    return k == std::string::npos ? std::string(".") : s.substr(0, k);
}

static std::string envOr(const char* name) {
    const char* v = std::getenv(name);
    return v ? std::string(v) : std::string();
}

Paths resolvePaths(const std::string& dataArg, const std::string& saveArg) {
    Paths p;
    std::string candidates[] = {dataArg, envOr("PORTWARS_DATA"),
#ifdef __SWITCH__
                                "romfs:/",
#endif
                                executableDir(), joinPath(executableDir(), ".."),
                                joinPath(executableDir(), "../.."), "."};
    for (auto& c : candidates) {
        if (!c.empty() && fileExists(joinPath(c, "data/balance.json"))) { p.base = c; break; }
    }
    if (p.base.empty()) p.base = ".";

    p.save = saveArg;
    if (p.save.empty()) p.save = envOr("PORTWARS_SAVE");
    if (p.save.empty()) {
#if defined(__SWITCH__)
        p.save = "sdmc:/switch/PortWarsConquest";
#elif defined(_WIN32)
        std::string app = envOr("APPDATA");
        p.save = app.empty() ? joinPath(p.base, "save") : joinPath(app, "PortWarsConquest");
#else
        std::string xdg = envOr("XDG_DATA_HOME");
        std::string home = envOr("HOME");
        if (!xdg.empty()) p.save = joinPath(xdg, "portwarsconquest");
        else if (!home.empty()) p.save = joinPath(home, ".local/share/portwarsconquest");
        else p.save = joinPath(p.base, "save");
#endif
    }
    makeDirs(p.save);
    return p;
}
