# DEVELOPMENT: etapas, decisões e estado real

Última atualização: 2026-11-29, versão 0.14.0 (combate com impacto, heróis reanimados, HUD neon; ver CHANGELOG.md).


## Ambiente usado

| Ferramenta | Uso |
|---|---|
| Windows 11, Visual Studio 2019 Build Tools (MSVC 14.29), CMake 3.20 + Ninja | build Windows x64 |
| Zig 0.13.0 | compilação cruzada aarch64 e x86_64 Linux, glibc 2.28 |
| SDL2 2.32.10, SDL2_image 2.8.12, SDL2_mixer 2.8.2 (pacotes VC oficiais), ENet 1.3.18 (fonte) | bibliotecas |
| Python + Pillow + NumPy | geradores de arte e mapas, proxy de rede, scripts de teste e empacotamento |

**Não havia R36S, WSL nem Docker disponíveis.** O executável ARM64 foi compilado e inspecionado (ELF aarch64, glibc ≤ 2.27, dependências SDL2 do sistema), mas **não foi executado em aparelho físico**.

## Etapas cumpridas

1. **Fundação:**
   - CMake e a biblioteca `pwcore`, sem SDL;
   - JSON, log, caminhos, idiomas, dados de balanceamento e mapas com grafo de navegação.
2. **Rede (feita junto com a simulação, sem adiar):**
   - ENet com servidor autoritativo, lobby, descoberta por broadcast e IP manual;
   - snapshots a 15 Hz, entradas com sequência, predição, reconciliação e interpolação;
   - reconexão por token e aviso de queda do host;
   - porta mestre online para status/criação de salas e servidor dedicado com até 32 salas.

3. **Jogabilidade:**
   - física de plataforma com coyote time e jump buffer, 7 heróis com 5 ações cada;
   - dano, bloqueio, crítico, atordoamento com imunidade, morte e renascimento com troca de classe e escolha de ponto;
   - captura de bandeiras, castelos (portão, torres, núcleo) e vitória por núcleo, por pontos ou por morte súbita.
4. **Estratégia:** economia de ouro e suprimentos com mecanismos para quem está atrás, 6 tropas com IA por função, 4 ordens, 8 fortificações com regras de território, reparo, cerco e bots com 3 dificuldades.
5. **Conteúdo:**
   - `tools/art/generate_art.py`: sprites de 7 heróis × 4 equipes × 18 quadros, retratos, emblemas, 35 ícones de habilidade, 6 tropas, 12 estruturas × 3 estados, tiles de 3 temas, fundos em 4 camadas e decoração;
   - `tools/gen_assets.py`: fonte com acentos, 30 sons e 2 trilhas;
   - `tools/make_maps.py`: 3 mapas;
   - textos em pt_BR e en.
6. **Cliente:**
   - telas de título, menus, configuração de partida, LAN (criar, buscar, IP, nome), lobby, partida, resultados, treino, tutorial, estatísticas, configurações, remapeamento e créditos;
   - HUD, menu radial, placar e mapa tático.
7. **Portabilidade:** Windows (MSVC), Linux x64 e ARM64 (Zig com stubs das SDL2), pacote PortMaster (`scripts/package.py`) e pacote do servidor ARM64 (`scripts/server/package_server.py`).
8. **Qualidade:** 38 testes automatizados, 9 cenários de LAN com processos reais e proxy de latência e perda, 2 cenários online com servidor + 3 clientes, medições de desempenho e RAM. Veja `docs/TESTES.md`.


## Decisões principais

- **Motor próprio em C++17 + SDL2**, como pede a especificação. Fica leve (binário de 0,8 MB) e tem controle total do laço de 30 Hz. Engines genéricas foram descartadas pelo peso no RK3326.
- **Host também no modo offline.** Partida local e LAN usam o mesmo código (`HostSession`), o que reduz a quantidade de bugs que só aparecem em rede.
- **Servidor online sem SDL reaproveita o host.** `portwars_server` cria vários `HostSession` dedicados (`localSlot=-1`) e usa a mesma simulação/lobby do cliente; a sala sobrevive à saída do criador e transfere a propriedade para outro humano.

- **Snapshot completo em vez de delta.** O tamanho medido fica entre 0,7 e 1,5 KB a 15 Hz (no máximo uns 25 KB/s por cliente), suficiente para Wi-Fi e muito mais simples e robusto contra perda. A compressão por delta fica como otimização futura.
- **Stubs das SDL2 para linkar sem sysroot.** O binário usa as SDL2 do firmware, que o ArkOS e o PortMaster já trazem. A libc++ vai embutida, sem conflito com a libstdc++ do sistema.
- **Assets por código (CC0):** nenhuma API de imagem nem asset de terceiros; arte visual reproduzível com `python tools/art/generate_art.py` e áudio/música com `python tools/gen_assets.py`.
- **Renascimento avançado ligado nos 3 mapas** (renascer em bandeira própria). Sem isso, os atacantes caminhavam 25 s até a frente e nenhuma partida terminava por núcleo.

## Balanceamento: observações reais

Medido em partidas só de bots (`portwars_headless --headless-local`), 15 min, sementes 1 a 5:

- **Ruínas (todos contra todos):** núcleos destruídos com frequência, e algumas partidas terminam antes do tempo.
- **Vale e Floresta (2 equipes):** bots de mesma força costumam chegar ao fim do tempo e decidir **por pontos** (núcleo, portões, bandeiras), como a especificação prevê. Algumas terminam por núcleo (Floresta, semente 2, em 363 s).
- **Ajustes já feitos:** impulso territorial (+10% de dano por bandeira de vantagem), ondas maiores a cada 5 minutos, cerco extra nas ondas após 8 minutos, tropas que não recuam em cerco, reparo mais caro e torres do castelo um pouco mais fracas.
- **Pendente:** calibrar com pessoas jogando. Os valores estão em `data/*.json` e não exigem recompilar, mas o host e os clientes precisam usar os mesmos arquivos (verificação por hash).

## Limitações conhecidas

- **Sem teste em hardware.** Falta conferir no R36S:
  - FPS real (meta de 60, com opção de 30);
  - mapeamento dos botões pelo `SDL_GAMECONTROLLERCONFIG` do PortMaster (há remapeamento no menu);
  - áudio;
  - Wi-Fi com adaptador USB.
- O build Linux x64 também **não foi executado**, pois não havia Linux disponível.
- O `portwars_server` foi validado em loopback no Windows; o deploy na Oracle Cloud (VM, systemd, firewall e teste externo) ainda não foi executado por falta de acesso/credenciais.

- **Migração de host na LAN comum** não foi implementada: se o anfitrião jogador sair, os clientes voltam ao menu, como a especificação aceita. No servidor dedicado, a propriedade da sala é transferida e o `HostSession` continua rodando.

- **Visibilidade:** a regra "sem revelar inimigos" vale só para o minimapa. Na tela principal, tudo que está no campo de visão aparece.
- Os nomes dos botões (A/B/X/Y) seguem a convenção posicional do SDL GameController e podem aparecer trocados em alguns firmwares. Basta remapear em Configurações → Controles.
- A trilha sonora tem 2 temas curtos em loop (título e batalha); vitória e derrota são jingles.
- Os modos Cooperativo e Treinamento usam os mapas de 2 equipes.

## Como continuar

1. Testar no R36S: instalar o zip, abrir com `--fps` (ou ligar no código) e anotar o FPS em partidas de 4 jogadores com 48 tropas.
2. Testar a LAN entre dois R36S: `portwars_headless --headless-host --wait 1` em um e `--headless-client --discover` no outro, depois pelo jogo normal.
3. Ajustar o balanceamento com pessoas em `data/`.
4. Provisionar a VM na Oracle Cloud, instalar `dist/PortWars-Server-ARM64.tar.gz`, liberar UDP `47900-47932` e testar o menu **Online** de fora da rede local.


## Atualização 2026-11-28 (tarde)

- Bandeiras permanentes (estilo torres do LoL): capturada, nunca muda de dono; só se captura a próxima bandeira neutra a partir do próprio castelo.
- Pressão para fechar a partida: maioria das bandeiras a partir de 5 min ou portão inimigo derrubado dão ondas de elite (cavaleiro + cerco) e dano dobrado em portões e núcleo. Fase final aos 12 min favorece quem lidera em bandeiras. Castelo sem portão perde a cura e renasce 50% mais devagar.
- Teclado: Espaço pula; Q W E D F = ataque, habilidade 1, habilidade 2, especial, defesa; R menu; S reparar; Tab placar; Esc pausa. HUD mostra teclas quando o teclado está em uso.
- Janela do Windows ajustada à área útil do monitor.
- Dano reduzido: bots 45/65/85% conforme dificuldade; tropas causam 45% em heróis (data/balance.json: botDamage, unitVsHero).
- Medição bot x bot, 20 min, 15 partidas: 3 a 4 terminam por núcleo (6 a 11 min); as demais por pontos. Calibrar com pessoas.

## Revisão de arte e 7 heróis (2026-11-28)

- Os 4 heróis antigos foram substituídos por 7 identidades fixas: Elyel, Yohann, Pedragon, Leonhart, Brunor, Vithur e Danyel. O limite continua sendo 4 jogadores e 4 equipes por partida.
- Cada herói tem 18 quadros de animação em `assets/sprites/heroes.png`, retrato 96x96, emblema 32x32, 5 habilidades com ícone próprio, textos em pt_BR/en e arquivo em `data/classes/`.
- A arte foi redesenhada com Python/Pillow/NumPy, sem copiar arquivos dos sites de referência. Direção, layout e licenças estão em `docs/ART_DIRECTION.md` e `docs/ASSET_LICENSES.md`.
- `tools/gen_assets.py` não sobrescreve mais PNGs nem o manifesto de arte; ele gera apenas sons e música. O validador não destrutivo é `python tools/art/validate_assets.py`.
- Capturas de antes/depois e pranchas ficam em `art_review/`. A validação estética final ainda depende de revisão humana; o ambiente desta sessão não permitiu abrir o navegador para referência visual.
- Flags de captura adicionadas: `--hero 0..6` força o herói, `--screen setup` abre a seleção com retrato, `--demo castle|ffa --map vale|floresta|ruinas` escolhe o cenário da demonstração e `--screenshot` força a janela lógica a `640x480` para imagem pixel-perfect.

## Servidor online (2026-11-28)

- O protocolo da porta mestre passou para a versão 2: `PWQD` consulta salas, `PWQC` cria sala, `PWQS` consulta status, `PWQR` devolve sala, `PWQX` devolve erro e `PWQA` devolve versão/motd/contadores.
- `portwars_server` abre a porta mestre `47900`, cria salas em `47901..47932`, aplica limites por IP, filtra nomes e encerra salas vazias em 60 s.
- O cliente persistiu `onlineServer` em `config.json`; o menu **Online** usa `MasterClient` e conecta o ENet na porta devolvida pelo servidor.
- No lobby, `MSG_ROOM_CONFIG`, `MSG_SLOT_KIND`, `MSG_START_REQUEST` e `MSG_KICK` são aceitos apenas do dono (`LobbyState::owner`); na ausência de dono, `PW_NO_OWNER` é usado.
- O headless ganhou `--online`, `--create-room`, `--join-room`, `--owner-start` e `--start-delay`, permitindo testar o fluxo completo sem interface.
- `python scripts\test_online.py` validou os cenários `status` e `match` com servidor + 3 clientes: versão `0.10.0`, criação no slot 0, 115 a 120 snapshots por cliente, 3 heróis vistos e erro médio de predição zero; o relatório fica em `builds/test_online_report.json`.

## Colosso de Basalto e balanceamento do cerco (0.11.0, 2026-11-28)

**Boss neutro.**
- O código fica em `src/game/boss.cpp` e os dados no bloco `boss` de `data/balance.json`. A arena é a chave `"boss": [x, y]` de cada mapa (`tools/make_maps.py` a preenche pelo `BOSS_ARENAS`).
- O boss é uma entidade própria (`World::boss`, equipe `BOSS_TEAM` = 254). Recebe dano pelos mesmos caminhos de golpe corpo a corpo, área, projétil e tropa (`damageBoss`).
- As tropas só entram na luta quando a própria equipe já bateu nele ou quando ele está colado. O treino não tem boss.
- O despertar segue `spawnFraction` × duração, com no mínimo `minSpawn`. Sem limite de tempo, vale `unlimitedSpawn`. Depois de derrotado, ele volta em `respawn` s se restarem pelo menos `minLeft` s de partida.
- A Bênção (`TeamState::bossBuff`) vale em três lugares: `momentum` (dano das tropas), `damageUnit` (armadura das tropas) e `damageStruct` (dano em estruturas).
- Rede: protocolo 3. `SnapBoss` vai depois das equipes, e cada `SnapTeam` leva os segundos de bênção.
- Bots (objetivo 8): a pontuação cresce com o tempo que o boss está vivo e com os aliados indo até ele. Normal e Difícil saem da área do Pisão.
- Arte: `python tools/art/generate_art.py boss` gera só `assets/sprites/boss.png`. Sem argumento, gera toda a arte.

**Balanceamento medido** (`python scripts/measure_balance.py --exe builds/dev/portwars_headless.exe --maps vale,floresta,ruinas --seeds 1-5`, bots Normal, 15 min):

| | Antes (0.10) | Depois (0.11) |
|---|---|---|
| Partidas encerradas por núcleo | 6 de 15 (Vale 1/5) | 14 de 15 (Vale 5/5, Floresta 4/5, Ruínas 5/5) |
| Partidas com torre do castelo derrubada | 0 de 15 | 8 de 15 |
| Duração das vitórias por núcleo | 2:15 a 15:00 | 4:52 a 14:57 (a maioria entre 6 e 11 min) |
| Boss derrotado | — | 8 de 15 (entre 9:26 e 13:22) |

- **Atenção:** a coluna "antes" foi medida com a primeira versão do contador, que só registrava estruturas derrubadas por heróis. Portões derrubados por tropas e cerco podem ter ficado de fora; núcleos e torres não são afetados, porque as tropas não alcançavam as torres.
- **Causas encontradas:**
  - as linhas de frente empacavam no meio do mapa;
  - as torres ficam no alto da muralha, fora do alcance vertical de qualquer tropa;
  - uma equipe batia no limite de 12 tropas e acumulava 600 de suprimentos sem gastar;
  - quem defendia renascia em 7 s, ao lado do castelo.
- **Ajustes:**
  - portão 1500 → 1200 e torre do castelo 500 → 350, com 9 de dano a cada 1,6 s (antes 12 a cada 1,4 s);
  - fortificação (40% do dano) até os 4 min, para evitar vitória antes dos 3 min;
  - `respawnPerMin` 0,6 (7 s no início, cerca de 16 s aos 15 min);
  - limite de 14 tropas;
  - cavaleiro com 1,5× em estruturas;
  - arqueiros e cerco alcançam torres até 190 px acima.
- **Pendente:**
  - calibrar com pessoas, que causam mais dano que os bots (45 a 85%);
  - nesta rodada, os testes (`pwtests`, `test_online.py`) não foram executados até o fim por decisão do usuário. Os 2 testes novos do boss passaram numa execução intermediária, mas depois disso só os 3 testes de valores fixos foram ajustados;
  - jogo e servidor oficiais em `builds/windows` e pacotes ainda não foram regenerados. O build de trabalho fica em `builds/dev`, porque `build_windows.ps1` apaga `builds/windows`, de onde roda o servidor online.

## Santuário dos Titãs (0.12.0, 2026-11-29)

### Onde está cada parte
- **Mapa:** `tools/map_santuario.py`, chamado por `tools/make_maps.py`. O lado esquerdo é desenhado e espelhado. Camadas extras no JSON:
  - `back` (parede de fundo `c`/`b`/`w`);
  - `water` (`~` superfície, `w` funda, `|` cachoeira);
  - `lanes`, `portals`, `pads`, `traps`, `camps`;
  - `unitCap` 18, `laneCap` 5 e `structHpMult` 1.8, que valem só neste mapa;
  - tile `T` = alçapão.
- **Motor:** `src/game/jungle.cpp` (monstros, portais, gêiseres, alçapões).
  - Nas rotas: `laneGoal` em `units.cpp` e as ondas por rota em `sim.cpp`.
  - Na navegação: `NE_PORTAL` e `NE_LAUNCH` no grafo (`map.cpp`), e `NavIntent.up` para os portais.
  - Alçapões: o estado fica em `World::trapOpen` e é copiado para `Map::trapOpen` (`setTraps`) antes da física, no servidor e no cliente.
- **Dados:** os monstros ficam em `data/balance.json` → `jungle` (vida, dano, área, guia, renascimento, bênção, linha do sprite).
- **Arte:** `tools/art/sanctuary_art.py`, que gera:
  - `tilesets/sanctuary.png` (layout no topo de `sanct_tiles.py`);
  - `backgrounds/sanctuary_*`;
  - `sprites/decor_sanctuary.png`, `creatures.png`, `gadgets.png` e `light.png`.
- **Desenho:** `src/rendering/sanctuary_render.cpp` (autotile, fundo, água, escuridão, luzes, monstros, engenhocas). Mapas com `"tileset": "sanctuary"` usam esse caminho; os outros seguem como antes.
- **Ferramentas de desenvolvimento:** `PW_CAM="col,linha"` fixa a câmera e `PW_SHOT_FRAME=N` escolhe o quadro da captura com `--screenshot`.

### Medição bot x bot (15 min, Normal, sementes 1 a 6, `scripts/measure_balance.py --maps santuario`)

| versão | fim | por núcleo | 1ª torre | 1º portão |
|---|---|---|---|---|
| primeira montagem | 2:52 a 15:00 | 3 de 4 | 0:59 a 2:23 | 2:01 a 7:01 |
| limite por rota + estruturas x1,8 | 4:07 a 8:44 | 6 de 6 | 1:06 a 2:46 | 2:11 a 6:47 |
| tropas recrutadas na rota mais vazia (atual) | 8:43 a 15:00 | 3 de 6 | 2:29 a 5:21 | 5:33 a 11:59 |

Na primeira montagem, cada equipe concentrava todas as tropas numa só rota. Como o portão do meio dá direto no núcleo, quem empurrava o meio vencia em menos de 5 min.

### Pendências
- Os bots chegam ao santuário do Colosso, mas não o derrotaram em nenhuma das 6 partidas. Pegaram de 0 a 3 bênçãos da selva por partida.
- Os testes automatizados não foram rodados nem atualizados para o mapa novo (pedido do usuário). O teste `maps_loaded_and_navigable` deve incluir o Santuário.
- Desempenho no R36S não medido. A escuridão desenha até cerca de 1200 retângulos por quadro, mais as luzes.
- Os mapas antigos continuam com o tileset clássico. Dá para convertê-los gerando `back`/`water` e usando `"tileset": "sanctuary"`.
- Os pacotes (`scripts/package.py`, `scripts/server/package_server.py`) e o build oficial em `builds/windows` não foram refeitos.

## Acabamento visual v2 (2026-11-29)

### Como o trabalho foi feito
- **Organização:** direção em `docs/ART_DIRECTION_V2.md`. As tarefas grandes foram para o opencode (big-pickle) com especificação em `docs/tasks/OC_*.md`, e os resultados estão em `OC_*_RESULTADO.md`. Cada tarefa tinha a sua lista de arquivos, para rodarem em paralelo.
- **Revisão:** feita por captura de tela. O opencode não vê imagens, então a revisão visual fica com quem coordena. Corrigido na revisão:
  - fonte de pixel quebrada, depois substituída pela Exo 2;
  - logotipo;
  - heróis da abertura;
  - névoa em blocos;
  - lista do menu saindo da tela;
  - "+1" de ouro poluindo.
- **Compilação de desenvolvimento:** `scripts/dev/build_to.ps1 -Out builds\<pasta>`, que nunca toca `builds\windows`, onde roda o servidor.

### Arte (regenerar)
- `tools/art/ui_font_ttf.py`: fontes da interface (Exo 2).
- `tools/art/ui_art.py`: abertura e kit de UI; chama `ui_logo.py`.
- `tools/art/bg_v2.py`: fundos dos três temas antigos.
- `tools/art/fx2_art.py`: efeitos.
- `tools/art/hero_anim.py`: heróis, 48 quadros.
- `tools/make_maps.py`: mapas antigos com `tileset: sanctuary` e decoração procedural.

### Pendências
- Ninguém jogou ainda para sentir o ritmo dos efeitos novos (poeira, inclinação, câmera lenta na morte).
- A interface não foi testada com controle físico nem no R36S (desempenho das partículas e da gradação de cor).
- Os testes automatizados não foram rodados nesta etapa. Só o teste de pulo foi ajustado, para o agarrar na parede.
- Os ícones das habilidades dos heróis continuam os antigos (16x16).

## 0.14.0: Carolyna, Nina e pets (2026-11-29)
- **Carolyna:** 8ª heroína, `CL_CAROLYNA` em `data/classes/carolyna.json`. A arte sai de `generate_art.py` e `hero_anim.py`, com folhas de 4 equipes × 8 heróis.
- **Nina:** lógica em `updateNina` (`src/game/jungle.cpp`), com o horário em `World::ninaNext` e o evento `EV_NINA` (efeito + feed). A cena é `WorldRenderer::drawNina`.
- **Pets:** desenhados no laço de heróis de `world_render.cpp` a partir de `buffEmber`/`buffSap` e das bênçãos da equipe, com texturas em `fx_assets`.
- **Variáveis de ambiente de desenvolvimento:**
  - `PW_NINA_AT=segundos` força o horário da Nina;
  - `PW_BUFFS=1` dá todas as bênçãos ao herói 0;
  - `PW_WINSIZE=LxA` define o tamanho da janela;
  - `PW_CAM` e `PW_SHOT_FRAME` como antes.
- `generate_art.py` agora chama `bg_v2.gen()` no fim, para não voltar os fundos antigos.
