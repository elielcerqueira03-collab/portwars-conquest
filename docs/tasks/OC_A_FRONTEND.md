# Tarefa A - Front-end de qualidade comercial (telas, menus, fonte, transicoes)

Leia antes: `docs/ART_DIRECTION_V2.md` (paleta, regras de movimento, tipografia, componentes).
Codigo atual: `src/ui/menus.cpp` (titulo, menus, configuracoes, jogar, LAN/online), `src/ui/hud.cpp`
(pausa `drawPause`, resultados `drawResults`, placar), `src/app.cpp/.h` (telas `go(Screen)`),
`src/rendering/gfx.*` (desenho; interface logica 640x480 `UI_W/UI_H`; texto bitmap `gfx.text`).

## Arquivos que VOCE pode alterar/criar
`src/ui/*`, `src/app.cpp`, `src/app.h`, `src/rendering/gfx.cpp`, `src/rendering/gfx.h`,
`tools/art/ui_*.py` (novos), `assets/ui/*` (novos), `assets/fonts/*` (novos arquivos; nao apague os atuais),
`data/localization/*.json`, `CMakeLists.txt` e `scripts/build_cross.py` (so para incluir arquivos novos).
NAO altere: `src/game/*`, `src/net/*`, `src/rendering/world_render.*`, `particles.*`, `sanctuary_render.cpp`
(outra tarefa esta mexendo neles agora). Nao faca commit. Nao grave fora da pasta do projeto.
NAO rode `scripts/build_windows.ps1` (apaga builds\windows, de onde roda o servidor online).

## Entregas
1. **Fonte nova** (resolve acentos quebrados: "Português" aparece errado hoje):
   - `tools/art/ui_font.py` gera duas fontes bitmap de LARGURA VARIAVEL com ASCII + Latin-1 completo
     (a e i o u com agudo, grave, circunflexo, til; c cedilha; maiusculas acentuadas; aspas, travessao):
     `assets/fonts/ui_body.png/.json` (altura de linha ~12 px, maiusculas ~8 px) e
     `assets/fonts/ui_title.png/.json` (linha ~24 px, maiusculas ~16-18 px, peso forte, contorno embutido).
     JSON: mapa codepoint -> x, y, w, h, avanco; altura da linha; base. Desenhe os glifos voce mesmo em pixel
     (estilo limpo e moderno, legivel), nao use fontes do sistema.
   - Em `Gfx`: `textUi(x, y, str, size /*0 corpo,1 titulo*/, cor, align, sombra)` e `textUiWidth(...)`.
     Use a fonte nova em TODA a interface fora do mundo (menus, pausa, resultados, HUD em `hud.cpp`).
2. **Arte da abertura** (`tools/art/ui_art.py` -> `assets/ui/*.png`):
   - Cena em camadas 640x480 (parallax): ceu em degrade indigo->violeta->magenta com estrelas e uma aurora
     ciano/rosa suave; montanhas distantes; um castelo num penhasco com janelas quentes acesas; floresta
     media; primeiro plano com silhuetas e 2-3 herois do jogo em silhueta/contraluz num cume. Pixel art
     caprichada, coerente com a paleta. Cada camada em PNG separado.
   - Logotipo `assets/ui/logo.png`: "PortWars" grande + "CONQUEST" menor, letras desenhadas (nao a fonte
     de corpo), com contorno, degrade frio->quente e um brilho; deve ser marcante.
   - Elementos de UI (folha `assets/ui/ui_kit.png`): cantos/chanfros de painel, marcador de selecao, setas,
     interruptor (liga/desliga), trilho e pino de controle deslizante, icones de modo de jogo (castelos,
     duelo, quatro reinos, cooperativo, treino) em 48x48.
3. **Abertura (tela titulo)**: sequencia de entrada (preto -> camadas surgem com parallax e ease-out ->
   logotipo desce com leve quique e brilho -> "Pressione A / Enter" pulsando). Parallax lento continuo,
   particulas de luz subindo, nuvens passando. Versao no canto.
4. **Menu principal**: lista vertical a esquerda sobre a cena (escurecida a direita/esquerda com degrade),
   fonte de titulo; o item selecionado ganha faixa inclinada que DESLIZA com mola ate ele, cor quente,
   deslocamento de 8 px e marcador animado; os outros ficam em cinza-lilas. A direita, painel de vidro
   com descricao do item e uma ilustracao/icone. Rodape com dicas de botoes usando icones/teclas.
5. **Jogar / modos e mapas**: cartoes horizontais (carrossel) com icone do modo, nome e descricao; ao
   escolher modo, escolha de mapa com miniatura gerada dos tiles do mapa e nome/descricao. Manter TODAS as
   opcoes que existem hoje (dificuldade, tempo, heroi etc.).
6. **Configuracoes**: abas (Audio, Video, Jogo, Controles) navegaveis com L1/R1 e setas; volumes como
   controles deslizantes; liga/desliga como interruptor; seletores com setas animadas. Manter todas as
   opcoes atuais e o salvamento.
7. **Pausa**: jogo escurecido e dessaturado por tras (camadas de cor), painel deslizando da esquerda,
   itens com o mesmo componente do menu principal.
8. **Resultados**: faixa de VITORIA/DERROTA com animacao de entrada, placar por equipe com cores das
   equipes, destaques (MVP), botoes.
9. **Transicoes e carregamento**: sistema de transicao em `App` usado por toda troca de tela (cortina
   diagonal ou circulo, 350 ms, com easing); tela de carregamento ao iniciar partida (nome do mapa, modo,
   uma dica aleatoria, heroi correndo/animacao), minimo 0,6 s para nao piscar.
10. **Microinteracoes**: som em mover/confirmar/voltar (sons existentes `menu_move`, `menu_select`,
    `menu_back`), entrada e saida animadas dos elementos, nada aparece "seco".

## Regras
- Navegacao por teclado e controle tem de continuar funcionando em todas as telas (incluindo teclado
  virtual, LAN, online, estatisticas, creditos, controles). Nao remova funcionalidades.
- Desempenho: sem alocacao por quadro em laços quentes; sem shaders (SDL_Renderer).
- Compile com: `powershell -ExecutionPolicy Bypass -File scripts\dev\build_to.ps1 -Out builds\oc_a`
- Gere capturas para conferencia (o jogo tem `--screenshot arquivo.png --screen <title|main|play|settings|...>`):
  `builds\oc_a\portwarsconquest.exe --data . --screen main --screenshot art_review\ui\main.png`
  (crie `art_review/ui/` e salve capturas de cada tela). Voce nao ve imagens; mesmo assim gere-as para revisao.
- Ao terminar, escreva um resumo em `docs/tasks/OC_A_RESULTADO.md` (o que foi feito, arquivos, pendencias).
