# Tarefa A2 - Revisao da direcao de arte nas telas (rodada 2)

Revisei as capturas da Tarefa A. A estrutura esta boa, mas o acabamento ainda nao e de jogo comercial.
Mesmas regras de arquivos da `docs/tasks/OC_A_FRONTEND.md` (nao mexa em src/game, src/net,
world_render, particles, sanctuary_render, fx_*). Nao faca commit, nao grave fora do projeto, NAO rode
scripts/build_windows.ps1. Compile com `scripts\dev\build_to.ps1 -Out builds\oc_a`.
OBS: corrigi a fonte (`tools/art/ui_font.py`: glifos ASCII, acentos, `yoff` por glifo em `Gfx::textUi`).
Nao refaca a fonte; pode ajustar espacamentos.

## Problemas e o que fazer
1. **Logotipo** (`assets/ui/logo.png`): letras finas de traco unico, uma linha horizontal atravessando
   "PortWars" e tracos laranja soltos sob "CONQUEST". Refaca: letras grossas e geometricas (traco de 4-6 px
   na escala da tela 640x480), contorno escuro de 2 px, preenchimento em degrade vertical (ciano-gelo no
   topo -> magenta/rosa na base), brilho branco na aresta superior e uma sombra projetada violeta;
   "CONQUEST" menor, espacado, em ouro/ambar com contorno; um emblema simples (espada cruzada com estandarte
   ou coroa) integrado. Sem linhas soltas.
2. **Cena da abertura**: os herois no cume sao riscos sem forma; o castelo sao retangulos; riscos
   vermelhos no ceu parecem sujeira. Refaca:
   - herois: use os sprites reais `assets/sprites/heroes32.png` (linha equipe0*7+heroi, quadro 0 idle),
     ampliados 3x como silhueta escura com contorno de luz (rim light) rosa/ciano, posados no cume;
   - castelo maior e detalhado (torres com ameias, telhados conicos, janelas quentes que piscam devagar,
     estandartes), num penhasco com cachoeira fina;
   - troque os riscos vermelhos por estrelas cadentes raras e finas (ciano/branco) e uma aurora visivel;
   - nevoa entre as camadas e particulas de luz subindo.
3. **Menu principal e demais telas**: parecem painel administrativo (caixa escura com lista + painel a
   direita sobre fundo quase preto). Refaca:
   - fundo = a MESMA cena da abertura (bem visivel, nao escurecida a preto), com uma faixa de degrade
     escuro so atras da coluna do menu;
   - itens SEM caixa em volta: texto grande flutuando sobre a cena, alinhado a esquerda; selecionado com
     faixa inclinada quente + brilho + marcador animado e deslocamento; os demais em lilas translucido;
   - logotipo pequeno acima da lista; o painel da direita vira um cartao de vidro menor, inclinado, com a
     ilustracao do item (icone grande do ui_kit ou heroi) e uma frase;
   - mesma linguagem nas telas Jogar, Configuracoes, Treino, LAN, Online, Estatisticas, Creditos, Controles:
     sem caixas grandes vazias; use espaco, alinhamento e hierarquia.
4. **Pausa** e **Resultados**: confira que seguem a linguagem nova (gere capturas: pausa pode ser gerada
   abrindo uma partida demo; se nao houver como capturar, descreva no resultado).
5. Gere capturas em `art_review/ui/` (sobrescreva) de title, main, play, setup, settings, training, lan,
   online, stats, credits, controls e loading. Escreva `docs/tasks/OC_A2_RESULTADO.md`.
