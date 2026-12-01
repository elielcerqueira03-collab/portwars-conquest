// PortWars: Conquest - ponto de entrada
#include <SDL.h>

#include "app.h"
#include "headless.h"

#ifdef __SWITCH__
#include <switch.h>
#endif

int main(int argc, char** argv) {
#ifdef __SWITCH__
    // Switch: dados ficam no romfs do .nro; a rede (ENet) precisa do servico de sockets
    romfsInit();
    socketInitializeDefault();
    App app;
    int rc = app.run(argc, argv);
    socketExit();
    romfsExit();
    return rc;
#else
    int r = runHeadless(argc, argv);   // modos sem video para testes automatizados
    if (r >= 0) return r;
    App app;
    return app.run(argc, argv);
#endif
}
