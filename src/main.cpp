// PortWars: Conquest - ponto de entrada
#include <SDL.h>

#include "app.h"
#include "headless.h"

int main(int argc, char** argv) {
    int r = runHeadless(argc, argv);   // modos sem video para testes automatizados
    if (r >= 0) return r;
    App app;
    return app.run(argc, argv);
}
