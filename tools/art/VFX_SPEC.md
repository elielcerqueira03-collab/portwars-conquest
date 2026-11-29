# Especificacao: arte de efeitos de combate (assets/sprites/vfx.png)

Crie `tools/art/vfx_art.py` (Python 3 + Pillow) que gera **uma** folha PNG RGBA `assets/sprites/vfx.png` de
**768 x 512 px**, fundo transparente. Use a tela e a paleta de `tools/art/sanct_common.py`
(`from sanct_common import *`; classe `Cv`, `C()`, `mix`, `alpha`, `h2`, `fbm`, `dither`, `INK` etc.).
Rodar `python tools/art/vfx_art.py` deve gravar o arquivo e imprimir "vfx gerado".

Estilo: pixel art de jogo de luta/acao de alto nivel (pense em Dead Cells, Hyper Light Drifter, TowerFall):
formas fortes e legiveis em tamanho pequeno, nucleo quase branco, cor saturada no meio, borda escura so
quando ajudar a ler; nada de degrade liso (use faixas de cor e dither Bayer de `dither()`); antialias
proibido (pixels inteiros). Efeitos sao desenhados virados para a DIREITA (o jogo espelha/gira).
Cada animacao deve ter arco claro: antecipacao/estouro forte nos primeiros quadros e dissipacao nos ultimos
(menos pixels, cor mais escura, buracos), nunca repetir quadro.

## Layout (posicoes exatas, o motor le por coordenada)

1. **Cortes (slash smears)** - y = 0, celula 48x32, 5 quadros por estilo, x = (estilo*5 + quadro) * 48:
   - estilo 0 `leve`: arco fino em meia-lua (lamina rapida), branco -> amarelo palido.
   - estilo 1 `pesado`: arco grosso e largo (machado/espada grande), branco -> laranja, com fagulhas.
   - estilo 2 `estocada`: rastro reto horizontal (lanca), comprido e afinando na ponta.
   O arco nasce perto do centro-esquerdo da celula (onde fica o heroi) e varre para a direita.
   Quadro 0 = rastro mais fino aparecendo, 1-2 = cheio e brilhante, 3-4 = dissolvendo em fiapos.
   Cores claras/neutras: o motor pode tingir com a cor do heroi.

2. **Impactos** - celula 32x32, 6 quadros, linha por tipo: y = 32 + tipo*32, x = quadro*32:
   - tipo 0 `corte`: estrela de faiscas brancas/amarelas com linhas radiais.
   - tipo 1 `contusao`: anel de poeira/choque + estrelinhas (golpe pesado).
   - tipo 2 `gelo`: estilhacos de cristal azul-claro espirrando, com nevoa.
   - tipo 3 `fogo`: explosao pequena de chamas laranja/amarelo com fumaca escura no fim.
   - tipo 4 `arcano`: aneis concentricos roxos/violeta com runas/pontos.
   - tipo 5 `cura`: brilho verde-dourado subindo com cruzes/pontos.
   Centro do impacto no centro da celula.

3. **Explosao grande** - y = 224, celula 48x48, 8 quadros, x = quadro*48 (ocupa x 0..383): bola de fogo,
   anel de choque, detritos e fumaca subindo no fim.

4. **Clarao de disparo (muzzle/cast flash)** - y = 224, celula 32x32, 4 quadros, x = 384 + quadro*32
   (x 384..511): estrela de 4-6 pontas branca com halo, encolhendo.

5. **Projeteis animados** - celula 24x24, 4 quadros, linha por tipo: y = 272 + tipo*24, x = quadro*24.
   Apontam para a DIREITA, centralizados na celula. Tipos (ordem obrigatoria):
   - 0 `arrow`: flecha de madeira com ponta de metal e penas, leve vibracao entre quadros.
   - 1 `charged`: flecha/feixe carregado de energia azul-branca com aura pulsante.
   - 2 `fireball`: bola de fogo com cauda de chamas para tras (esquerda), chamas tremulando.
   - 3 `ice`: projetil de gelo: nucleo cristalino girando (facetas mudando por quadro) + rastro de neve.
   - 4 `bolt`: raio/feixe magico violeta com zigue-zague mudando a cada quadro.
   - 5 `rock`: pedra girando (rotacao em 4 posicoes), com terra soltando.
   - 6 `ballista`: virote grande de balista (madeira e ferro), sem animacao exagerada.
   - 7 `towerarrow`: flecha de torre com ponta dourada.
   - 8 `orb`: orbe arcano girando com aneis orbitando (rosa/violeta).
   - 9 `rain`: flecha caindo com rastro curto (aponta para a direita tambem).
   (Ocupa y 272..511.)

Sobra: x 192..767 nas linhas dos impactos e x 96..767 nas dos projeteis ficam vazios (reserva).

## Entrega
- Script `tools/art/vfx_art.py` + o PNG gerado.
- Uma prancha de revisao `art_review/vfx_review.png`: a folha ampliada 3x sobre fundo escuro (#1a1626).
- NAO altere nenhum outro arquivo do projeto (nada em src/, data/, outros scripts). Nao faca commit.
