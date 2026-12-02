// Relatorio de falha: se o jogo fechar sozinho, grava <gravacao>/crash.txt com o que estava acontecendo.
// Nada de nome do jogador, IP ou pastas: so versao, sistema, codigo do erro, enderecos dentro do programa e ultimos passos.
#pragma once
#include <string>

void crashInit(const std::string& saveDir, const char* version, const char* platform);
void crashNote(const char* text);                       // ultimo passo (tela aberta, modo e mapa)
std::string crashRead(const std::string& saveDir);      // relatorio da ultima falha ("" = nenhum)
void crashArchive(const std::string& saveDir);          // guarda o relatorio ja copiado em crash_old.txt
