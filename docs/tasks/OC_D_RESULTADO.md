# Resultado - Tarefa D (quadros extras de animação dos heróis)

Concluído. A folha `assets/sprites/heroes32.png` agora tem **48 colunas x 28 linhas (1536x896)**. As colunas 0-40 permanecem intactas na ordem original; as sete colunas novas foram acrescentadas no fim:

| Coluna | Quadro | Conteúdo |
| ---: | --- | --- |
| 41 | `prejump` | agachamento fundo, braço atrás visível, capa recolhida assentando no chão |
| 42 | `skid` | corpo inclinado para trás, pé dianteiro travado, braços abertos, poeira e riscos no solo |
| 43 | `turn` | corpo comprimido em 3/4, ombro e segundo olho do lado afastado, arco de giro |
| 44 | `runstart` | primeira passada inclinada para frente, perna de trás estendida, linhas de velocidade |
| 45 | `respawn0` | ajoelhado e cabisbaixo, silhueta levemente esmaecida, joelheiras e partículas fracas (a luz é do jogo) |
| 46 | `respawn1` | em pé, arma/punho erguido, faíscas subindo |
| 47 | `victory` | pose de vitória específica de cada herói |

## Identidade por herói

- **Elyel**: espada erguida quase vertical com halo violeta de eclipse e brilho dourado na guarda.
- **Yohann**: cajado de cristal no alto, com `glow` máximo e flocos ciano/branco ao redor.
- **Pedragon**: martelo levantado com escudo monumental frontal e faíscas douradas das runas.
- **Leonhart**: espada real vertical e coroa reluzente.
- **Brunor**: dois machados erguidos, com brasas laranjas nos gumes.
- **Vithur**: capuz, duas adagas cruzadas e pontos esmeralda.
- **Danyel**: besta elevada, lentes ciano e centelhas de engenharia.

## Implementação

- `tools/art/hero_anim.py`: `COLS=48`, novos nomes em `FRAMES`, poses em `POSES`, pose por herói em `VICTORY_POSES`, cor de pele por herói em `SKIN`, seleção de pose base em `pose_base()`, compressão horizontal em `squeeze_x()` e efeitos próprios em `draw_new_fx()`. `build_sheet()` agora propaga o atraso da capa com o herói correto.
- `assets/sprites/heroes32.png`: gerado novamente com 48x28.
- `art_review/heroes32_review.png`: gerado novamente para a equipe 0, com os 48 quadros rotulados (4692x696).
- `docs/tasks/OC_D_RESULTADO.md`: este relatório.

## Verificação

Comando executado: `python tools/art/hero_anim.py`.

- `sheet: (1536, 896) cells: 48 x 28`
- `heroes: 7 frames: 48 teams: 4`
- `errors: 0`
- Validação adicional: pés em `y=31` em todos os quadros novos (inclusive `respawn0`), centro de massa entre `x=13` e `x=19` nos quadros novos exceto `respawn0`, clip máximo igual ao da folha anterior (18 px).
- `python -m py_compile tools/art/hero_anim.py` passou; o `.pyc` gerado pela checagem foi removido.

Nenhum commit foi feito e nenhum arquivo fora do projeto foi gravado.
