# Progresso da arte (2026-11-28)

## Entregue

- Novo gerador determinístico e idempotente em `tools/art/generate_art.py`. Ele recria toda a arte do zero com Python, Pillow e NumPy, sem dependências externas de imagem.
- Novo validador em `tools/art/validate_assets.py`.
- Sprites, fundos, ícones, retratos, emblemas e metadados reescritos em `assets/`.
- Pranchas de revisão geradas em `art_review/`: `art_direction_board.png`, `hero_roster.png`, `tileset_review.png` e `animation_review.png`.
- Capturas reais do jogo em `art_review/after/` (menu, 7 seleções, 7 partidas, 3 mapas e 4 reinos), com janela lógica forçada a `640x480`.
- Pranchas finais `art_review/before_after.png`, `art_review/after/selection_sheet.png` e `art_review/after/gameplay_sheet.png`, geradas por `tools/art/make_review_sheets.py`.
- Documentação de direção, licenças e progresso em `docs/` e `licenses/ORIGINAL_ART.txt`.
- `assets/fonts/font.png` e `assets/fonts/font.json` foram preservados.
- `tools/gen_assets.py` foi lido como referência, mas não foi executado.

## Comandos executados

```bat
python tools/art/generate_art.py
python tools/art/validate_assets.py
python tools/art/make_review_sheets.py
```

Saída final do validador:

```text
Validação concluída: layouts, metadados, fundos, ícones e pranchas OK.
```

Comandos de captura usados no executável final:

```bat
portwarsconquest.exe --screen title --screenshot art_review\after\menu.png
portwarsconquest.exe --screen setup --hero 0 --screenshot art_review\after\selection_elyel.png
portwarsconquest.exe --demo castle --map vale --hero 0 --screenshot art_review\after\gameplay_elyel.png
portwarsconquest.exe --demo castle --map floresta --hero 1 --screenshot art_review\after\map_floresta.png
portwarsconquest.exe --demo ffa --map ruinas --hero 2 --screenshot art_review\after\map_ruinas.png
```

## Verificações automáticas

- Dimensões exatas de todos os sprites, fundos, ícones e pranchas.
- Nenhuma célula de sprite, tile, bandeira, projétil, efeito ou ícone vazia.
- Fundo `0` opaco; fundos `1-3` com transparência.
- Cores de identidade fixas por herói em todos os quadros e equipes: pele de Yohann `#865539`, pele de Brunor `#4D3025`, tatuagens de Pedragon `#263A6B` e black power de Yohann `#100D16`.
- Metadados com 7 heróis, 18 quadros por herói, 5 habilidades, slots de retrato e slots de habilidade.
- Índice de ícones compatível com `src/rendering/gfx.h` e com o cálculo `idx % 16` usado em `src/rendering/gfx.cpp`.

## Correções feitas durante a execução

- O caminho raiz do gerador e do validador foi corrigido para o diretório do projeto, evitando saída acidental em `tools/assets` e `tools/art_review`.
- Foi adicionado o atalho `Pix.put` usado pelas primitivas de desenho.
- A lista de glifos genéricos foi completada para cobrir os 64 primeiros slots.
- `icons.png` foi ajustado para `256x128`, necessário para acomodar 128 slots de `16x16` com 16 colunas.
- O ponto de amostragem da pele de Yohann no validador foi movido para fora da área do cabelo.

## Pendente

- Revisão visual humana das pranchas de `art_review/` e do jogo em execução. Este modelo não consegue visualizar imagens; portanto, não afirma que a aparência final foi inspecionada olho a olho.
- Capturas de captura de bandeira e efeitos de habilidades/supremas em estados determinísticos; as capturas atuais mostram combate, tropas, castelos e os 7 heróis em partida.
- Nenhum commit ou push foi feito.
