# Tarefa C - Fundos atmosfericos dos mapas antigos (Vale, Floresta, Ruinas)

Leia antes: `docs/ART_DIRECTION_V2.md`. Os fundos atuais `assets/backgrounds/{valley,forest,ruins}_{0..3}.png`
(320x240, 4 camadas de parallax: 0 ceu fixo, 1 distante, 2 media, 3 proxima; as camadas 1-3 tem
transparencia e repetem na horizontal) sao chapados e com cores pasteis sem atmosfera. O mapa novo usa
`tools/art/sanct_bg.py` (ceu em degrade com estrelas/lua, titã distante, ilhas, floresta com bruma) - use
como base de qualidade e tecnica (degrade com dither Bayer, contornos de luz, bruma), mas cada tema com
identidade propria:
- **valley** (Vale dos Reinos): fim de tarde/crepusculo - ceu violeta->rosa->ambar no horizonte, sol baixo
  enorme e quente com halo, montanhas em camadas azuladas com bordas iluminadas de rosa, castelos e
  moinhos distantes com janelas quentes, campos/colinas com bruma rosada, passaros.
- **forest** (Floresta Sombria): noite azul-esverdeada profunda, lua fria, copas em camadas com raios de luz
  (god rays) diagonais suaves, troncos gigantes, cogumelos luminosos ciano ao fundo, vaga-lumes.
- **ruins** (Ruinas dos Quatro Reis): noite indigo com aurora magenta/ciano, ruinas de colunas e arcos
  colossais em silhueta, estatuas quebradas, brasas subindo, nuvens finas.

## Entrega
- `tools/art/bg_v2.py` que gera e SOBRESCREVE `assets/backgrounds/{valley,forest,ruins}_{0,1,2,3}.png`
  (mesmo tamanho 320x240, mesma funcao de cada camada: 0 opaca; 1-3 transparentes em cima, repetindo na
  horizontal sem emenda visivel). Pode importar de `tools/art/sanct_common.py` e `sanct_bg.py`.
- `art_review/bg_v2_review.png`: para cada tema, as 4 camadas compostas lado a lado (640x480 ampliado 2x).
- Contraste: o fundo NAO pode competir com a jogabilidade - valores escuros/medios, saturacao moderada,
  luz quente so em pontos. Camada 3 (proxima) mais escura.
- NAO altere outros arquivos (nada em src/, data/, outros PNGs). Nao faca commit, nao grave fora do projeto.
- Ao terminar, escreva `docs/tasks/OC_C_RESULTADO.md`.
