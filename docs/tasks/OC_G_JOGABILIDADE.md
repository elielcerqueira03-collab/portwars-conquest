# Tarefa G: jogabilidade e "game feel" (regras/simulação)

Leia antes: `docs/REVISAO_0.14.md` (seções 3.2 a 3.4) e `DEVELOPMENT.md`.
Projeto C++17/SDL2, simulação determinística de 30 Hz (`SIM_DT`) em `src/game/`. Ela roda no host e, para o herói local de um cliente LAN, uma predição simples roda em `src/net/session.cpp` (que você NÃO pode alterar).

## Arquivos que VOCÊ pode alterar
- `src/game/*`
- `data/balance.json`, `data/classes/*.json`, `data/units/units.json`, `data/structures/structures.json`
- `tests/tests.cpp`

## Arquivos PROIBIDOS
Outras duas tarefas mexem neles ao mesmo tempo:
- `src/ui/*`, `src/app.*`, `src/input/*`, `src/save/*`, `src/rendering/*`, `data/localization/*`;
- toda a rede: `src/net/*`, `src/game/snapshot.*`, `src/server/*`. Não altere estruturas `Snap*` nem o formato de pacotes.

Regras gerais:
- Não faça commit.
- Não grave fora da pasta do projeto.
- NÃO rode `scripts/build_windows.ps1` e não toque em `builds/windows`.
- Compile só com `powershell -ExecutionPolicy Bypass -File scripts\dev\build_to.ps1 -Out builds\oc_g`.

## Entregas

### 1. Dash universal
Todos os 8 heróis ganham um dash curto além das 5 habilidades.
- **Entrada:**
  - novo bit `BTN_DASH = 128` no enum de botões em `src/game/world.h` (os bits 1..64 já existem);
  - outra tarefa faz a entrada gerar esse bit (toque duplo no direcional ou Shift). Você só lê `h.input.buttons & BTN_DASH` com detecção de borda, igual às outras ações (`pressed()` em `combat.cpp`);
  - a direção é `h.input.mx` se diferente de 0; senão, `h.facing`.
- **Comportamento:**
  - duração de 0,16 s a ~300 px/s horizontal;
  - zera a queda (`vel.y = min(vel.y, 0)`) e funciona no chão e no ar (1 vez por pulo no ar, recarregando ao tocar o chão);
  - recarga de 0,9 s;
  - invulnerabilidade a golpes nos primeiros 0,10 s (use um campo próprio, ex. `dashIframes`; NÃO reaproveite `invuln`, que é a proteção de renascimento e pode ter outro uso no HUD).
- **Cancelamento:** o dash cancela a **recuperação** (não o startup nem o active) de qualquer habilidade. Bloqueado enquanto `stun`, `freeze` ou `hitstop`.
- **Valores no JSON:** em `data/balance.json`, bloco novo `"dash": { "speed": 300, "time": 0.16, "iframes": 0.10, "cooldown": 0.9, "airDashes": 1 }`, lido em `balance.cpp` com padrões no `balance.h`.
- **Evento:** emitir um evento novo `EV_DASH` no início do dash, com `a` = slot e `b` = 1 se no ar. Acrescente-o **no final** do enum `EventType`, depois de `EV_SLASH`, sem mudar a ordem dos existentes. A tarefa de visual vai desenhar o efeito.
- **Estado no `Hero`:** `dashTime`, `dashCd`, `dashIframes`, `airDashLeft`. Zerar em `heroDie` e no renascimento.
- **Bots** (`bot.cpp`):
  - usam o dash para fugir de golpe a menos de 40 px quando com pouca vida (<35%);
  - usam o dash para fechar distância quando o alvo está a 60-140 px na mesma altura;
  - na dificuldade Fácil, metade da frequência.

### 2. Pulo com peso (`physics.cpp` + `balance.json`)
- Gravidade maior na queda: `fallGravityMult` 1,7 aplicado quando `vel.y > 0`.
- Ápice suave: com o pulo segurado e `|vel.y| < 40`, gravidade × 0,55 (`apexGravityMult`).
- `maxFall` de 420 para 520.
- Recalcule o `jump` das classes, se preciso, para que a **altura máxima** do pulo continue a mesma de hoje (±5%). Escreva a conta no relatório; plataformas dos mapas dependem dela. O teste `movement_jump_gravity` deve continuar passando: ajuste o teste só se a mudança for intencional e explique.
- O pulo engolido durante golpes pesados (`mult > 0.2` na linha ~201): o jump buffer não pode vencer enquanto o herói está numa ação com `moveMult` baixo. Guarde o pedido e pule no primeiro passo em que `mult > 0.2`, desde que dentro de 0,25 s.
- Descer da plataforma de mão única: hoje qualquer "baixo" derruba. Passe a exigir **baixo + pulo**, ou **baixo segurado por 0,2 s**. Some um campo de contador no `Body` ou `Hero`.

### 3. Hitstun x controle
- `DmgInfo.stun` até 0,25 s é **hitstun leve**: atordoa, mas NÃO liga `stunImmune` e não é bloqueado por ela. Ainda vale o teto `maxStun`.
- Stun acima de 0,25 s e freeze são **controle pesado**: usam e respeitam `stunImmune`, como hoje.
- Manter o teste `stun_lock_prevented` passando (ele usa stun 1,0 s).
- O conserto da fase 1 em `damageHero` (`immune` lido uma vez, freeze antes do stun) deve ser preservado.

### 4. Hitstop simétrico
- Hoje o atacante para 0,05/0,08 s e a vítima de 0,035 a 0,12 s. Unifique: os dois param o mesmo tempo, `clamp(0.045 + dano*0.0015, 0.045, 0.09)`; crítico +0,02; golpe que mata, 0,12.
- Acertar estrutura também dá 0,03 s ao atacante (hoje não dá nada: veja `combat.cpp` perto da linha 368, onde o laço de estruturas vem depois).

### 5. Cancelamentos
- Uma habilidade (`AB_SKILL1`, `AB_SKILL2`, `AB_SPECIAL`) pode cancelar a **recuperação** do ataque básico (`AB_BASIC`), se estiver fora de recarga.
- O spin (`AbKind::Spin`): nos acertos intermediários, knockback × 0,25; só o último acerto empurra forte. Hoje o empurrão tira o alvo da área e o dano se perde.

### 6. Balanceamento (`data/classes/*.json`)
Meta: DPS do básico e vida efetiva mais próximos (tabela na seção 3.3 da revisão).
- Brunor, Pedragon e Elyel: cerca de −12% de dano do básico (campo `damage` da habilidade `basic` ou `attack` da classe; escolha um e explique).
- Yohann, Carolyna e Vithur: cerca de +12% de dano, ou +8 de velocidade.
- Elyel: o slam (`skill1`) passa de 4 s para 5,5 s de recarga.
- Danyel: torreta com duração menor que a recarga (para não manter duas ao mesmo tempo): duração 12 s, recarga 14 s.
- Antes e depois, rode `python scripts/measure_balance.py --exe builds/oc_g/portwars_headless.exe --maps vale,floresta,ruinas --seeds 1-5` (veja `--help`). Escreva os dois resultados no relatório. Se a taxa de vitória por núcleo despencar (< 8 de 15), reajuste.

### 7. Mecanismo de virada
Bandeiras são permanentes hoje (`sim.cpp`, procure `flagCapturable` e o comentário "permanente").
- A partir dos 8 min de partida (`comebackAfter` 480 em `balance.json`), a equipe com MENOS bandeiras pode retomar uma bandeira inimiga adjacente ao seu território.
- O tempo de captura é o normal.
- Mantenha a regra de sequência (só a próxima a partir do próprio território).
- Emita `EV_NEUTRAL` como hoje ao neutralizar.
- Escreva um teste.

### 8. Bots: correções da revisão
- **Alvo:** prioridade para herói com pouca vida (peso `hp/maxHp`) dentro de 160 px, não só o mais perto.
- **Projéteis:** reagir a projétil inimigo vindo na direção do bot a < 80 px: pular ou usar o dash/esquiva, com chance conforme a dificuldade.
- **Bloqueio:** não bloquear parado de costas; virar para o atacante antes.
- **Portão protegido:** não atacar portão inimigo enquanto `w.time < fortifyUntil`, salvo se não houver outro alvo.
- **Pisão do Colosso:** no Fácil, também fugir (hoje exige `abilityRate >= 0.6`).

## Testes
- Todos os 46 de `builds\oc_g\pwtests.exe --data .` devem passar.
- Acrescente testes para:
  - dash (distância, i-frames, recarga, dash aéreo único);
  - queda mais rápida que subida;
  - hitstun leve sem imunidade;
  - spin multiacerto;
  - virada de bandeira.

## Relatório
Escreva `docs/tasks/OC_G_RESULTADO.md` com:
- o que mudou, arquivo por arquivo;
- as contas do pulo;
- os números de balanceamento antes e depois;
- o resultado dos testes;
- o que não deu para fazer.
