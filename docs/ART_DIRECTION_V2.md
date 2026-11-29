# PortWars: Conquest - Direcao de arte v2 ("indie premium")

Meta: aparencia de jogo indie comercial (nivel Steam). Referencia principal: **Celeste** (atmosfera,
paleta, fluidez, polimento), sem copiar. Pixel art no mundo; a interface pode misturar pixel art com
formas geometricas limpas, gradientes e tipografia moderna, desde que coesa.

## Paleta-mestra (usar em todo lugar)
Frios (base, sombras, ceu):
- noite profunda `#0f0b24`, indigo `#1b1640`, violeta `#2e2163`, roxo `#4a2f84`
- azul `#2f5fb3`, azul claro `#4f8fe0`, ciano `#5fd8ff`, ciano gelo `#bff4ff`
Rosas/magentas (destaques, crepusculo):
- magenta `#d2457f`, rosa `#ff79a8`, rosa palido `#ffc2d8`
Quentes (luz pontual, foco, perigo):
- ambar `#ffb347`, ouro `#ffd977`, brasa `#ff6a3d`, vermelho perigo `#ff3b5c`
Neutros: branco quente `#fff4e6`, cinza-lilas `#9a93b8`, tinta `#0a0814`.

Regras:
- Ceus e fundos em degrade frio (indigo -> violeta -> magenta suave no horizonte).
- Luz quente PONTUAL (tochas, janelas, sol baixo, magia) contra o frio: e o que da emocao.
- Sombras nunca pretas puras: indigo/violeta escuro.
- Particulas luminosas leves sempre presentes (poeira de luz, vagalumes, neve, petalas) com pouca opacidade.
- Contraste de leitura: personagens e perigos > efeitos > cenario proximo > fundo.

## Movimento e "game feel"
- Curvas: entradas com ease-out (cubic/back), saidas com ease-in; nada linear em UI.
- Tempo: microinteracoes 80-180 ms; transicoes de tela 300-450 ms.
- Cada acao do jogador tem resposta imediata (mesmo quadro): som + particula + deformacao.
- Screen shake e hitstop proporcionais ao peso; nunca em acoes triviais.
- Desempenho: o jogo roda no R36S (ARM, SDL_Renderer sem shaders). Nada de shader; efeitos com sprites,
  mistura aditiva (`SDL_BLENDMODE_ADD`), retangulos e texturas pre-geradas. Pools fixos, sem alocacao por quadro.

## Tipografia
- Fonte de interface nova, **largura variavel**, com acentos do portugues (a e i o u c com acentos, til,
  cedilha, maiusculas acentuadas) - a atual (6x11 monoespacada) nao tem "e circunflexo" e quebra.
- Tres niveis: titulo/logotipo (grande, peso forte), cabecalho (medio) e corpo (pequeno). Mesmo estilo.

## Componentes de UI
- Sem caixas com borda dourada dupla. Paineis: vidro escuro (`#0f0b24` com alpha) com borda de 1 px
  clara a 20-30% e cantos chanfrados; destaque de selecao por faixa inclinada com brilho e movimento.
- Itens selecionados: deslocam 6-10 px, ganham cor quente e um marcador animado; navegacao com som.
- Ícones: `assets/sprites/hud_icons.png` (24x24) ja segue o estilo.
