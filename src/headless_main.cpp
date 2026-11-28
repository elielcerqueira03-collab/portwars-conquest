// Executavel sem video (testes de rede com varias instancias, partidas de IA, medicoes)
#include <cstdio>

#include "headless.h"

int main(int argc, char** argv) {
    int r = runHeadless(argc, argv);
    if (r < 0) {
        std::printf("uso: portwars_headless --headless-local|--headless-host|--headless-client|--online HOST[:PORTA] [opcoes]\n"
                    "  --mode castle|duel|ffa|coop  --map vale|floresta|ruinas  --difficulty easy|normal|hard\n"
                    "  --port N --disc-port N --wait N --time-limit MIN --max-seconds S --seed N\n"
                    "  --connect IP[:PORTA] | --discover  --name NOME --token N --quit-after S --result arquivo.json\n"
                    "  --online HOST[:PORTA] lista salas (role=online_list); --create-room NOME | --join-room NOME\n"
                    "  --owner-start (dono online inicia a partida quando todos estao prontos)\n");
        return 1;
    }
    return r;
}
