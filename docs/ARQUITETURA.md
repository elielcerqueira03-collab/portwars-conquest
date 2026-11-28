# Arquitetura

## Visão geral

```
                      +-------------------- pwcore (sem SDL) --------------------+
 entrada -> LocalInput -> Session ----------> Sim (30 Hz, autoritativa) -> Snapshot |
                      |   HostSession (offline ou LAN)  |  ClientSession (LAN)     |
                      |   ENet + descoberta UDP         |  predição/interpolação   |
                      +---------------------------------------------------------- +
                                         | Snapshot interpolado + eventos
                                         v
                   WorldRenderer (320x240 -> 640x480) + HUD/menus (640x480) + Audio
```

- **A lógica do jogo não depende do SDL.** A biblioteca `pwcore` (simulação, rede, sessões, dados, salvamento) é usada pelo jogo, pelos testes (`pwtests`) e pelo executável sem vídeo (`portwars_headless`).
- **Simulação de passo fixo:** 30 Hz, separada da renderização, que roda a 60 ou 30 FPS. O renderizador interpola entre dois snapshots.
- **Um só caminho de código:** offline também usa `HostSession`, apenas sem rede. Por isso o modo local e o LAN se comportam igual.

## Módulos (`src/`)

| Pasta | Conteúdo |
|---|---|
| `core/` | matemática e RNG determinístico, JSON (leitura/escrita, tolerante a BOM), serialização binária com limites, log, caminhos, idiomas |
| `game/` | `balance` (dados), `map` (tiles + grafo de navegação), `world` (estado), `sim` (laço), `physics`, `combat`, `units`, `structures`, `bot`, `snapshot` |
| `net/` | `net` (ENet servidor/cliente, descoberta por broadcast), `session` (host, cliente, lobby, conteúdo) |
| `rendering/` | `gfx` (SDL_Renderer, fonte UTF-8, sprites), `world_render` (parallax, tiles, entidades, eventos e efeitos), `particles` |
| `ui/` | `menus`, `hud` (partida, radial, placar, renascimento, resultados, tutorial), `vkeyboard` |
| `input/`, `audio/`, `save/` | controle/teclado com remapeamento, SDL2_mixer, configurações/estatísticas versionadas |
| `app.cpp`, `main.cpp` | máquina de telas e laço principal; `headless.cpp` cuida dos modos de teste |

## Simulação (`Sim::step`)

Ordem de cada tick:
1. Os bots geram entradas.
2. São processadas as ações de menu: recrutar, construir, ordens, classe, ponto de renascimento.
3. Heróis: habilidades, movimento, reparo e regeneração.
4. Tropas.
5. Estruturas.
6. Projéteis.
7. Captura de bandeiras.
8. Economia.
9. Ondas gratuitas.
10. Vitória.

**Física:**
- Corpos AABB com os pés como origem, movidos em passos de 1 px por eixo.
- Tiles sólidos e plataformas de mão única (dá para descer com baixo + A).
- Degrau automático de 1 tile.
- Bloqueios dinâmicos: portões e barricadas barram só o inimigo.
- Coyote time de 0,1 s, jump buffer de 0,12 s e altura de pulo variável.

**Combate:**
- Habilidades descritas em JSON. Cada uma tem um tipo (`melee`, `slam`, `dash`, `spin`, `projectile`, `rain`, `explosion`, `barrier`, `repair`, `turret`, `siege_boost`, `block`, `dodge`) e fases de preparação, ativo e recuperação.
- Hitboxes atingem cada alvo uma única vez por golpe.
- Crítico pelas costas (×1,25) ou aleatório.
- Bloqueio frontal reduz o dano em 75%.
- Imunidade a atordoamento após ser atordoado, o que evita travamento infinito.

**Navegação:**
- Os pisos contínuos do mapa viram segmentos. As arestas são passo, queda, descida de plataforma e salto (com teste de altura livre).
- Os caminhos mínimos entre todos os pares de segmentos são calculados uma vez ao carregar o mapa (Dijkstra a partir de cada segmento). Assim tropas e bots consultam só o próximo salto, sem recalcular caminho a cada frame.

**IA:**
- **Tropas:** reavaliam alvo e objetivo a cada 0,3 s, com escalonamento por índice. Cada papel tem suas prioridades: o cerco prefere estruturas e o curandeiro cura o aliado mais ferido. Seguem as ordens atacar, defender, seguir e reagrupar. Recuam com pouca vida, mas não durante o cerco.
- **Bots heróis:** escolhem por utilidade entre recuar, defender o núcleo ou a bandeira, capturar, avançar sobre o castelo e reparar. O combate é tratado por classe, com defesa reativa.
- **Dificuldade:** muda a frequência de decisão, o tempo de reação, o uso de habilidades, a coordenação entre bots e a estratégia de recrutamento.

## Dados (`data/`)

| Arquivo | Conteúdo |
|---|---|
| `balance.json` | física, combate, captura, economia, progressão, castelo, tropas |
| `classes/*.json` | atributos e habilidades das 4 classes |
| `units/units.json`, `structures/structures.json` | tropas e estruturas |
| `maps/*.json` | linhas de tiles + castelos, bandeiras, pontos de construção e decoração |
| `localization/*.json` | textos em pt_BR e en |

Os mapas são gerados por `tools/make_maps.py` e validados por `tools/map_tool.py validate`. Também podem ser editados à mão sem recompilar o jogo.

## Renderização

- O mundo é desenhado em uma textura de 320×240 e ampliado 2× para 640×480. A interface é desenhada em 640×480, para ficar legível numa tela de 3,5".
- Fundos em 4 camadas de parallax, cada uma com 2 cópias.
- Tiles com variante de topo.
- Folhas de sprites fixas, com cores de equipe já embutidas.
- O SDL agrupa as cópias de textura automaticamente.
- **Qualidade baixa:** desliga as camadas próximas do parallax e limita as partículas a 120. O pool é fixo, sem alocação durante a partida.
