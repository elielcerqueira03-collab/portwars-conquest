# Tarefa I: menus profissionais, HUD de objetivos e entrada (cliente)

Leia antes:
- `docs/REVISAO_0.14.md`, seções 1, 2 e 3.5;
- `docs/screenshots/revisao_0.14/*.png`, as capturas atuais. Você não vê imagens; a revisão descreve os problemas de cada tela.

A interface tem 640x480 lógicos (`UI_W`, `UI_H`) e é desenhada em:
- `src/ui/menus.cpp`: telas;
- `src/ui/hud.cpp`: HUD, pausa, resultados, morte;
- `src/app.*`: fluxo;
- `src/rendering/gfx.*`: primitivas, texto `textUi` e fontes `ui_body`/`ui_title`.

Alvo principal: o portátil R36S (tela de 3,5", controle), mas o jogo também roda no PC com teclado.

## Arquivos que VOCÊ pode alterar ou criar
- `src/ui/*`, `src/app.*`, `src/input/*`, `src/save/*`, `src/rendering/gfx.*`;
- `data/localization/pt_BR.json` e `data/localization/en.json` (sempre os dois idiomas);
- novos `tools/art/ui2_*.py` e `assets/ui/*_v2.png`;
- `CMakeLists.txt` e `scripts/build_cross.py`, só para incluir arquivos novos.

## Arquivos PROIBIDOS
Outras tarefas mexem neles agora:
- `src/game/*`, `data/*.json` fora de `localization`, `src/rendering/world_render.*`, `sanctuary_render.cpp`, `fx_*`, `particles.*`;
- toda a rede: `src/net/*`, `src/server/*`.

Leia `src/game/*` à vontade para entender os dados, mas não altere.

Regras gerais:
- Não faça commit.
- Não grave fora do projeto.
- NÃO rode `scripts/build_windows.ps1`.
- Compile com `powershell -ExecutionPolicy Bypass -File scripts\dev\build_to.ps1 -Out builds\oc_i`.

## 0. Sistema de design (aplicar em TODAS as telas)

### Grade
- Margem lateral de 24 px.
- Coluna da lista em x 24..316.
- Painel de detalhe em x 332..616.
- Cabeçalho em y 16..64.
- Rodapé em y 448..480.
- Linhas de lista com 36 px.
- Proibido: coordenadas soltas que façam texto passar da borda. Todo texto variável é medido com `textUiWidth` e cortado com reticências (sem quebrar UTF-8) ou quebrado em linhas.

### Painéis
- Opacos, com alpha ~235 sobre cor `rgba(15,11,36)`.
- Borda neon de 1 px e um brilho suave atrás.
- **Sem rotação**: `uiCard` hoje gira o `glass_card` em −3°/+3,5°. Remova toda rotação.
- **Só escala inteira** em pixel art: 1×, 2×, 3× ou 1/2.

### Fundo
Nas telas que não são a abertura (`Title`), o fundo animado do título fica **escurecido** (camada escura de ~55%), para o castelo não vazar dentro dos cartões. Hoje a bandeira rosa e as janelas aparecem no meio do texto.

### Heróis andando no fundo
Os 3 heróis em silhueta neon passam por baixo e por cima dos painéis. Faça-os aparecer só na abertura e no menu principal, sempre ATRÁS dos painéis e fora da área do painel de detalhe.

### Tipografia
- Títulos com `ui_title`, itens com `ui_body` tamanho 1, descrições com tamanho 0.
- Cores com função fixa:
  - título dourado `rgba(255,217,119)`;
  - item branco;
  - descrição lilás claro `rgba(200,196,226)`;
  - destaque ciano `rgba(95,216,255)`.
- O texto de corpo tamanho 0 é pequeno demais no R36S. Onde houver espaço, use tamanho 1 para o que o jogador precisa ler.

### Glifos de botão
Crie `drawButtonGlyph(Gfx&, x, y, rótulo)`: um quadradinho ou pílula com o nome do botão.
- Com controle, use os botões reais do remapeamento (`Settings::buttons` + a função `buttonName` já existente em `menus.cpp`).
- Com teclado (`input.showKeyboard()`), use o nome da tecla.
- O rodapé (`uiFooter`) hoje SEMPRE desenha um "A". Ele passa a receber uma lista de pares {glifo, texto}, por exemplo `{A: Escolher} {B: Voltar} {L1/R1: Abas}`, desenhados lado a lado.
- Corrija todos os `hint.*` de `pt_BR` e `en` para esse formato.

### Animação
- Entrada escalonada dos itens: cada item atrasa 30 ms e desliza 8 px com `easeOut`.
- Item ativo com brilho pulsando.
- Sem cartões tortos.
- Mantenha os sons existentes: `menu_move`, `menu_select`, `menu_back`.

## 1. Telas novas ou refeitas

### Seleção de herói (tela nova `Screen::HeroSelect`)
Substitui a linha "Classe ◀ ▶" do `Setup`: escolher "Herói" no Setup abre esta tela.
- **Grade:** 4×2 com os 8 retratos (`gfx.portraits[i]`, 96 px desenhados a 48 px) e moldura na cor do herói quando selecionado.
- **Herói ativo:** animado em 3× usando `heroes32.png` (veja como `world_render.cpp` desenha heróis de 32 px, sem alterar aquele arquivo), com título, nome e história (`hero.title.N`, `hero.story.N`).
- **Barras de 1 a 5:** Vida, Dano, Alcance, Mobilidade e Dificuldade.
  - Calcule as 4 primeiras dos dados reais (`content.bal.classes[i]`: `hp`, `attack` × dano do básico, alcance do básico ou do projétil, `speed` e `jump`), normalizando pelo mínimo e o máximo entre os 8.
  - A Dificuldade sai de uma tabela fixa no código (Elyel 2, Yohann 3, Pedragon 1, Leonhart 2, Brunor 1, Vithur 4, Danyel 4, Carolyna 3).
- **Habilidades:** as 5 em lista vertical, com ícone, glifo do botão, nome e uma linha de descrição.
  - A descrição vem de `describeAbility(a)`, que já existe em `menus.cpp` e hoje não é mostrada.
  - Inclua o dash universal: "Dash" com o glifo "→→" (toque duplo) ou "Shift", texto "Esquiva rápida com invencibilidade curta".
- **Controles:** esquerda/direita/cima/baixo navegam na grade; A confirma; B volta.
- Na LAN e no Online, a mesma tela é usada pelo jogador local. Veja como `setupClass_` e o lobby trocam a classe hoje e mantenha o mesmo caminho, sem mexer em `src/net`.

### Pausa (`drawPause` e a lógica em `updateGame`)
- Itens: Continuar, Objetivos e placar, Configurações, Controles, (só partida local) Reiniciar, Sair da partida.
- Configurações e Controles abrem as telas existentes por cima da partida, com a partida congelada no offline. Ao voltar, retornam à pausa, não ao menu principal. Se isso exigir uma pilha de telas, implemente uma simples em `App`.
- "Sair da partida" pede confirmação (Sim/Não).
- Painel reto e opaco.

### Configurações
Quatro abas com conteúdo real e o painel da direita explicando o item selecionado (não um "A" gigante genérico).
- **Áudio:** Música, Efeitos.
- **Vídeo:** Tela cheia (aplicar na hora, com `SDL_SetWindowFullscreen`), FPS 30/60, Qualidade baixa, Partículas, Parallax, Tremor de tela.
- **Jogo:** Idioma (pt_BR/en, recarregando `gLoc`), Dicas no HUD liga/desliga, Vibração do controle liga/desliga.
- **Acessibilidade:** Texto maior (troca o corpo tamanho 0 por 1 nos textos principais do HUD) e Reduzir clarões (desliga o flash branco de tela cheia da morte; procure `camSlowT_`/flash no `world_render`, que você NÃO pode alterar; exponha só a opção em `Settings` e anote no relatório para quem coordena ligar).
- Os campos novos vão em `Settings` (`src/save/save.*`), gravados e lidos com padrões seguros e limites de faixa.
- Percentuais não podem encostar na barra.
- "Restaurar padrão" por aba.

### Resultados (`drawResults`)
Layout limpo com:
- vitória ou derrota em destaque;
- motivo (núcleo, pontos, tempo);
- MVP (mais pontos de eliminação + captura + destruição);
- tabela por jogador: herói, abates/mortes/assistências, capturas, dano;
- XP ganho.

Use os dados que a tela já tem.

### Créditos
- Rolagem vertical automática e suave, com seções (Jogo, Heróis, Tecnologia, Agradecimentos).
- Sem caminhos de arquivo de ferramenta (remova "tools/gen_assets.py").
- Sem a linha vertical rosa atravessando o meio.

### Primeira execução
Se `config.json` não existia: escolher idioma, depois nome (teclado virtual existente) e depois "Quer fazer o tutorial?" (Sim/Agora não).

### Demais telas
Aplique o sistema de design em: Principal, Jogar, Setup (sem a linha Classe, agora "Herói ▸ Elyel"), LAN, Online (indicador "buscando..." animado quando vazio), Lobby, Treinamento, Estatísticas (conquistas com ícone, estado bloqueado/desbloqueado e progresso quando houver contador), Controles (lista em 2 colunas legíveis, nada encostando na arte) e Carregando (painel reto e opaco).
- No menu Principal, o cartão de detalhe não repete o nome do item como título: mostre ícone, descrição e uma dica útil.

## 2. HUD de objetivos (`hud.cpp`)

### Linha de objetivo
Abaixo do relógio, uma linha curta com o objetivo atual do jogador e uma seta na borda da tela apontando para ele, quando fora da tela.
- Exemplos:
  - "Capture a bandeira 2";
  - "Defenda o portão!" (portão próprio sob ataque, `EV_CORE_ALARM`);
  - "Castelo inimigo protegido: 1:20";
  - "Domínio! Portões inimigos frágeis".
- Use os dados do `Snapshot` (`session->view()`): bandeiras com dono, tempo da partida, estruturas.
- A regra de qual bandeira pode ser capturada está em `src/game/sim.cpp` (`flagCapturable`, função livre que recebe arrays). Chame-a do HUD se for acessível pelo cabeçalho; senão, replique a regra no HUD com comentário apontando a origem.
- O tempo de proteção vem de `content.bal.fortifyUntil`.

### Placar por pontos
No placar (Select/Tab) e numa linha pequena no topo: os pontos de cada equipe, com a mesma conta de `teamScore` em `sim.cpp` (bandeira 150, portão 200 × vida, núcleo 1000 × vida), também replicada com comentário.

### Bandeira cinza
Quando o jogador está numa bandeira que ainda não pode capturar, aparece o texto "Capture a bandeira N primeiro".

### Limpeza
- Rótulo no número solto "150" (é o XP ou o quê? descubra no código e rotule com ícone).
- Nome do jogador com contraste maior.

## 3. Entrada do dash (`hud.cpp` + `src/input/*`)
Outra tarefa cria `BTN_DASH = 128` em `src/game/world.h`. Use o valor `128` por meio de uma constante local `kBtnDash = 128` com comentário, caso o símbolo ainda não exista quando você compilar.
- **Gatilho:** toque duplo em esquerda ou direita (duas bordas de aperto na mesma direção em até 0,22 s) ou a tecla Shift esquerda.
- O bit vai em `local_.latched` no quadro do disparo (veja o laço que monta `local_.held`/`latched` em `updateGame`).
- Acrescente a ação `GA_DASH` em `GameAction` (`save.h`) com tecla e botão padrão sem conflito:
  - no controle, sem botão por padrão (`-1` = só toque duplo), remapeável na tela Controles;
  - garanta que `Settings::buttons` antigos (sem `GA_DASH`) carreguem sem quebrar.

## 4. Vibração do controle (`src/input/*` + `hud.cpp`)
- `Input::rumble(float força, int ms)` com `SDL_GameControllerRumble` no primeiro controle aberto.
- Ignorar se não suportado ou se a opção estiver desligada.
- Disparar em `updateGame` olhando os eventos da sessão (`session->fx`, o mesmo vetor passado a `wr.onEvents`):
  - herói local atingido (`EV_HIT`/`EV_CRIT` com alvo = herói local): fraca e curta;
  - herói local morreu: forte;
  - estrutura própria do castelo destruída: média.

## 5. Escala no PC (`gfx.cpp`)
- Em tela cheia hoje sobra 1/3 de preto num monitor 1080p, por causa da escala inteira 2×.
- Acrescente a opção de vídeo "Escala: Inteira / Preencher".
  - "Preencher" desenha o quadro 640x480 numa textura alvo intermediária no maior múltiplo inteiro que caiba e depois a reduz com filtro linear para ocupar a altura toda, mantendo 4:3.
  - Padrão: Inteira no R36S (640x480 nativo já é 1×) e Preencher no PC.
- Não mude a resolução lógica nem o mundo de 320x240.

## Como conferir
Gere capturas de TODAS as telas em `art_review/ui_v2/`, com `--save` apontando para uma pasta dentro do projeto, ex. `builds\oc_i\save`:
```
builds\oc_i\portwarsconquest.exe --data . --save builds\oc_i\save --windowed --screen <tela> --screenshot art_review\ui_v2\<tela>.png
```
- Telas: title, main, play, setup, lan, online, training, stats, settings, controls, credits, loading, pause.
- Acrescente `heroselect` ao `--screen` (em `App::init`).
- Para `pause`, a captura deve mostrar a pausa nova.

Você não vê imagens: confira com cuidado as contas de largura e posição de cada texto. Quem coordena revisa as capturas.

## Testes
- `builds\oc_i\pwtests.exe --data .` deve continuar 46/46.
- NÃO altere `tests/tests.cpp` (outra tarefa mexe nele). Descreva no relatório o teste de `save_roundtrip` que deveria cobrir os campos novos de `Settings` e um `config.json` antigo sem eles; quem coordena o acrescenta.

## Relatório
Escreva `docs/tasks/OC_I_RESULTADO.md` com:
- arquivos alterados;
- o que foi feito em cada tela;
- as decisões de layout;
- o que ficou de fora;
- os pontos que dependem das outras tarefas (dash, reduzir clarões).
