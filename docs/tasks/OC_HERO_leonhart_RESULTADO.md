# Leonhart — resultado (OC_HEROIS_LOTE1)

## Feito
- Criado `tools/art/heroes_hd/leonhart.py` com `parts(p, team)`, rampas extras, lutas de cor (`RIM_STEEL`, `RIM_CAPE`, `BLADE_OUT`, `EYE_LEAK`, `SLASH_*`) e espada própria com lâmina clara, guarda larga e pomo dourados.
- Mesma geometria de quadril/ombros/cabeça e mesmas poses do Elyel: armadura dourada com brasão de leão, capa vermelha com forro da equipe, juba laranja-dourada, elmo com coroa de 4 pontas e joias vermelhas, visor vermelho claro.
- Arcos de golpe dourados gerados pelo `slash_arc` do `hero_hd.py`, sem alterar o gerador.
- Criado `tools/art/heroes_hd/check_leonhart.py` e gerados:
  - `assets/sprites/heroes_v3/leonhart.png` (1536x128, 48 quadros x 4 equipes);
  - `art_review/hero_hd/leonhart_{review,todos,ingame_sim,teste_fundos}.png`.

## Check numérico final (todos PASS)
- Quadros vazios: 0 de 192. Pixels soltos: 0.
- Cores por quadro (paleta do herói + arco): máx 23, média 21,4, faixa 17-23 (meta ~20, limite 28). Brutas com transparência/rastro: máx 51, média 22,6.
- Caixa ocupada vs Elyel (linha 0), corpo sem lâmina/rastro:
  - idle0 23x30 vs 23x30 (0, 0);
  - run1 28x30 vs 28x30 (0, 0);
  - atkA_strike 27x30 vs 27x30 (0, 0);
  - heavy_strike 28x26 vs 28x27 (-1 altura, 0 largura);
  - pior desvio de altura: 1 px (limite ±2).
- Corpo sem encostar nas bordas laterais/topo da célula; pés na linha 31 como o Elyel.
- Contraste de luminância do corpo: 237,4 / 237,4 / 237,4 / 239,3 (mínimo exigido: 120).
- 4 equipes: silhueta idêntica, só cores de time mudam; faixa de time visível em todos os quadros (mínimo 4 px).

## Dúvidas
- Não houve inspeção visual (conforme a regra); a validação foi apenas numérica.
- Pixels semitransparentes do rastro produzem cores misturadas além da paleta (51 brutas no pior quadro); o Elyel tem o mesmo comportamento (55), então a contagem oficial considera só cores da paleta declarada.
- Em `dead1` e `respawn0` a lâmina fica fora da célula porque os ângulos vêm das poses compartilhadas; não alterei as poses para não afetar os outros heróis.
- A caixa foi medida excluindo as cores da lâmina e do arco nos dois heróis, para comparação justa.

Não alterei `tools/art/hero_hd.py`, `src/` nem `data/`; não fiz commit.

## Rodada 2 — revisão visual (sem pedir confirmação)

Correções aplicadas em `tools/art/heroes_hd/leonhart.py` a partir do relato visual:

- **Ouro demais:** coxas/pernas passaram para couro (`#2A1A10 #4A2E1A #6B4528`); grevas, botas e braços para bronze/ouro escuro (`#3B2511 #7A5322 #B98830`). O ouro claro (`#E5BC57 #FFE7A1 #FFF8DC`) ficou restrito a peitoral, ombreiras, elmo/coroa e guarda da espada. Nova faixa de sombra (`#7A5322`) separa o peitoral do cinto de couro de 1 px com fivela dourada.
- **Juba:** tufos em pontas de chama (`#5A2A0E #9A4F17 #D08A2A #F2B648`) desenhados na grade, 2-3 px fora da silhueta do elmo, por cima da capa e em volta da nuca/laterais; presentes nos 48 quadros.
- **Cor da equipe:** tabardo/faixa de 3-4 px (`TEAM[team]`) caindo do cinto até a coxa, mais forro de 1-2 px na barra da capa.
- **Mantidos:** coroa de 4 pontas com joias vermelhas, visor vermelho, capa vermelha, lâmina clara com guarda dourada e altura do corpo.
- `tools/art/heroes_hd/check_leonhart.py` ganhou checagens para juba, tabardo/forro e ausência de ouro claro abaixo da cintura.

Regerei com `python tools/art/hero_hd.py leonhart` e rodei o check — **todos PASS**:

- Quadros vazios: 0 de 192. Pixels soltos: 0.
- Cores por quadro (paleta do herói + arco): máx 24, média 22,1, faixa 16-24 (meta ~20, limite 28). Brutas com rastro: máx 60, média 26,3.
- Caixa ocupada vs Elyel (sem lâmina/rastro): idle0 23x30 vs 23x30; run1 28x30 vs 28x30; atkA_strike 27x30 vs 27x30; heavy_strike 28x26 vs 28x27. Pior desvio de altura: 1 px (limite ±2).
- Contraste de luminância: 237,4 / 237,4 / 237,4 / 239,3 (mínimo 120).
- 4 equipes: silhueta idêntica, só cores de time mudam.
- Juba: mínimo 37 px por quadro (48 quadros). Cor da equipe: mínimo 8 px por quadro; forro na barra da capa em 46 de 48 quadros (ausente só em `roll2` e `respawn0`, onde a capa gira/fica bem curta). Ouro claro abaixo da cintura: 0 px.

Dúvidas desta rodada: a validação continua numérica (não enxergo as imagens); as correções seguiram o relato visual recebido. Nos quadros `roll*` e `dead2` o corpo é girado pelo gerador, então a checagem de "ouro claro abaixo da cintura" ignora esses quadros para não confundir elmo/peitoral rotacionados com pernas.

Não alterei `tools/art/hero_hd.py`, `src/`, `data/` nem a arte dos outros heróis; não fiz commit.
