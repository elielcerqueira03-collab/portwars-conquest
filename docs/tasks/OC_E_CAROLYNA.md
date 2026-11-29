# Tarefa E - Nova heroina: Carolyna

Crie a 8a heroina jogavel, **Carolyna**: mulher, pele clara, cabelo PRETO (longo, preso em rabo alto que
balanca nas animacoes), **sardas** no rosto (1-2 pixels mais escuros/rosados nas bochechas quando o rosto
aparecer de frente/perfil), olhos escuros. Identidade propria, coerente com os outros 7 herois.
Papel: **lanceira agil** ("A Lanca do Vento"): lanca longa com ponta de aco e fita/estandarte curto na cor de
destaque (sugestao de destaque: rosa-coral #ff6f91 com detalhes em prata), armadura leve de couro + ombreira.
Kit (crie `data/classes/carolyna.json` no MESMO formato de `data/classes/leonhart.json`, balanceado com os outros):
- basic: estocada longa (kind melee, caixa larga e baixa, combo 3);
- skill1: investida com a lanca (kind dash);
- skill2: giro da lanca (kind spin);
- special: chuva de lancas/dardos de vento (kind rain, use um projetil existente);
- defense: esquiva (kind dodge), como herois ageis.

## Integracao (o jogo deve funcionar completo com 8 herois)
- `src/game/balance.h/.cpp`: `CL_CAROLYNA` no fim do enum (antes de `CL_COUNT`), `kClassIds`, chave
  `class.carolyna`. Procure TODO uso que assume 7 herois (`CL_COUNT`, `* 7`, `7 *`, `% 7`, `kClassKeys`,
  listas fixas de 7 em `src/ui/*`, `src/net/*`, `src/game/bot.cpp`, `tools/`, `tests/`) e ajuste.
- Localizacao (`data/localization/pt_BR.json` e `en.json`): nome, titulo (`hero.title.7`), descricao,
  nomes/descricoes das habilidades, no mesmo padrao dos outros herois.
- Arte (TODAS as folhas, mantendo o estilo e o layout existentes, agora com 8 herois por equipe):
  - `tools/art/generate_art.py`: entrada nova em `HEROES` (paleta, atributos, habilidades/glyphs) e desenho
    dela nas funcoes de cabeca/tronco/arma (cabelo preto com rabo, sardas, lanca). Regere
    `assets/sprites/heroes.png` (24x24), `assets/heroes/carolyna/portrait.png` e `emblem.png`, e os icones
    (`assets/sprites/icons.png`: IC_HERO0+7 e as 5 habilidades em IC_AB0 + 7*5 .. +4; ha espaco na folha).
  - `tools/art/hero_anim.py`: deve gerar 28->32 linhas (4 equipes x 8 herois) em `assets/sprites/heroes32.png`,
    com os 48 quadros dela no mesmo padrao dos outros (o jogo ja calcula a linha como equipe*CL_COUNT+heroi).
  - `tools/art/validate_assets.py`: atualize os tamanhos esperados.
- Menus/HUD: a grade de escolha de heroi (menus e `drawRespawn` em `src/ui/hud.cpp`) deve mostrar 8 herois
  bem distribuidos (ex.: 2 linhas de 4).
- Bots: devem poder usar a Carolyna normalmente (confira `src/game/bot.cpp`).

## Regras
- NAO altere: `src/game/sim.cpp`, `src/game/world.h`, `src/game/jungle.cpp`, `src/rendering/world_render.*`,
  `src/rendering/fx_*`, `src/rendering/particles.*` (outra tarefa esta mexendo neles). Se precisar mudar algo
  la, descreva no resultado em vez de mudar.
- Nao faca commit, nao grave fora do projeto, NAO rode `scripts/build_windows.ps1`.
- Compile com `powershell -ExecutionPolicy Bypass -File scripts\dev\build_to.ps1 -Out builds\oc_e` e rode
  `builds\oc_e\pwtests.exe` (todos os testes devem passar).
- Gere `art_review/carolyna.png` (heroi nos 48 quadros das 4 equipes, ampliado 3x) e escreva
  `docs/tasks/OC_E_RESULTADO.md`.
