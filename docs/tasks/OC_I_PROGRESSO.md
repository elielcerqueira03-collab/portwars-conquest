# Tarefa I: progresso (atualize ao terminar cada item)

Especificação completa: `docs/tasks/OC_I_MENUS_HUD.md`.

## Já feito (rodada 1, não refazer)
- `src/input/*`:
  - `Input::dashDoubleTap()`: toque duplo esquerda/direita, janela de 0,22 s;
  - `GA_DASH` (tecla Shift esquerda; botão -1 = só toque duplo);
  - `Input::rumble(força, ms)`, que respeita `Settings::rumble`.
- `src/save/*`: campos `hudHints`, `rumble`, `bigText`, `reduceFlashes`, `scaleFill` e `firstRunDone`, gravados e lidos; `buttons` antigos sem `GA_DASH` carregam.
- `src/rendering/gfx.*`: declarados `setScaleFill(bool)` e `uiTarget_`, com a textura criada no `init`. **Falta** implementar `setScaleFill` e o desenho via `uiTarget_` no `present`.

## Parte 1: sistema de design e telas de menu (`menus.cpp`, `app.*`, `gfx.*`, localização)
- [ ] Seção 0 inteira:
  - [ ] grade;
  - [ ] painéis opacos sem rotação (`uiCard`);
  - [ ] fundo escurecido fora do Title;
  - [ ] heróis andando só no Title/Main e atrás dos painéis;
  - [ ] tipografia;
  - [ ] `drawButtonGlyph`;
  - [ ] rodapé com pares {glifo, texto} e todos os `hint.*` em pt_BR e en;
  - [ ] entrada escalonada.
- [ ] `Screen::HeroSelect` completa, ligada ao Setup ("Herói ▸ Nome") e a `--screen heroselect`.
- [ ] Configurações com 4 abas (Áudio, Vídeo, Jogo, Acessibilidade) e painel explicativo, usando os campos novos de `Settings` e "Restaurar padrão".
- [ ] Escala Inteira/Preencher: terminar `setScaleFill` e `present` no `gfx.cpp`; aplicar ao abrir o jogo e ao trocar a opção.
- [ ] Créditos com rolagem.
- [ ] Primeira execução (idioma → nome → tutorial).
- [ ] Demais telas (Main, Play, Setup, LAN, Online, Lobby, Treinamento, Estatísticas, Controles com `GA_DASH` remapeável, Carregando).

## Parte 2: partida (`hud.cpp`, `app.*`)
- [x] Pausa nova com pilha de telas (Configurações e Controles voltam para a pausa) e confirmação ao sair.
  - Feito: menu com Continuar/Objetivos/Configurações/Controles/(Reiniciar local)/Sair, confirmação Sim/Não e `settingsReturn_`/`controlsReturn_`; em `app.cpp` as telas abertas pela pausa agora desenham a partida congelada escurecida atrás (offline). Compilado em `builds\oc_i`.
- [x] Resultados novos.
  - Feito: destaque de vitória/derrota, motivo (`results.reason.core/points/time`), duração, MVP por eliminação+captura+destruição, tabela por herói (K/D/A, capturas, dano, cura, construções, destruições, total) e linha de XP ganho; chaves em pt_BR e en. Compilado.
- [x] HUD de objetivos, seta, placar por pontos, "capture a bandeira N primeiro", rótulo do número "150" e contraste do nome.
  - Feito: linha de objetivo com seta (flagCapturable/flagRetakeable de `world.h`), mensagem "Capture a bandeira {n} primeiro" na zona travada, pontos por equipe no placar (Select/Tab) e no topo, número de XP rotulado com ícone (`150 XP`) e nome com placa escura + sublinhado da equipe. Compilado.
- [x] Dash: em `updateGame`, `if (input.dashDoubleTap() || input.actionPressed(GA_DASH)) local_.latched |= 128;` (`BTN_DASH`).
  - Feito: `local_.latched |= BTN_DASH` em `hud.cpp` (128 = `BTN_DASH` em `world.h`), com toque duplo/Shift/GA_DASH remapeável. Compilado.
- [x] Vibração em `updateGame` a partir de `session->fx`.
  - Feito: hit/crit no herói local (fraca/curta), morte do herói local (forte) e estrutura própria do castelo destruída (média), via `Input::rumble` (respeita `Settings::rumble` e `SDL_GameControllerRumble`). Compilado.
- [x] Capturas em `art_review/ui_v2/` e relatório `docs/tasks/OC_I_RESULTADO.md`.
  - Feito: 15 capturas em `art_review/ui_v2/` (title, main, play, setup, lan, online, training, stats, settings, controls, credits, loading, pause, heroselect e game) com save em `builds/oc_i/save`; relatório escrito. Testes 53/53.
