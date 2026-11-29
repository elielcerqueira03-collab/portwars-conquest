# Tarefa B - Resultado (game feel, VFX de movimento e atmosfera)

## O que foi feito

- **Sistema de decalques FX2** em `src/rendering/fx_effects.*`, com pool fixo de 80 elementos e 6 tipos (`ring`, `beam`, `soul`, `line`, `glow`, `star`) desenhados com mistura aditiva e sem alocação por quadro.
- **Carregador próprio de texturas** em `src/rendering/fx_assets.*`: `IMG_Load` + `SDL_CreateTextureFromSurface(g.r(), ...)`, carregado uma única vez de forma preguiçosa no `WorldRenderer::draw`.
- **Arte das texturas** em `tools/art/fx2_art.py`: gera `fx2_effects.png` (512x128, 12 quadros de anel, feixe, alma, linha, estrela, névoa e ícones), `fx2_grade.png` (8x240) e `fx2_vignette.png` (320x240).
- **Movimento do herói**: poeira ritmada a cada ~14 px, nuvem de decolagem, anel/nuvem de pouso proporcional à queda, derrapagem ao inverter direção, faíscas e poeira ao riscar parede; cor da poeira varia por piso/tileset.
- **Animação procedural**: inclinação suave na aceleração (até 5 graus), squash na decolagem/virada/pouso, stretch leve na queda, transições suavizadas por `exp`, sem saltos bruscos de escala.
- **Velocidade**: linhas de velocidade e rastro fantasma reforçado no dash/rolamento e em queda rápida, com rotação e alpha decrescentes.
- **Morte/renascimento**: estilhaços na cor da classe, anel de choque, alma subindo; no herói local, flash branco curto e câmera visualmente desacelerada (`camSlowT_`). No respawn: coluna de luz, anel no chão e brilho; build/levelup também ganharam feixe e anel.
- **Impactos**: anéis expansivos aditivos apenas em golpes fortes, críticos, explosões e destruição de estruturas; golpes fracos continuam leves.
- **Atmosfera**: partículas em três profundidades com parallax por tema (pétalas/pólen no vale, vaga-lumes/folhas na floresta, brasas/pó nas ruínas e unificação do santuário), duas faixas de névoa suave, graduação vertical fria/magenta e vinheta discreta desenhadas no mundo antes do HUD.
- **Interações**: anel de progresso de captura com estrela girando e estouro ao concluir, moedas locais ao ganhar ouro, aura colorida para brasa/seiva/abismo/colosso e integração com os eventos existentes (`EV_*`) e com `parts.limit`.
- **Organização do desenho**: `fx.ambient` em 3 camadas (fundo, meio, frente), névoa após gadgets, decalques e partículas antes da graduação final. O bloco antigo de vaga-lumes/esporos foi removido de `sanctuary_render.cpp` para não duplicar a atmosfera.

## Arquivos

- Criados: `src/rendering/fx_assets.h`, `src/rendering/fx_assets.cpp`, `src/rendering/fx_effects.h`, `src/rendering/fx_effects.cpp`, `tools/art/fx2_art.py`, `assets/sprites/fx2_effects.png`, `assets/sprites/fx2_grade.png`, `assets/sprites/fx2_vignette.png`, `art_review/fx/*.png`, este relatório.
- Alterados: `src/rendering/world_render.h`, `src/rendering/world_render.cpp`, `src/rendering/sanctuary_render.cpp`, `CMakeLists.txt`, `scripts/build_cross.py`.
- `CMakeLists.txt` e `scripts/build_cross.py` foram alterados somente para incluir `fx_assets.cpp` e `fx_effects.cpp`.
- Não foram alterados `src/rendering/gfx.*`, `src/ui/*`, `src/app.*`, `src/game/*`, `builds/windows` nem `scripts/build_windows.ps1`.

## Validação

- Build: `powershell -ExecutionPolicy Bypass -File scripts\dev\build_to.ps1 -Out builds\oc_b` concluído sem erros; binários em `builds\oc_b`.
- Testes: `builds\oc_b\pwtests.exe` - 40 aprovados / 1 reprovado (`movement_jump_gravity`, linha 207), falha pré-existente registrada em `docs/TESTES.md`, fora do escopo desta tarefa.
- Capturas 640x480 geradas em `art_review/fx/`: `vale.png` (`--demo castle --map vale --hero 3`, frame 2000), `floresta.png` (frame 2200), `santuario.png` (frame 2100) e `combate.png` (`--demo ffa --map ruinas`, frame 2600). Todas verificadas como imagens não vazias (múltiplas milhares de cores únicas, sem tela preta).
- Não foi feito commit, não houve gravação fora do projeto e `scripts/build_windows.ps1` não foi executado.

## Pendências

- Nenhuma dentro do escopo da Tarefa B. A avaliação estética final das capturas depende de revisão humana.
