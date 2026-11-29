# Resultado - Tarefa E (nova heroína: Carolyna)

Concluído. Carolyna foi adicionada como a 8ª heroína jogável, com identidade de lanceira ágil e o kit pedido: estocada longa em combo de três (`Melee`), investida (`Dash`), giro (`Spin`), chuva de dardos (`Rain`) e esquiva (`Dodge`).

## Identidade e arte

- Mulher de pele clara, cabelo preto preso em rabo alto que balança nas animações, sardas rosadas no rosto e olhos escuros.
- Lança longa com ponta de aço, detalhes em prata e fita/estandarte curto em coral `#ff6f91`.
- Armadura leve de couro com ombreiras prateadas e cinto coral.
- Título: “A Lança do Vento”.
- Paleta:`#5A3548`, `#C45878`, `#FF6F91`, `#D9D9E2`.

## Integração

- `src/game/balance.h`: `CL_CAROLYNA` adicionado ao fim do enum, antes de `CL_COUNT`.
- `src/game/balance.cpp`: `kClassIds` e `heroKey()` atualizados com `carolyna`/`class.carolyna`.
- `data/classes/carolyna.json`: criado no mesmo formato de `leonhart.json`, com 95 HP, 18 de ataque, 94 de velocidade, 10 de defesa e as cinco habilidades pedidas.
- `data/localization/pt_BR.json` e `data/localization/en.json`: nome, título, história, habilidades e crédito de Carolyna (`hero.title.7`, `hero.skill.7.*`, `cred.lord.7`).
- `src/ui/hud.cpp` e `src/ui/menus.cpp`: grade e lista de escolha com 8 heróis, em 2 linhas de 4; créditos incluem o 8º herói.
- `src/rendering/gfx.cpp`: cor de Carolyna adicionada à paleta de heróis.
- Bots e net: nenhuma alteração foi necessária; o fluxo existente itera por `CL_COUNT`, então Carolyna é selecionável/controlável como as demais.
- Nenhuma mudança foi feita nos arquivos reservados à tarefa paralela (`src/game/sim.cpp`, `src/game/world.h`, `src/game/jungle.cpp`, `src/rendering/world_render.*`, `src/rendering/fx_*`, `src/rendering/particles.*`).

## Folhas e review

| Arquivo | Resultado |
| --- | --- |
| `assets/sprites/heroes.png` | 18x32 células de 24x24, 4 equipes x 8 heróis |
| `assets/heroes/carolyna/portrait.png` | retrato gerado |
| `assets/heroes/carolyna/emblem.png` | emblema gerado com glifo de lança |
| `assets/sprites/icons.png` | 128 ícones; `IC_HERO7` em 71 e `IC_AB7_0..4` em 107-111 |
| `assets/sprites/heroes32.png` | 48x32 células de 32x32, 4 equipes x 8 heróis |
| `art_review/carolyna.png` | prancha com os 48 quadros de Carolyna nas 4 equipes, ampliada 3x (4608x384) |
| `art_review/hero_roster.png`, `art_review/animation_review.png`, `art_review/art_direction_board.png` | regeradas com 8 heróis por equipe |

`assets/manifest.json` foi regenerado com `heroRows: ["equipe*8+heroi", 8]`, 8 retratos, 8 linhas de habilidades e 128 ícones.

## Ferramentas e testes

- `tools/gen_assets.py`: lista de heróis, cores, ícones e manifesto atualizados para 8 heróis.
- `tools/art/generate_art.py`: nova entrada em `HEROES`, paleta, atributos, habilidades, glifos `wind`/`plume`, desenho de cabeça/tronco/arma e folhas com 8 heróis por equipe.
- `tools/art/hero_anim.py`: 32 linhas, pele/efeitos/pose de vitória de Carolyna, rabo e sardas, cálculo de linha `equipe*8+heroi`; folha final `(1536, 1024)`, 48 quadros, 4 equipes.
- `tools/art/validate_assets.py`: tamanhos esperados e checagem de identidade por equipe atualizados para 8 heróis.
- `tools/art/ui_art.py` e `tools/art/make_review_sheets.py`: seleção/reviews com 8 heróis.
- `tests/tests.cpp`: `CL_COUNT == 8`, stats e tipos de habilidades de Carolyna, ícones do manifesto e `MAX_TEAMS == 4 && CL_COUNT == 8`.
- Corrigido o erro transitório `SyntaxError: 'elif' block follows an 'else' block` em `tools/art/generate_art.py`.

## Verificação

Comandos executados:

```text
python -m py_compile tools/art/generate_art.py tools/art/hero_anim.py tools/art/validate_assets.py tools/gen_assets.py
python tools/art/generate_art.py
python tools/art/hero_anim.py
python tools/art/validate_assets.py
powershell -ExecutionPolicy Bypass -File scripts\dev\build_to.ps1 -Out builds\oc_e
builds\oc_e\pwtests.exe
```

Resultados:

- `py_compile`: OK.
- `validate_assets.py`: `Validação concluída: layouts, metadados, fundos, ícones e pranchas OK.`
- `hero_anim.py`: `sheet: (1536, 1024) cells: 48 x 32`, `heroes: 8 frames: 48 teams: 4`, `errors: 0`; clip máximo de Carolyna reduzido de 51 px para 21 px ao ajustar lança e rabo.
- Build: concluído.
- Testes: `Aprovados: 41  Reprovados: 0`.

Não foi feito commit e nada foi gravado fora do projeto.
