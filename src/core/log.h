// PortWars: Conquest - log simples em stdout/arquivo
#pragma once
#include <string>

void logInit(const std::string& filePath);
void logShutdown();
void logInfo(const char* fmt, ...);
void logWarn(const char* fmt, ...);
void logError(const char* fmt, ...);
double nowSeconds();  // relogio monotono em segundos
