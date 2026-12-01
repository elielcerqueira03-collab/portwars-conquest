# Yohann — resultado da revisão visual

Correções aplicadas em `tools/art/heroes_hd/yohann.py` (nenhum arquivo de `src/`, `data/` ou `tools/art/hero_hd.py` foi tocado):

- **Black power:** volume desenhado direto na grade, com 12x10 px em `idle0` (x=9..20, y=2..11), borda irregular em degraus de 1 px e cachos em 2 tons (`#2C2026` / `#3D2E36`), com arco de brilho no topo-frente. O rosto de perfil continua visível à frente.
- **Cristal:** losango de 5x7 px em `idle0` (x=21..25, y=1..7), centro branco, sombra `#4FC3F7` e brilho `#9BE8FF`/`#E6FBFF`/`#FFFFFF`; halo de 1 px com `#9BE8FF` alpha 120 (28 px, x=20..26, y=0..8) aplicado após o contorno. Nos quadros `cast_*`, `atkA/atkB_strike` e `heavy_strike`, 3 faíscas soltas ligadas ao halo.
- **Cajado:** madeira lisa de 2 px, sempre `#5C3A20` na sombra e `#A0703F` na luz (tom alternado `#7E5430` zerado); braçadeira prateada `#C8F2FF` logo abaixo do cristal (2 px em `idle0`, 4 px nos quadros de magia/golpe). Comprimento do arco de gelo preservado em relação à versão anterior.
- **Preservados:** altura do corpo, casaco longo, gola, faixa/cachecol da equipe e rastro de gelo nos golpes. Ajuste apenas de enquadramento em `dead2` para não encostar na borda da célula.

Folha e pranchas regeradas com `python tools/art/hero_hd.py yohann`.

## Check

`python tools/art/heroes_hd/check_yohann.py` — **PASSOU**

| Item | Resultado |
| --- | --- |
| Altura do corpo vs. Elyel | `idle0`, `run1`, `atkA_strike`, `heavy_strike`: dH = +1 px (tolerância ±2) |
| Cores por quadro (sem rastro) | máx. 26 (`skid`), média 23,54 (teto 28) |
| Pixels soltos / quadros vazios | 0 / 0 |
| Bordas da célula | OK (nenhum corpo em x=0/x=31/y=0) |
| Equipes | 823 px diferentes por equipe; nenhuma cor fora da paleta da equipe |
| Contraste do corpo | 179,2 (mín. 120) |

Dúvidas: nenhuma.
