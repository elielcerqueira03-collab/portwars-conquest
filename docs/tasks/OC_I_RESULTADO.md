# Tarefa I — resultado (Parte 2: partida)

Escopo desta rodada: **somente a Parte 2** do checklist (`OC_I_PROGRESSO.md`). A Parte 1 (sistema de design e telas de menu) não foi refeita aqui; o que já existia no repositório foi mantido e usado como base.

## Arquivos alterados
- `src/ui/hud.cpp` — HUD de objetivos, placar por pontos, mensagens de bandeira, rótulo de XP, contraste do nome, resultados.
- `src/app.cpp` — telas de Configurações/Controles abertas pela pausa desenham a partida congelada atrás.
- `data/localization/pt_BR.json` e `data/localization/en.json` — chaves de motivo/XP dos resultados e "Capture a bandeira {n} primeiro" (sempre nos dois idiomas).
- `docs/tasks/OC_I_PROGRESSO.md` — checklist marcado item a item.
- `docs/tasks/OC_I_RESULTADO.md` — este relatório.
- `art_review/ui_v2/` — capturas novas (title, main, play, setup, lan, online, training, stats, settings, controls, credits, loading, pause, heroselect e game/HUD).

Não mexi em `src/game`, `src/net`, `src/server`, `tests/tests.cpp`, `world_render.*`, `sanctuary_render.*`, `fx_*` nem `particles.*`.

## O que foi feito, item por item

### 1. Pausa
- Itens: Continuar, Objetivos e placar, Configurações, Controles, Reiniciar partida (só em partida local) e Sair da partida.
- "Sair da partida" pede confirmação Sim/Não; B cancela.
- Configurações e Controles usam `settingsReturn_` / `controlsReturn_` apontando para `Screen::Game`. Ao voltar, o jogo reaparece **pausado**, não no menu principal.
- Em `app.cpp`, quando `inPauseMenu_` está ativo e a partida é offline, a simulação fica congelada e o quadro do jogo é redesenhado escurecido (~55%) atrás das telas de Configurações/Controles ("por cima da partida").
- Cartão reto e opaco (`uiCard(..., 0.0)`), sem rotação.

### 2. Resultados
- Destaque de vitória/derrota/empate em faixa inclinada.
- **Motivo** derivado do `Snapshot`: núcleo destruído (todos os adversários eliminados), mais pontos (fim por tempo/surto) ou tempo esgotado (empate).
- Duração da partida.
- **MVP** por eliminações ×100 + capturas ×60 + destruições ×50 (a conta pedida na especificação).
- Tabela por jogador: herói/título/nível, K, D, A, capturas, dano, cura, construções, destruições e total.
- **XP ganho** do herói local, rotulado, no canto superior direito.
- Altura de linha adaptativa (42 px até 4 jogadores, 24 px com 5-8) para a tabela não invadir o MVP nem os botões.

### 3. HUD de objetivos
- Linha curta abaixo do relógio com o objetivo atual: capturar bandeira, defender (`hud.gate_attack`/`hud.core_attack`), castelo inimigo protegido com contagem (`content.bal.fortifyUntil`), domínio e retomada.
- Usa `flagCapturable`/`flagRetakeable` declaradas em `src/game/world.h` (mesma regra de `sim.cpp`), sem replicar a regra.
- Seta na borda da tela apontando para o alvo quando ele está fora da câmera.
- Parado numa bandeira travada: "Capture a bandeira {n} primeiro", com a próxima bandeira capturável.
- Placar por pontos com a conta de `teamScore` (bandeira 150, portão 200 × vida, núcleo 1000 × vida), replicada com comentário:
  - linha pequena no topo (`hud.cpp`, perto do relógio);
  - linha no placar de Select/Tab.
- Rótulo do número solto: o XP passa a aparecer como "`150 XP`" com ícone de gema ao lado da barra de experiência.
- Nome do jogador com placa escura, texto quase branco e sublinhado na cor da equipe (contraste maior).

### 4. Dash
- `updateGame`: `if (input.dashDoubleTap() || input.actionPressed(GA_DASH)) local_.latched |= BTN_DASH;`
- `BTN_DASH = 128` já existe em `src/game/world.h` (outra tarefa); o código usa o símbolo e comenta o valor. Se o símbolo não existir numa árvore futura, basta declarar `constexpr uint16_t kBtnDash = 128`.

### 5. Vibração
- Em `updateGame`, a partir de `session->fx` (mesmo vetor passado a `wr.onEvents`):
  - herói local atingido (`EV_HIT`/`EV_CRIT`, alvo herói, perto da posição do herói local): fraca e curta;
  - herói local morreu (`EV_HERO_DIE`, slot local): forte;
  - estrutura própria do castelo destruída (portão, núcleo, torre do castelo, portão reforçado): média.
- `Input::rumble` respeita `Settings::rumble` e usa `SDL_GameControllerRumble` no primeiro controle aberto.

### 6. Capturas e testes
- Capturas em `art_review/ui_v2/` via `--screenshot`, save em `builds/oc_i/save`.
- `builds/oc_i/pwtests.exe --data .`: **Aprovados: 53, Reprovados: 0**.

## Decisões de layout
- Pausa: cartão 320×362 em x=160/y=60; confirmação em modal 288×150; rodapé com glifos.
- Resultados: faixa no topo, motivo logo abaixo do vencedor, XP à direita da duração, tabela a partir de y=138 e botões em y=382.
- HUD: objetivo centralizado em y=56; pontos das equipes em y=92 no topo e no placar (y=84 com 2 equipes, y=96 com mais); seta presa entre x 18..602 e y 96..350 para não sair da tela.

## O que ficou de fora
- Parte 1 do checklist (grade/design system, HeroSelect, Configurações em abas, escala Preencher, créditos, primeira execução e demais telas) não foi refeita nesta rodada; já havia implementação no repositório.
- Não consegui inspecionar visualmente os PNGs (o modelo não lê imagens). A conferência foi feita por contas de largura/posição; quem coordena deve revisar as capturas.
- `Snapshot` não tem campo de motivo do fim; o motivo dos resultados é inferido (inimigos eliminados ⇒ núcleo; senão pontos/tempo).
- `EV_HIT` não carrega o slot do herói atingido; a vibração de dano usa proximidade da posição do herói local.

## Pontos que dependem de outras tarefas
- **Dash:** depende de `BTN_DASH = 128` em `src/game/world.h` e de `GA_DASH`/`Input::dashDoubleTap()`; já presentes na árvore atual.
- **Reduzir clarões:** a opção `Settings::reduceFlashes` existe e é exposta em Configurações/Acessibilidade, mas o flash branco da morte está em `world_render.cpp`, que esta tarefa não pode alterar. Quem coordena precisa ligar `wr.fx.reduceFlashes` (já atribuído em `applySettings`) ao efeito real.
- **Teste de save:** recomenda-se um `save_roundtrip` cobrindo `hudHints`, `rumble`, `bigText`, `reduceFlashes`, `scaleFill`, `firstRunDone` e `buttons` com `GA_DASH = -1`, além de carregar um `config.json` antigo sem esses campos (devem assumir padrões seguros). `tests/tests.cpp` não foi alterado por esta tarefa.
