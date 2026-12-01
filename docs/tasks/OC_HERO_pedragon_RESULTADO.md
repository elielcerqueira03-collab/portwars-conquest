# Pedragon — resultado

## O que foi feito
- Criado `tools/art/heroes_hd/pedragon.py`: `parts(p, team)`, `extra_ramps(team)`, `tweak_poses(P)`, `frame_override(name, P, team)` e `render_ped()` (cópia adaptada de `render()`, sem tocar no gerador).
- Esqueleto, quadril/ombros/cabeça e poses iguais aos do Elyel; ombros alargados, elmo reto com listra dourada, fenda T com olho azul, ombreiras grandes, escudo retangular com borda dourada e centro da equipe, martelo de cabeça quadrada com faixa dourada.
- Paleta própria (aço claro, dourado, couro, malha escura), rim `#5B6B8C`, contorno `#3A2414` na cabeça do martelo, arcos com as cores do Pedragon (quantizados em 3 tons) e 7 px de poeira/pedra no `heavy_strike`.
- Gerados `assets/sprites/heroes_v3/pedragon.png` e os 4 pranchas em `art_review/hero_hd/pedragon_*`.
- Criado `tools/art/heroes_hd/check_pedragon.py`; `python tools/art/heroes_hd/check_pedragon.py` termina com `RESULTADO: PASS`.

## Números do check
| quadro | corpo pedragon (h x l) | corpo Elyel (h x l) | caixa cheia pedragon |
|---|---|---|---|
| idle0 | 27 x 15 | 27 x 16 | y 5..31, x 8..31 |
| run1 | 27 x 16 | 27 x 17 | y 5..31, x 7..31 |
| atkA_strike | 27 x 18 | 27 x 18 | y 5..31, x 4..31 |
| heavy_strike | 24 x 19 | 24 x 19 | y 8..31, x 3..31 |

- Cores por quadro: máx. **19**, média **16,4** (48 quadros x 4 equipes; meta ~20, teto 28).
- Pixels soltos: **0**. Quadros vazios: **0**. Corpo na borda da célula: **0**.
- Equipes: **0** divergências de silhueta/cor fora das cores de equipe; cor da equipe presente em todos os quadros.
- Contraste do corpo: luminância **24 a 245**, delta **221** (mínimo 120).

## Dúvidas
- Nenhuma pendente. O check isola arma/arco/poeira por re-render do mesmo quadro (as cores de aço/dourado são compartilhadas com o corpo) e confirma que o re-render é idêntico à folha gravada.
- A largura da caixa cheia inclui martelo/arco; o critério rígido (±2 px) foi aplicado à altura do corpo, como pedido.
