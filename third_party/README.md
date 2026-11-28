# Dependências de terceiros

Os pacotes não vão no repositório. `scripts/fetch_deps.ps1` baixa todos de novo, de fontes oficiais.

| Pacote | Versão | Fonte | Uso |
|---|---|---|---|
| SDL2 (VC) | 2.32.10 | github.com/libsdl-org/SDL/releases | vídeo, controle e áudio no Windows; cabeçalhos para a compilação cruzada |
| SDL2_image (VC) | 2.8.12 | github.com/libsdl-org/SDL_image/releases | carregar PNG |
| SDL2_mixer (VC) | 2.8.2 | github.com/libsdl-org/SDL_mixer/releases | efeitos e música |
| ENet | 1.3.18 | github.com/lsalzman/enet (tag v1.3.18) | rede UDP confiável e não confiável; compilada junto do jogo |
| Zig | 0.13.0 | ziglang.org/download | compilador cruzado para aarch64 e x86_64 Linux (glibc 2.28) |

No R36S e no Linux, o executável usa as bibliotecas SDL2 do sistema: `libSDL2-2.0.so.0`, `libSDL2_image-2.0.so.0` e `libSDL2_mixer-2.0.so.0`.
