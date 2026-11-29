# Resultado - Tarefa F (arte dos pets de benção e da Nina)

Concluído. Foram criados apenas os arquivos permitidos:

| Arquivo | Conteúdo |
| --- | --- |
| `tools/art/pets_nina.py` | gerador determinístico em Python 3 + Pillow, sem dependências locais |
| `assets/sprites/pets.png` | folha RGBA `64x64`, 4 Pets x 4 quadros, célula `16x16` |
| `assets/sprites/nina.png` | folha RGBA `384x48`, Nina em 8 quadros, célula `48x48` |
| `art_review/pets_nina_review.png` | prancha `1584x576` com as duas folhas ampliadas `4x` (NEAREST) sobre `#1a1626` |
| `docs/tasks/OC_F_RESULTADO.md` | este relatório |

## Pets de benção

Linhas da folha, da linha 0 para a 3:

| Linha | Pet | Corpo e detalhe | Olhos |
| ---: | --- | --- | --- |
| 0 | `ember` | vermelho-escuro, chifrinhos curtos e faísca/brasa na cabeça | laranja com brilho amarelo |
| 1 | `sap` | verde-musgo, orelhinhas redondas e folha | verde-limão com brilho claro |
| 2 | `abyss` | azul-petróleo, barbatanas laterais | ciano com brilho branco-azulado |
| 3 | `bless` | basalto cinza-escuro, rachadura de magma | dourado com brilho claro |

Cada quadro tem contorno escuro de 1 px, três tons de sombreado, olhos grandes com brilho branco e blush. A animação é: `0` normal, `1` sobe 1 px e estica verticalmente, `2` normal (idêntico ao `0`), `3` pisca os olhos com a pálpebra inferior ainda brilhando.

## Nina, a gata curandeira

Gata tigrada cinza, gordinha e fofa: listras escuras na cabeça, costas, rabo e patas; barriga e peito creme/branco; focinho branco; olhos verdes com brilho; coleira verde com pingente dourado e gema verde. Contorno escuro de 1 px e sombreado em três tons.

| Quadro | Pose |
| ---: | --- |
| 0 | aparecendo sentada, piscando, com faíscas ao lado |
| 1 | sentada desperta, com brilho sobre a cabeça |
| 2 | sentada com o rabo balançando para a esquerda |
| 3 | sentada com o rabo balançando para a direita |
| 4 | curando: patinhas erguidas, aura verde, coração e cruz |
| 5 | curando com aura mais forte, olhos fechados e mais símbolos verdes |
| 6 | deitada de barriga para cima, patas abertas e rabo esticado |
| 7 | acenando com a pata e linhas de movimento |

## Verificação

Comandos executados:

```text
python -c "from pathlib import Path; p=Path('tools/art/pets_nina.py'); compile(p.read_text(encoding='utf-8'), str(p), 'exec'); print('syntax ok')"
python tools/art/pets_nina.py
```

Checagens programáticas realizadas sobre os PNGs finais:

- `pets.png`: `64x64 RGBA`; 16 células não vazias; em todas as linhas o quadro `2` é idêntico ao `0`, o `1` é diferente e começa 1 px mais alto, e o `3` é diferente (piscada).
- `nina.png`: `384x48 RGBA`; 8 células não vazias e distintas entre si; apenas os quadros `4` e `5` têm pixels semitransparentes (aura). Margens de 1-2 px preservadas nas laterais.
- `pets_nina_review.png`: `1584x576`, canto superior esquerdo `#1a1626`; todos os blocos `4x4` das duas regiões ampliadas são uniformes, confirmando escala `NEAREST` sem interpolação.
- Prévias ASCII de todas as células foram impressas para conferir silhuetas, olhos, listras, rabo, patas e efeitos sem depender de visualização de imagem.
- Nenhum `__pycache__` ou `.pyc` foi criado para o novo script.

Não foi feito commit e nada foi gravado fora do projeto. Nenhum outro arquivo foi alterado por esta tarefa.
