# Tarefa F - Arte dos pets de bencao e da Nina, a curandeira (so arte)

Crie `tools/art/pets_nina.py` (Python 3 + Pillow; pode usar `tools/art/sanct_common.py`) que gera:

## 1. `assets/sprites/pets.png` - pets de bencao (referencia: os bichinhos flutuantes de Neon Abyss)
Bichinhos REDONDOS e fofos que flutuam ao lado do heroi enquanto ele tem uma bencao. Corpo redondo
(bolinha/gota com 2 orelhinhas ou chifrinhos curtos), olhos grandes e brilhantes na COR da bencao, contorno
escuro de 1 px, sombreado de 2-3 tons, brilho branco. Celula **16x16**, 4 quadros por linha (flutuar:
quadro 0 normal, 1 sobe 1 px e estica, 2 normal, 3 pisca os olhos). Linhas (y = linha*16, x = quadro*16):
- 0 `ember` (Brasa Rubra, da Salamandra): corpo vermelho-escuro, olhos laranja/amarelo brilhantes, faisquinha na cabeca;
- 1 `sap` (Seiva Viva, do Brutamonte): corpo verde-musgo com folhinha, olhos verde-limao brilhantes;
- 2 `abyss` (Folego do Abismo, da Serpe): corpo azul-petroleo com barbatana, olhos ciano brilhantes;
- 3 `bless` (Bencao do Colosso): corpo de basalto cinza-escuro com rachadura de magma, olhos dourados.
Folha 64x64.

## 2. `assets/sprites/nina.png` - Nina, a gata curandeira (evento do jogo)
Nina e uma gata **tigrada cinza** (listras escuras nas costas e patas, barriga e peito creme/branco,
focinho branco, olhos verdes, coleira VERDE com pingente), fofa e gordinha. Celula **48x48**, 1 linha de
8 quadros (x = quadro*48): 0-1 aparecendo (sentada, 0 com um piscar), 2-3 sentada balancando o rabo,
4-5 curando: patinhas para cima com aura e coracoes/cruzes verdes brilhantes, 6 deitada de barriga para
cima espreguicando (como na foto de referencia descrita: deitada de costas, patas abertas, rabo esticado),
7 acenando com a pata. Pixel art caprichada, contorno escuro de 1 px, sombreado. Folha 384x48.

## Entrega
- Script + os dois PNGs + `art_review/pets_nina_review.png` (ambas as folhas ampliadas 4x em fundo #1a1626).
- NAO altere nenhum outro arquivo. Nao faca commit, nao grave fora do projeto.
- Escreva `docs/tasks/OC_F_RESULTADO.md`.
