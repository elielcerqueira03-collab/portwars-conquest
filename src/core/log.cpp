#include "log.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <mutex>

static FILE* gLogFile = nullptr;
static std::mutex gLogMutex;

void logInit(const std::string& filePath) {
    if (!filePath.empty()) gLogFile = std::fopen(filePath.c_str(), "w");
}
void logShutdown() {
    if (gLogFile) std::fclose(gLogFile);
    gLogFile = nullptr;
}

static void vlog(const char* level, const char* fmt, va_list ap) {
    char buf[1024];
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    std::lock_guard<std::mutex> lk(gLogMutex);
    std::printf("[%8.3f] %s %s\n", nowSeconds(), level, buf);
    std::fflush(stdout);
    if (gLogFile) { std::fprintf(gLogFile, "[%8.3f] %s %s\n", nowSeconds(), level, buf); std::fflush(gLogFile); }
}

void logInfo(const char* fmt, ...) { va_list ap; va_start(ap, fmt); vlog("INFO", fmt, ap); va_end(ap); }
void logWarn(const char* fmt, ...) { va_list ap; va_start(ap, fmt); vlog("WARN", fmt, ap); va_end(ap); }
void logError(const char* fmt, ...) { va_list ap; va_start(ap, fmt); vlog("ERRO", fmt, ap); va_end(ap); }

double nowSeconds() {
    using namespace std::chrono;
    static const auto t0 = steady_clock::now();
    return duration<double>(steady_clock::now() - t0).count();
}
