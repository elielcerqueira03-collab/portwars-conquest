// PortWars: Conquest - localizacao de dados (somente leitura) e pasta gravavel
#pragma once
#include <string>

struct Paths {
    std::string base;   // pasta com assets/ e data/
    std::string save;   // pasta gravavel (config, estatisticas)
};

// Resolve as pastas. Ordem: argumento --data, variavel PORTWARS_DATA, pasta do
// executavel, pasta atual. Pasta gravavel: --save, PORTWARS_SAVE, ou pasta do usuario.
Paths resolvePaths(const std::string& dataArg, const std::string& saveArg);
bool fileExists(const std::string& path);
bool makeDirs(const std::string& path);
std::string joinPath(const std::string& a, const std::string& b);
std::string executableDir();
