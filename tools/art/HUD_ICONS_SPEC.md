# Especificacao: icones modernos do HUD (assets/sprites/hud_icons.png)

Crie `tools/art/hud_icons.py` (Python 3 + Pillow; pode usar `tools/art/sanct_common.py`: `Cv`, `C`, `mix`,
`dither`, `h2`). `python tools/art/hud_icons.py` grava `assets/sprites/hud_icons.png` (**192 x 96 px**,
celulas **24x24**, 8 colunas x 4 linhas, fundo transparente) e `art_review/hud_icons_review.png`
(folha ampliada 4x sobre fundo #12101c, com o nome de cada icone embaixo).

Estilo: HUD de jogo de acao moderno (referencia: Neon Abyss, Hades, Dead Cells). Pixel art LIMPA e
nitida, formas simples e iconicas legiveis em 24 px, cores saturadas com 3 tons (sombra, base, luz) e 1
brilho branco, contorno escuro de 1 px (#0c0a14) e um halo/brilho externo SUAVE de 1-2 px na cor
principal com alpha baixo (efeito neon). Ocupe ~18x18 px no centro da celula. Nada de texto dentro.

Ordem (indice = linha*8 + coluna):
0 coin (moeda de ouro com brilho), 1 supplies (caixote de madeira com faixas de metal),
2 troops (elmo de soldado), 3 heart (coracao vermelho), 4 gem (cristal violeta de nivel),
5 flag (bandeira tremulando, BRANCA/cinza clara para ser tingida pelo jogo),
6 clock (relogio/ampulheta ciano), 7 skull (caveira),
8 sword (espada), 9 shield (escudo azul), 10 ember (chama laranja), 11 sap (gota/folha verde),
12 abyss (onda/espiral ciano), 13 blessing (punho dourado / bencao do colosso), 14 castle (torre de castelo),
15 core (cristal-nucleo azul brilhante),
16 cmd_attack (espada apontando para frente com seta), 17 cmd_defend (escudo com estrela),
18 cmd_follow (duas pegadas), 19 cmd_regroup (setas convergindo para um ponto),
20 wifi (sinal), 21 boss (cabeca de golem com olhos laranja), 22 lock (cadeado), 23 star (estrela de nivel),
24-31 vazios (reserva).

Entrega: so o script, o PNG e a prancha de revisao. NAO altere nenhum outro arquivo, nao grave fora da
pasta do projeto, nao faca commit.
