# Changelog

## 0.16.0: preparação para o lançamento (2026-12-02)

- **Loja na partida:** 7 linhas de itens (guerreiro, tanque, mago, assassino, suporte, cerco e velocidade), cada uma com básico, médio e topo. Até 4 itens. Compra-se no castelo, enquanto renasce ou, na Arena, 3 s fora da luta.
- **Moeda:** o ouro rende menos e serve só para itens. Em 8 minutos, dá para cerca de 1 item topo e 2 médios.
- **Sem comprar tropas:** as tropas saem sozinhas do castelo, e as ordens foram retiradas.
- **Rede:** protocolo 10. Versões anteriores não conectam.
- **Estreia enxuta:** aparecem Arena, Castelos, Treinamento e rede local. Quatro Reinos, Duelo, Cooperativo e Santuário ficam guardados (`data/launch.json`).
- **Câmera mais perto:** no PC, a imagem ocupa a tela 16:9 inteira e o herói aparece maior.
- **Poderes em frases simples:** a escolha de herói explica cada poder em uma frase, com o tempo de recarga.
- **Tela de jogo mais limpa:** faixa escura atrás do topo e segundos grandes nos poderes em recarga.
- **Arena com mais vida:** novas plataformas, dois saltadores e mais enfeites. Placas de obra só aparecem de perto.
- **Imagem na tela toda:** corrigido o corte da imagem no PC quando a janela não tinha o tamanho exato do quadro interno. No Windows com escala de 125% ou 150%, a janela abre maior e nítida.
- **Direcional na escolha de herói:** cada seta vai para o seu lado, sem dar a volta. No renascimento, L1/R1 (ou 1/2) troca o local.
- **Yohann refeito:** agora é um arquimago do gelo, com coroa, manto estrelado, gola de pele e cajado dourado.
- **Heróis mais detalhados:** Elyel, Pedragon, Leonhart e Carolyna ganharam detalhes novos.
- **Duelos equilibrados:** Brunor mais forte; todos os heróis vencem entre 47% e 53%.
- **Lados iguais:** nos mapas de Castelos, o lado esquerdo vence perto de metade das partidas.
- **Nunca sozinho:** em sala online, bots entram após 20 s. Sem servidor, o botão Online some.
- **Relatório de falha:** se o jogo fechar sozinho, grava `crash.txt` e avisa na volta.
- **Golpes com peso:** pausa, tremor e som grave maiores conforme a força.
- **Castelos mais curtos:** cerca de 8 minutos no Vale e na Floresta.
- **Desafios do dia e cores por herói:** três desafios por dia e cinco cores por herói.
- **Desenhos:** Brunor, Danyel e Vithur ganharam detalhes, roupas em mais cores e pernas visíveis.
- **Mapas:** Vale, Floresta, Ruínas e Arena têm chão e plantas próprios.

## Não lançado: Castelos com final, equilíbrio, marcos e maestria (2026-12-02)

- **Cerco final:** depois de 60% do tempo, o núcleo de quem tem menos bandeiras queima até cair. Em 48 partidas de bots no Vale, o núcleo caiu em 43.
- **Virada:** a partir de 1min30, a bandeira da frente pode ser tomada do inimigo.
- **Quatro reinos:** todas as bandeiras ficam livres, e os dois castelos do meio ganham reforço. Os times do meio ainda vencem pouco.
- **Equilíbrio:** pares de heróis com mais de 80% de vitória (duelos de bots) caíram de 14 para 3, de 28.
- **Bots:** recuam em desvantagem, defendem bandeiras, ajudam aliados e usam dash para chegar perto.
- **Briga mais clara:** golpes seguidos somam num número só, nomes não se sobrepõem e bots aliados ficam sem nome.
- **Marcos:** moinho (Vale), árvore anciã (Floresta), cristal (Santuário), cabeça de colosso (Ruínas) e portal das espadas (Arena).
- **Maestria:** nível de 1 a 10 por herói, 5 títulos e 5 cores para liberar.
- **Menu principal:** mostra o herói favorito e tem textos mais claros.
- **Rede:** protocolo 9. Versões anteriores não conectam.

## Não lançado: primeiros minutos, música nova, mouse e toque (2026-12-02)

- **Começo mais simples:** a tela Jogar mostra Arena, Castelos e Jogar online agora. Os demais ficam em Outros modos. Salas online novas abrem em Arena.
- **Tutorial novo:** 9 passos curtos com o herói escolhido e o botão certo na tela. O inimigo fica parado. No fim, o jogador escolhe Arena ou Castelos.
- **Música:** seis trilhas próprias (título, Arena, castelos, floresta, ruínas e chefe). A do chefe toca perto do Colosso.
- **Poderes no ar:** poses próprias para magia, tiro e suprema.
- **Pedragon:** desenho novo, com o cabo do martelo visível e golpes mais claros.
- **Mouse e toque:** menus clicáveis, opção WASD + mouse, botões de toque na partida e digitação pelo teclado físico.
- **Relatar problema:** item do menu que abre a página de problemas no GitHub e copia só versão, sistema e tela.
- **Divulgação:** página em `docs/site`, com trailer e capturas.
- **Correções:** o herói de baixo não era alcançado com "cima" no renascimento, e reiniciar a Arena perdia os bots.
- **Ainda não testado:** tela de toque real, R36S e Switch de verdade.

## Não lançado: tela 16:9 nítida no Switch e times equilibrados no online (2026-12-01)

- **Switch em tela cheia de verdade:** o jogo agora desenha em 16:9 (854x480 lógicos, mundo 427x240), em vez de um 640x480 pequeno no meio.
  - **No jogo:** o mapa mostra mais dos lados e o HUD fica nas bordas da tela larga.
  - **Menus, pausa, placar, renascimento e resultados:** continuam no layout de 640, centralizados, com o fundo cobrindo a largura toda.
  - **Céu do título:** as laterais estendem a cor de cada linha (sem lua nem estrelas repetidas) e as emendas são suaves.
  - **Cenário e névoa:** se repetem no tamanho original, sem esticar.
- **Ampliação nítida ("sharp bilinear"):** o quadro vai 2x sem filtro e só depois é reduzido suavemente até a tela. Em 1,5x (720p) e 2,25x (1080p na TV) a arte fica nítida, sem borrão e sem pixels de larguras diferentes. Vale também para o modo Preencher do PC.
- **Para desenvolvimento:** `PW_WIDE=1` simula a tela larga no PC.
- **Salas online:** quem entra numa Guerra de Castelos ou num Treino vai para o time com menos heróis. No servidor as vagas vazias não viram bots, e pela posição da vaga os dois primeiros jogadores caíam no mesmo time ("Cada equipe precisa de ao menos um herói").

## 0.15.0: pacotes novos e Nintendo Switch (2026-12-01)

- **Versão 0.15.0:** Windows, Linux x64, R36S (PortMaster) e o servidor dedicado foram recompilados com tudo das notas abaixo (Arena PvP, poderes v2, animação v2, vozes e dash).
  - O servidor online usa o protocolo 8. Clientes 0.14 não conectam mais.
- **Nintendo Switch (homebrew):** novo pacote `PortWars-Conquest-Switch.zip`, com um `.nro` para Atmosphère.
  - Dados embutidos no romfs.
  - Saves em `sdmc:/switch/PortWarsConquest/`.
  - Tela cheia em 1280x720, com escala livre (720/480 não dá escala inteira).
  - Rede pelos sockets do libnx.
  - O IP local vem de `gethostid()`, porque o Switch não tem `getifaddrs`.
- **Build do Switch sem instalador:**
  - `scripts/switch/fetch_devkitpro.py` baixa só os pacotes necessários do repositório do devkitPro (gcc 16.1, libnx, SDL2 e bibliotecas) para `third_party/devkitpro`.
  - `scripts/switch/build_switch.py` compila, gera o ícone e monta o `.nro`.
- **Créditos:** `licenses/SWITCH-LIBS.txt` lista as bibliotecas embutidas no Switch.
- **Ainda não testado em um Switch de verdade:** o `.nro` compila e é montado, mas falta rodar no console.

## Não lançado: dash mais solto (2026-12-01)

- **Recarga do dash:** caiu de 0,9 s para 0,4 s.
- **Dashes no ar:** agora são 2 por pulo (antes, 1).
- **Sem mudança:** a duração (0,16 s) e a invencibilidade curta do início (0,1 s).
- **Equilíbrio na arena:** continua entre 44% e 56% de vitórias para todos os heróis.
- **Teste do chefe contra os bots:** agora olha 3 sementes. A simulação é caótica, e um ajuste pequeno mudava o resultado de uma semente só.

## Não lançado: vozes refeitas com Kokoro (2026-12-01)

- **O problema:** mesmo corrigidas, as vozes do Piper soavam robóticas e os gritos sintetizados pareciam falsos.
- **Kokoro-82M:** as falas agora são geradas com essa voz neural, mais natural (Apache 2.0).
  - Cada herói tem uma mistura própria de vozes, sempre com pronúncia do português do Brasil.
  - A Carolyna passou a falar português (voz Dora).
- **Falas que ficaram:** morte, ultimate, abate e renascer (40 arquivos).
- **Gritos de golpe e de dor:** removidos. O esforço e o impacto ficam com os sons de golpe que já existiam.
- **Conferência:** as 40 frases foram transcritas com o Whisper e todas foram entendidas.
- **Créditos:** a voz CC BY-SA saiu do jogo. Os créditos agora citam só o Kokoro.

## Não lançado: vozes dos heróis (2026-12-01)

- **Cada herói fala:** grito de esforço no golpe, gemido ao levar golpe forte, fala na morte, frase da ultimate (junto com a cena escura), provocação no abate e fala ao renascer.
- **80 falas** em `assets/sfx/voice/`, geradas offline por `tools/audio/voice_gen.py`. Cada uma é feita com o Piper (voz neural) e recebe um tom e um timbre próprios do herói:
  - **Elyel:** sombrio, com uma oitava grave.
  - **Yohann:** gelado e cristalino.
  - **Pedragon:** gigante dentro do elmo.
  - **Leonhart:** nobre, com eco de salão.
  - **Brunor:** rouco.
  - **Vithur:** sussurro.
  - **Danyel:** voz de rádio.
  - **Carolyna:** leve, falando em espanhol.
- **Regras para as falas não virarem bagunça:**
  - uma fala por herói de cada vez;
  - intervalo mínimo entre os gritos;
  - a morte e a ultimate cortam o que estiver tocando;
  - você sempre ouve o seu herói; os outros, conforme a distância.
- **Créditos:** novo `licenses/VOICES.txt`. As vozes pt_BR são CC0. A voz Daniela (es_AR) é CC BY-SA 4.0 e tem atribuição na tela de créditos.
- Amostras por herói: `art_review/vozes/<heroi>_amostra.wav`.
- **Correção de inteligibilidade (mesmo dia):**
  - **Codificação:** no Windows, o Piper lia o texto em cp1252, então "Não" virava "NÃ£o" e ele falava "A til libra". O `voice_gen.py` agora força UTF-8.
  - **Efeitos mais leves:** a mudança de tom agora vai até ±1,5 semitom. Saíram a oitava grave, a saturação, o chiado, o filtro de rádio e o pente metálico.
  - **Frases:** troquei as que o modelo pronuncia mal.
  - **Conferência:** todas as frases foram transcritas com o Whisper e conferidas contra o texto.

## Não lançado: golpe aéreo completo (2026-12-01)

- **O problema:** pulando para os lados e batendo, só o quadro do impacto era aéreo. A preparação e a volta usavam as poses de chão, com as pernas plantadas no meio do ar.
- **2 quadros novos por herói** (`air_antic`, `air_follow`; as folhas HD vão a 59 colunas). No ar, o golpe agora é inteiro aéreo, sempre de pernas encolhidas: preparação, impacto (`air_slash`) e continuação.
- **Vale para:** o básico e os golpes corpo a corpo, começados no ar ou ainda sem pousar.
- **Coreografia aérea própria** (`_air` em cada módulo de `tools/art/heroes_hd/`):
  - **Brunor:** ergue os dois machados e desce com eles.
  - **Pedragon:** martelada de cima para baixo.
  - **Leonhart:** corte amplo.
  - **Carolyna:** estocada diagonal para baixo.
  - **Vithur:** corte com as duas adagas.
  - **Yohann:** giro do cajado.
  - **Elyel:** usa o golpe aéreo padrão da espada.
- **Desenvolvimento:** `PW_DEMO_AIR=<quadro>` na demonstração lança o herói para o alto e ataca no ar.
- Prévia: `art_review/hero_hd/golpe_aereo.png`.

## Não lançado: IA de luta da Arena (2026-12-01)

Cérebro próprio para os bots da Arena (`src/game/bot_arena.cpp`), no lugar da IA de Guerra de Castelos, que lá não tinha objetivo e ficava parada.

- **Escolha de alvo:** a pontuação leva em conta:
  - a distância real, incluindo a altura;
  - a vida do alvo;
  - se o alvo está atordoado ou congelado (vira prioridade para punir);
  - se ele está ocupado brigando com outro (o bot entra como terceiro na briga);
  - quem acabou de bater nele (vingança);
  - quantos outros bots já caçam o mesmo alvo (anti-bando).

  Há histerese para não ficar trocando de alvo.
- **Leitura de golpes:** o bot conhece o alcance de cada habilidade (caixa do golpe, raio, projétil e o desenho dos poderes v2) e a fase do golpe inimigo.
  - **Preparação:** bloqueia (no Elyel, o aparo perfeito sai natural), esquiva, usa a defesa própria, dá dash ou pula. Se o básico dele sai antes, troca golpe.
  - **Recuperação:** pune.
  - **Percepção humana:** cada golpe é percebido uma vez, só depois do tempo de reação. Golpes lentos (pesado, ultimate) são defendidos; os básicos rápidos, não.
- **Ultimate inimiga:** a cena de 0,6 s serve de aviso; o bot foge ou se defende.
- **Ataque:**
  - escolhe a habilidade pronta que alcança agora, pelo dano esperado, com bônus para punir golpe errado e alvo travado;
  - mira os projéteis prevendo a altura do alvo quando o tiro chegar;
  - cancela o básico na habilidade quando o básico acerta (combo);
  - guarda a ultimate para o golpe que mata, o alvo travado ou dois ou mais inimigos juntos.
- **Distância:**
  - o corpo a corpo cola no alcance da arma e, depois de golpear, recua um passo ou pula para um golpe aéreo;
  - o atirador fica a 110–150 px, foge de quem encosta e muda de andar atrás do alvo;
  - só desengaja com pouca vida quando há 2 ou mais inimigos em cima (a arena não tem cura).
- **Dificuldade:** muda o tempo de reação (0,11 a 0,42 s) e a chance de aproveitar cada oportunidade.
- **Arena com teto:** antes, dava para escalar a parede e ficar fora de alcance.
- **Medição** (depois dos ajustes abaixo): em 96 duelos bot contra bot com o mesmo herói, trocando os lados, o cérebro novo venceu **72 contra 18** do antigo. Numa partida de 4 bots, os abates foram de 41 para cerca de 90 em tempo parecido.
- **Correções e ajustes da IA:**
  - Nascimento na arena: todos nasciam no canto de cima (0,0), porque a equipe não tinha ponto de spawn ligado. O teste agora confere o nascimento.
  - Troca de andar: o bot usa o chão onde o alvo está ou vai pousar. O pulo do alvo não conta como outro andar, o que acabava com o ciclo de dois atiradores pulando sem parar.
  - Quando a navegação "chega" na horizontal com o alvo em outro andar, o bot pula ou desce por conta própria.
  - Golpe leve: o bot bloqueia (se o herói tem guarda) ou segue batendo. Esquiva só contra golpe pesado, poder ou ultimate.
  - Fica no alcance batendo, sem recuar depois de golpear.
  - Usa a ultimate com o alvo já ferido (abaixo de 75% da vida).
  - O alcance do golpe considera o corpo inteiro do alvo.
  - A mira dos projéteis calcula a trajetória real (impulso e gravidade de cada tiro), e a distância ideal do atirador sai dessa conta. A besta do Danyel pega até uns 60 px no mesmo nível.
- **Testes:** `arena_bots_fight` (66 no total).
- **Diagnóstico** (`pwtests`):
  - `PW_AI_DUEL=1` roda o duelo de IA;
  - `PW_AI_DBG=1` mostra distância, golpes, acertos e bloqueios;
  - `PW_OLD_ARENA_BOT=<máscara de slots>` usa o cérebro antigo para comparar.

## Não lançado: modo Arena PvP (2026-12-01)

- **Modo novo, Arena PvP** (`GameMode::Arena`): só jogadores, sem tropas, castelos, torres, bandeiras, chefe, monstros da selva nem bots.
  - Cada um por si, de 2 a 4 jogadores.
  - Vence quem fizer **10 abates** primeiro (`ARENA_KILLS`). Se o tempo acabar empatado, entra em morte súbita e o próximo abate decide.
  - Renascimento em **3 s** (`ARENA_RESPAWN`).
  - Não há construir, recrutar nem comandar tropas.
- **Mapa novo, "Arena do Coliseu"** (`data/maps/arena.json`, 70 × 26 tiles, menos da metade do Vale):
  - morro central;
  - plataformas baixas, médias e no topo;
  - sacadas nas paredes;
  - 4 pontos de nascimento.
- **Lobby:** a arena aparece entre os modos de LAN e online. As vagas ficam abertas para jogadores; nunca são preenchidas com bots, e quem cai da conexão fica parado em vez de virar bot.
- **HUD da arena:**
  - placar de abates com o retrato de cada jogador na cor dele;
  - a meta "Primeiro a 10 abates vence";
  - sem ouro, suprimentos, tropas, dica de construir nem escolha de local de renascimento.
- **A ultimate não zera mais ao renascer** (todos os modos). Antes, morrer devolvia a ultimate pronta.
- **Protocolo de rede 8** (modo novo no lobby). Servidor e jogadores precisam da versão nova.
- **Headless:** `--mode arena --map arena`.
- **Desenvolvimento:** `--demo arena` (a demonstração usa bots só para captura).
- **Testes:** `arena_pvp_mode` (63 no total). Uma partida de arena em rede com host e cliente headless correu sem erro de previsão.
- Captura: `docs/screenshots/poderes_v2/arena_pvp.png`.

## Não lançado: animação v2 dos heróis (2026-12-01)

- **9 quadros novos por herói** (as folhas HD passam de 48 para 57 colunas, sem mudar a ordem das antigas):
  - antecipação e borrão de movimento para o golpe A, o golpe B e o golpe pesado;
  - golpe aéreo;
  - dor no ar, quando o herói é lançado;
  - corpo voando na morte.
- **Golpe em 6 fases** (antes eram 3 ou 4): antecipação exagerada, preparação, borrão, golpe, continuação e volta. No ar, o básico usa o golpe aéreo.
- **Golpes próprios por herói** (`_coreo` em cada módulo de `tools/art/heroes_hd/`, com o auxiliar `H.restyle`):
  - **Brunor:** gancho largo e machadada dupla por cima.
  - **Pedragon:** martelada lateral e martelada que crava no chão.
  - **Leonhart:** estocada em avanço longo e corte ascendente.
  - **Carolyna:** estocada com as duas mãos e varrida baixa.
  - **Vithur:** postura baixa, estocada reta e corte reverso com a segunda adaga.
  - **Yohann:** cutucada com o cristal e giro do cajado.
  - **Danyel:** recuo forte no disparo.
  - **Elyel:** mantém o padrão de espada, com os quadros novos.
- **Morte:** o corpo é arremessado para trás girando, faz um arco, cai deitado uns 60 px adiante e levanta poeira.
- **Herói lançado por golpe:** usa a pose de dor no ar.
- O jogo detecta a folha v2 de cada herói. Folhas antigas continuam funcionando.
- Captura: `docs/screenshots/poderes_v2/golpe_brunor_sequencia.png`. Prévia dos golpes: `art_review/hero_hd/golpes_v2.png`.

## Não lançado: pulo fluido, cortes com luz e reação a dano (2026-12-01)

- **Pulo mais solto:**
  - a aceleração no ar dobrou (`airAccel` de 700 para 1400);
  - com a direção segurada, o pulo já sai na velocidade de corrida;
  - no ar o herói anda 8% mais rápido, então pular não "freia" mais a corrida;
  - o topo do pulo flutua menos (`apexGravityMult` de 0,55 para 0,7). A altura praticamente não muda.
- **Cambalhota:** pulando correndo, o herói dá um giro de 360° para a frente com as pernas encolhidas até o topo, com rastro fantasma. Pousar ou atacar cancela o giro. É só desenho; a simulação não muda.
- **Arcos de corte novos** (`PowerFxRenderer::addSlash`), no lugar da animação pequena da folha de efeitos:
  - crescente desenhado na hora que varre em 0,05 s, na cor do herói, com núcleo branco, pontas finas, brilho e faíscas na ponta;
  - quatro formas: corte leve, pancada pesada (arco por cima), estocada (rastro reto com linhas de velocidade) e giro (anel completo);
  - tamanho de 1 a 1,5 vez a altura do herói.
- **Reação a dano:** ao apanhar, o herói usa os quadros de dor, o tronco é jogado para trás (até 16°), recua 3 px e achata por 0,3 s. O clarão branco acompanha o giro e o tamanho do sprite.
- Captura: `docs/screenshots/poderes_v2/cortes_novos.png`.

## Não lançado: ícones das habilidades e salto (2026-12-01)

- **Ícones novos das habilidades:** 40 desenhos de 32x32, um por habilidade dos 8 heróis (básico, Q, W, ultimate e F). Antes, vários se repetiam; os do Yohann eram todos o mesmo cristal.
  - Gerador: `tools/art/ability_icons.py`.
  - Folha: `assets/sprites/ability_icons.png`.
  - Prévia: `art_review/ability_icons_preview.png`.
  - Aparecem na barra do HUD (32 px) e nas telas de herói. Sem a folha, o jogo volta aos ícones antigos.
- **Salto legível nos 8 heróis:** as poses compartilhadas de `jump`, `apex`, `fall` e `prejump` em `tools/art/hero_hd.py` foram refeitas. Antes os pés subiam só 2 a 3 px e o salto parecia o herói parado no ar. As folhas HD foram regeradas.
  - **Subindo:** joelho da frente no alto e braço erguido.
  - **No topo:** pernas encolhidas.
  - **Caindo:** pernas soltas e braços para cima.
- **Pacote de código-fonte:** não leva mais as pastas `tmp/` de rascunho.

## Não lançado: poderes v2 fase C (defesas e balanceamento) (2026-12-01)

### Defesas próprias (tecla F)
- **Elyel, Guarda Sombria:** bloqueio. O aparo perfeito (primeiros 0,22 s) teleporta o Elyel para as costas do atacante e devolve um golpe que atordoa.
- **Yohann, Passo de Neve:** esquiva que deixa um clone de gelo. O clone explode em 0,6 s.
- **Pedragon, Bastião:** crava o escudo por 1 s. Fica imóvel e invencível, e devolve os projéteis para quem atirou.
- **Leonhart, Rugido do Leão:** bloqueio. Ao bloquear um golpe, ruge e empurra todos à frente.
- **Brunor, Ira de Ferro:** rolamento com 50% de armadura por 2 s.
- **Vithur, Véu Esmeralda:** fumaça verde e invisibilidade por 2,5 s. Atacar revela.
- **Danyel, Muralha Portátil:** escudo de madeira e ferro à frente por 2 s. Bloqueia passagem e projéteis.
- **Carolyna, Esquiva do Vento:** esquiva mais longa que dá uma carga de vento.
- **Bots:** não enxergam herói invisível ou fora de cena, e o bot provocado mira em quem o provocou.

### Balanceamento
- **Arena de duelos** (`PW_BALANCE=1 pwtests balance_arena`): cada par de heróis em duelo de bots no meio do mapa, sem tropas, com várias sementes.
- **Ajuste automático** (`tools/balance_arena.py`): mexe em vida, defesa e ataque. Vida e defesa ficam presas perto do original para manter a identidade de cada herói; a base fica em `tools/balance_base.json`.
- **Ajustes de kit:**
  - Peçonha mais forte e golpe básico do Vithur maior;
  - explosão das marcas do Elyel menor;
  - congelamento do Frio Cortante mais curto, com imunidade maior.
- **Resultado:** a taxa de vitória ia de 16% a 81% e agora fica entre **45% e 58%** para os 8 heróis.
- **Ressalva:** isso mede bot contra bot. Jogadores humanos podem mudar a ordem; a arena serve de base para ajustes futuros.
- **Testes:** a checagem de vida fixa virou checagem de identidade (o Pedragon tem a maior defesa e o Yohann é o mais frágil). Mais 3 testes de defesa: aparo do Elyel, reflexo do Bastião e invisibilidade do Vithur. 62 no total.

## Não lançado: poderes v2 fase B (passivas, Q e W) (2026-12-01)

Cada herói agora tem passiva, Q e W próprios, com efeito visual e som. Captura em `docs/screenshots/poderes_v2/q_e_w.png`.

| Herói | Passiva | Q | W |
|---|---|---|---|
| Elyel | **Marca do Eclipse:** a 3ª marca explode em sombra, com dano extra e lentidão | **Onda Sombria:** onda violeta rente ao chão, que atravessa | **Passo das Sombras:** teleporte cortando tudo no caminho; atravessar alvo marcado devolve meia recarga |
| Yohann | **Frio Cortante:** 3 cargas de Gelado congelam por 1 s | **Estilhaço Glacial:** cristal que estoura em 5 fragmentos | **Muralha de Cristal:** brota do chão, joga para cima, bloqueia passagem e projéteis inimigos |
| Pedragon | **Inabalável:** bloqueando não é empurrado e ganha armadura | **Quebra-Terra:** 3 pilares de pedra em sequência | **Provocação de Ferro:** inimigos perto causam 40% menos dano; ele ganha armadura |
| Leonhart | **Coração de Leão:** abaixo de 40% da vida, +25% de dano e roubo de vida | **Bote do Leão:** salto em arco com corte em X | **Dança do Rei:** 3 giros crescentes; o último lança |
| Brunor | **Fúria:** a barra enche com acertos; cheia, o golpe é crítico, quebra a guarda e causa o triplo em estruturas | **Demolidor:** cratera que lança | **Ciclone de Machados:** gira 1,4 s puxando e cortando |
| Vithur | **Peçonha:** veneno que acumula até 3 vezes | **Dardo Venenoso:** deixa uma poça de veneno por 3 s | **Passo da Víbora:** aparece nas costas do inimigo mais perto com o próximo golpe crítico |
| Danyel | **Engenhoca:** torretas duram 50% mais | **Virote Explosivo:** gruda e explode | **Torreta de Arremesso:** a torreta voa em arco e se monta onde cai |
| Carolyna | **Ventania:** saltos, dashes e acertos dão cargas; com 3, o básico solta uma lâmina de vento | **Investida do Vento:** dash que atravessa acertando | **Tornado:** segura os inimigos no ar por 1,2 s |

- **Sobre os heróis:** marcas, cargas de Gelado, barra de Fúria, cargas de vento, ícone de provocado, brilho de armadura e de golpe preparado.
- **Projéteis novos:** onda, estilhaço, dardo, virote e lâmina de vento, cada um com desenho próprio.
- **Zonas persistentes:** veneno, tornado, bomba, torreta e pilares. Ficam no servidor e o cliente desenha pelo evento.
- **Mira assistida:** os projéteis de Q viram para o inimigo mais próximo.
- **Bots:** usam cada poder pelo tipo (projétil, investida, área, torreta).
- **Testes:** 5 novos (marcas, congelamento, Passo da Víbora, tornado e as 8 ultimates acertando); 58 no total.
- **Desenvolvimento:** `PW_DEMO_SLOT=1|2|3` junto de `PW_DEMO_ULT` escolhe se a demonstração solta Q, W ou a ultimate.
- **Ainda falta (fase C):** defesas próprias (F), balanceamento com bot contra bot e polimento visual.

## Não lançado: poderes v2 fase A (ultimates) e sons novos (2026-12-01)

Desenho completo em `docs/PODERES_v2.md`. Capturas em `docs/screenshots/poderes_v2/`. **Protocolo de rede 7:** o snapshot leva os estados novos, e versões antigas não jogam online com esta.

### Ultimates com cena (tecla E)
- **Cena (0,6 s), igual para os 8:**
  - a tela escurece na cor do herói;
  - uma faixa diagonal entra com o retrato, o nome do poder e o nome do jogador;
  - o herói fica parado e invencível enquanto carrega;
  - o golpe sai com clarão e tremor.
- **Recarga:** 50 a 55 s. Começa a partida em meia recarga, como nos MOBAs.
- **Mira:** as ultimates de área miram sozinhas no inimigo mais próximo.
- **As 8 ultimates:**
  - **Eclipse (Elyel):** some e reaparece 6 vezes cortando os inimigos em volta. Fecha com uma queda em área e um sol negro no céu.
  - **Inverno Eterno (Yohann):** uma esfera gigante de gelo cai e congela a área por 1,8 s, com cristais no chão.
  - **Juízo do Martelo (Pedragon):** sai da tela, uma retícula marca o chão e ele cai como meteoro, atordoando 1,5 s em área enorme.
  - **Rugido do Rei (Leonhart):** leão espectral dourado e investida longa que atravessa todos. Ele e os aliados por perto ganham 30% de dano e de velocidade por 6 s.
  - **Fúria do Berserker (Brunor):** onda de fogo. Por 7 s ele fica 30% maior, com 50% a mais de dano, imune a atordoamento, roubando vida e batendo mais rápido.
  - **Mil Picadas (Vithur):** fica invisível, marca até 3 alvos com um olho verde e aparece nas costas de cada um com golpe crítico e veneno.
  - **Bombardeio de Cerco (Danyel):** retícula vermelha e 8 bombas de catapulta, com muito dano em estruturas.
  - **Lança dos Céus (Carolyna):** sai da tela e cai como lança de luz. Lanças de vento caem em volta.
- **Estados novos no herói:** lentidão, veneno, fúria (maior, aura vermelha), rugido (aura dourada), invisível (o aliado vê translúcido, o inimigo não vê), cargas de marca e de gelo.
- **Código:**
  - `src/game/powers.*` (regras);
  - `src/rendering/powers_fx.*` (cena e efeitos);
  - eventos `EV_ULT` e `EV_POWER`;
  - os bots usam a ultimate com inimigo no alcance, em grupo, no cerco e no chefe.

### Sons novos (`tools/audio/sfx_gen.py`)
- Sintetizados com camadas: ruído filtrado, parciais metálicos, grave com queda de afinação e reverberação. Saem a 44,1 kHz, com 2 a 3 variações por som, sorteadas a cada vez.
- **Golpes:** cada herói tem o chiado da própria arma (espada, cajado, martelo, machados, adagas, lança, besta). O golpe pesado ganha uma camada grave.
- **Impactos pelo material:** corte, pancada, gelo, fogo e magia. O crítico tem baque e brilho metálico, e o bloqueio soa como escudo.
- **Morte do herói:** golpe abafado, corpo batendo duas vezes, armadura chacoalhando e o ar saindo.
- **Ultimates:** a entrada da cena tem som próprio, e cada herói tem o seu:
  - rugido de leão (Leonhart);
  - meteoro (Pedragon);
  - cristal (Yohann);
  - grito de guerra (Brunor);
  - sibilo (Vithur);
  - mira travando (Danyel);
  - ventania (Carolyna);
  - gongo (Elyel).
- **Desenvolvimento:** `PW_DEMO_ULT=<quadro>` na partida de demonstração põe os inimigos na frente e solta a ultimate do herói.

## Não lançado: heróis HD, lote 2 e retratos novos (2026-12-01)

Brunor, Vithur, Danyel e Carolyna refeitos no padrão HD. Com isso, os 8 heróis estão no padrão novo. Os rostos agora são desenhados à mão, pixel a pixel, em vez de elipse reduzida. Comparação no jogo em `art_review/hero_hd/lote2_jogo_zoom.png`.

- **Brunor:**
  - o mais largo do elenco, em laranja e couro;
  - capuz laranja e barba escura;
  - cinto com fivela de latão;
  - dois machados de lâmina dupla, um em cada mão;
  - poeira no Demolidor.
- **Vithur:**
  - magro e inclinado para a frente;
  - capuz verde pontudo com o rosto na sombra e um olho verde brilhando;
  - colete de couro e cachecol da equipe solto atrás;
  - uma adaga verde-veneno em cada mão e gotas no rastro.
- **Danyel:**
  - gorro de couro com óculos de lente ciano;
  - avental bege;
  - mochila com chave inglesa;
  - besta clara e dourada nas duas mãos, com clarão no disparo.
- **Carolyna:**
  - rosto novo de perfil, sem a bolha rosa com bochecha corada: pele clara, franja, sobrancelha, olho, nariz e queixo fino;
  - rabo de cavalo preto com faixa rosa e laço;
  - roupa roxo-escura, ombreira prateada e faixa da equipe;
  - lança longa com ponta de aço e fita rosa.
- **Retratos (seleção de herói e HUD):**
  - o novo `tools/art/hd_portraits.py` gera o retrato 96x96 em close de busto a partir da folha HD de cada herói;
  - os 8 retratos foram refeitos.

## Não lançado: heróis HD, lote 1 (2026-12-01)

Yohann, Pedragon e Leonhart refeitos no padrão HD do Elyel. Cada um tem um módulo em `tools/art/heroes_hd/<id>.py` e uma folha em `assets/sprites/heroes_v3/<id>.png`. O jogo carrega as folhas sozinho, sem recompilar. Cada herói tem um check numérico em `tools/art/heroes_hd/check_<id>.py`. Comparação no jogo em `art_review/hero_hd/lote1_jogo_*.png`.

- **Yohann:**
  - black power quase preto, redondo e largo, com borda em calombos de cachos;
  - casaco longo azul-marinho e cachecol na cor da equipe;
  - cajado de madeira com cristal de gelo que brilha;
  - rastro de gelo nos golpes.
- **Pedragon:**
  - armadura quase branca, ombros mais largos e elmo de topo reto com listra dourada;
  - escudo com borda dourada e centro na cor da equipe, sempre visível;
  - martelo enorme de cabeça quadrada com faixa dourada;
  - arco de impacto curto e poeira no Quebra-Terra.
- **Leonhart:**
  - elmo dourado com coroa de joias, juba de leão e visor vermelho;
  - capa vermelha com forro na cor da equipe;
  - espada clara com guarda dourada e arco dourado.

## Não lançado: fases 2 e 3 da revisão 0.14 (2026-11-30)

Jogabilidade, visual neon, menus e HUD. A rede (`src/net`, `snapshot`, `src/server`) não foi alterada. Capturas em `docs/screenshots/fase2_3/`.

### Jogabilidade (`src/game`, `data`)
- **Dash universal** para os 8 heróis:
  - aciona com toque duplo esquerda/direita, Shift ou um botão remapeável;
  - 300 px/s por 0,16 s, invencível nos primeiros 0,10 s, recarga de 0,9 s;
  - um dash por pulo no ar;
  - cancela a recuperação de qualquer golpe;
  - valores em `balance.json` → `dash`;
  - novo evento `EV_DASH`, que os bots também usam.
- **Pulo com peso:**
  - queda 1,5× mais rápida que a subida e respiro no topo enquanto o pulo está seguro;
  - `maxFall` 520;
  - `jump` das classes +4%, para manter o alcance horizontal usado pela navegação dos bots.
- **Golpe pesado:** o pulo apertado no fim do golpe fica guardado por 0,25 s e sai quando o golpe libera.
- **Descer da plataforma:** baixo + pulo ou baixo segurado por 0,2 s (um toque sem querer não derruba).
- **Hitstun leve** (até 0,25 s): atordoa sem ligar a imunidade. Controle pesado continua com imunidade.
- **Parada de impacto igual para quem bate e quem apanha:** 0,045 a 0,09 s, crítico +0,02, golpe final 0,12. Projétil não congela quem atirou; bater em estrutura dá 0,03 s.
- **Cancelamentos e giro:**
  - habilidade cancela a recuperação do ataque básico;
  - no giro, os acertos do meio empurram pouco e só a última volta lança.
- **Balanceamento:**
  - ataque: Brunor 25→22, Pedragon 22→19, Elyel 22→19, Yohann 17→19, Carolyna 18→20, Vithur 18→20;
  - Onda Sombria (Elyel) 4→5,5 s;
  - torre do Danyel dura 12 s e recarrega em 14 s.
- **Virada:** a partir dos 8 min (`capture.comebackAfter`), a equipe com menos bandeiras pode retomar uma bandeira inimiga vizinha ao seu território.
- **Bots:**
  - preferem alvo com pouca vida;
  - desviam de projéteis pulando ou com dash;
  - viram para o atacante antes de bloquear;
  - evitam o castelo fortificado se houver outro alvo;
  - fogem do Pisão também no Fácil;
  - usam o dash para fugir e para aproximar.
- **Bots × bots, 15 min, 15 partidas:** vitórias por núcleo 8/15, as mesmas 8/15 da 0.14. Duas partidas acabaram rápido (3:19 e 3:44); vale observar.

### Visual neon (`src/rendering`)
- Fundo mais escuro e frio, para heróis e efeitos se destacarem.
- Contorno na cor da equipe em heróis e tropas; o dos inimigos fica por cima dos efeitos.
- Clarão branco ao apanhar e brilho aditivo nos projéteis e golpes.
- Tremor na direção do golpe.
- Rastro e poeira do dash.
- Nomes dos bots só quando perto.
- Escuridão do Santuário: 1 textura de 1 texel por tile com filtro linear, no lugar de ~1.300 retângulos por quadro.

### Menus e HUD (`src/ui`, `src/app.*`, `src/input`, `src/save`, `gfx`)
- **Sistema de design:**
  - painéis retos e opacos, sem pixel art girada;
  - fundo escurecido fora da abertura;
  - heróis de fundo só na abertura;
  - rodapé com glifos reais de botão ou tecla (antes vinha sempre um "A").
- **Telas novas ou refeitas:**
  - **seleção de herói:** grade 4×2, herói animado em 3×, barras de Vida, Dano, Alcance, Mobilidade e Dificuldade, e as 5 habilidades mais o dash, com botão e descrição;
  - **configurações:** 4 abas (Áudio, Vídeo, Jogo, Acessibilidade) com explicação de cada item; inclui escala Inteira/Preencher, tela cheia, dicas, vibração, texto maior, reduzir clarões e restaurar padrão;
  - **pausa completa:** continuar, objetivos e placar, configurações, controles, reiniciar e sair com confirmação; a partida local fica congelada nas telas abertas pela pausa;
  - **créditos com rolagem;**
  - **primeira execução:** idioma, nome e convite ao tutorial;
  - **controles:** dash remapeável.
- **HUD:**
  - linha de objetivo com seta na borda da tela;
  - proteção do castelo inimigo com tempo;
  - pontos das equipes;
  - aviso de qual bandeira vem antes;
  - "Defenda o castelo!".
- **Controle:** vibração ao apanhar, morrer ou perder parte do castelo.
- **Escala no PC:** "Preencher" (padrão no PC) ocupa a altura toda da tela em tela cheia; no portátil continua "Inteira".
- **Testes:** 53/53. Os novos cobrem dash, dash aéreo, queda, hitstun leve, hitstop simétrico, virada de bandeiras e configurações novas com um save antigo.

## Não lançado: fase 1 da revisão 0.14 (2026-11-30)

Correções vindas de `docs/REVISAO_0.14.md`. A rede ficou de fora desta fase por decisão do usuário.

- **Barreira (Yohann, Vithur, Pedragon):** o `value` agora divide o dano (1,6 = toma 62%; 2,0 = toma 50%). Antes o fator ficava negativo e cada golpe tirava só 1 de vida.
- **Congelamento do Yohann:** volta a pegar em heróis. O atordoamento do mesmo golpe ligava a imunidade antes de o congelamento ser testado.
- **Bloqueio com tempo máximo:** vale o `duration` da classe (Danyel 1,0 s, Leonhart 0,8 s) ou `combat.blockMaxHold` (1,5 s, novo em `data/balance.json`). Depois disso entra a recarga.
- **Baluardo de Ferro (Pedragon, skill2):** antes não fazia nada; agora é uma barreira própria de 1,2 s que divide o dano por 2,2.
- **Portão reforçado:**
  - o castelo só fica "aberto" quando ele também cai, o que afeta cura, renascimento e domínio;
  - recebe a fortificação inicial;
  - vida de 1200 para 1800.
- **Hitstop:**
  - toques curtos feitos durante a parada de impacto são guardados e saem no primeiro passo livre;
  - o atordoamento e o congelamento não correm durante a parada.
- **Controle:**
  - desconectar o controle ou tirar o foco da janela solta todos os botões e abre a pausa;
  - joystick genérico ganha hotplug.
- **Tela de ajuste de partida:**
  - habilidades em lista (antes os nomes se sobrepunham);
  - teclas ou botões conforme o dispositivo;
  - retrato e herói em escala inteira;
  - cartão reto;
  - história com reticências;
  - título sem repetição.
- **Testes:**
  - `pwtests` aceita `--data <pasta>` e falha (código 3) quando nenhum teste roda;
  - 5 testes novos: barreira, congelamento, limite do bloqueio, toque no hitstop e portão reforçado;
  - resultado: 46/46.

## 0.14.0 (2026-11-29): acabamento de indie premium

- **Nova heroína, Carolyna, "A Lança do Vento":**
  - pele clara, cabelo preto em rabo alto e sardas;
  - lança com fita coral;
  - golpes: estocada longa em combo, investida, giro, chuva de lanças de vento e esquiva;
  - entra nas folhas de arte, ícones, retrato, menus (8 heróis em 2 linhas de 4) e bots.
- **Evento Nina, a curandeira:**
  - uma gata tigrada aparece pela primeira vez entre 2:30 e 4:00 de partida e depois a cada 2:30 a 4:30 (nunca no treino);
  - cura 60% da vida de todos os heróis vivos das duas equipes;
  - surge no centro da tela de todos com animação de cura, título e aviso no feed;
  - arte em `assets/sprites/nina.png`.
- **Pets de bênção:** cada bênção ativa vira um bichinho redondo que flutua atrás do herói, com olhos na cor do monstro (Salamandra, Brutamonte, Serpe, Colosso). Substitui a aura de fogo. Arte em `assets/sprites/pets.png`, gerada por `tools/art/pets_nina.py`.
- Protocolo 6.

- **Direção de arte v2** (`docs/ART_DIRECTION_V2.md`): paleta fria de azul, ciano, roxo e magenta com luzes quentes pontuais, regras de movimento e de leitura.
- **Fonte nova:** Exo 2 (Google Fonts, OFL) em toda a interface e nos textos do mundo, com todos os acentos.
  - Gerada por `python tools/art/ui_font_ttf.py`; fonte original e licença em `tools/art/fonts_src/`.
  - O "Português" quebrado acabou.
- **Logotipo novo:** Exo 2 no peso máximo, degradê de ciano-gelo para rosa, contorno, sombra violeta e "CONQUEST" em ouro (`tools/art/ui_logo.py`).
- **Telas redesenhadas:**
  - abertura em camadas com aurora, castelo com janelas acesas, névoa e heróis reais em contraluz no cume;
  - menu principal e telas Jogar, Configurações (em abas), Treino, LAN, Online, Estatísticas, Créditos e Controles sobre a própria cena, com itens sem caixa, faixa de seleção inclinada que desliza e cartões de vidro;
  - pausa, resultados e tela de carregamento no mesmo estilo;
  - transições entre telas.
- **Mapas antigos no visual novo:** Vale, Floresta e Ruínas usam o tileset com autotile do Santuário, com vegetação, raízes e detalhes gerados.
- **Fundos novos dos três temas** (`tools/art/bg_v2.py`): crepúsculo rosado, noite de luar e aurora.
- **Game feel:**
  - poeira de corrida, decolagem, pouso e derrapagem;
  - corpo inclinando na aceleração e deformação suave;
  - linhas de velocidade;
  - morte com estilhaços e alma, renascimento com coluna de luz;
  - anéis de choque nos golpes fortes;
  - partículas ambientes em três profundidades, névoa, gradação de cor e vinheta;
  - efeitos de captura, construção, nível e bênçãos.
  - Arquivos: `src/rendering/fx_*`, `tools/art/fx2_art.py`.
- **Heróis com 7 poses novas:** preparação do pulo, derrapagem, virada, arranque, renascimento em 2 quadros e vitória. O jogo escolhe cada uma pelo que acontece em cena.
- **Nitidez:**
  - a tela é ampliada só por números inteiros (2×, 3×, como em Celeste), com a sobra virando borda;
  - a janela abre num tamanho múltiplo exato;
  - a fonte é gerada em dobro de resolução e desenhada pela metade, nítida e sem esticar;
  - os tamanhos de texto foram reduzidos (corpo 11 px, títulos 17 px).
- **Cores sem véu:**
  - saiu a camada de gradação de cor por cima do mundo, que lavava contraste e saturação;
  - a névoa ficou só atrás do cenário;
  - a vinheta ficou mais leve.
  - Experimentei o mundo em 640×480, com o dobro de detalhe e a câmera mostrando mais. Não ficou bom e voltou para 320×240.
- Moedas flutuantes só em ganhos de 10 de ouro ou mais. O teste de pulo foi ajustado para o agarrar na parede.

## 0.13.0 (2026-11-29): combate com impacto

- **Impacto:** parada de impacto (hitstop) em quem bate e em quem apanha, mais forte nos golpes pesados. Clarão branco e tremida no alvo, e câmera tremendo quando o herói local leva dano.
- **Rastro de golpe** (corte no ar) em todos os ataques corpo a corpo de todos os heróis. Há três estilos: leve, pesado e estocada; o giro desenha dois. Cada um é tingido com a cor do herói.
- **Efeitos animados** (`assets/sprites/vfx.png`, gerada por `python tools/art/vfx_art.py`):
  - impactos de corte, contusão, gelo, fogo, arcano e cura;
  - explosão grande e clarão de disparo;
  - faíscas alongadas na direção do golpe.
- **Projéteis animados** em 4 quadros (flecha, flecha carregada, bola de fogo, esfera de gelo, raio, pedra, virote, orbe), com brilho e rastro. Dissipam com efeito ao bater na parede ou sumir no ar.
- **Corpo:** achata ao pousar, estica ao pular e deixa um rastro fantasma no rolamento e no dash.
- **Colisão:**
  - tropas e heróis inimigos não se atravessam mais;
  - aliados se espalham em vez de empilhar;
  - a caixa de acerto dos projéteis acompanha o tamanho do desenho.
- **HUD novo, estilo neon** (sem painéis com borda dourada):
  - retrato inclinado com brilho da equipe e vida em segmentos inclinados (1 a cada 20 pontos, azul para a barreira);
  - cristal de nível e experiência numa barra fina;
  - tempo grande no topo, com os núcleos em barras inclinadas e as bandeiras como ícones;
  - ouro, suprimentos e tropas com ícones novos;
  - habilidades em espaços inclinados que brilham quando prontas;
  - bênçãos como ícones com segundos;
  - barra de chefe do Colosso;
  - minimapa com cantoneiras neon;
  - alerta de núcleo em vinheta vermelha;
  - tela de renascer escurecida, com cartões inclinados.
- **Ícones modernos do HUD:** `assets/sprites/hud_icons.png`, gerados por `python tools/art/hud_icons.py`.
- **Parede (estilo TowerFall):** segurando contra a parede no ar, o herói gruda por cerca de 0,7 s, depois escorrega devagar. Pular dali lança para o lado oposto.
- **Heróis reanimados** (`assets/sprites/heroes32.png`, gerada por `python tools/art/hero_anim.py`):
  - células de 32x32 com 41 quadros por herói: respiração, corrida de 6 quadros, salto/ápice/queda/pouso, dois ataques básicos em 4 fases, golpe pesado, conjuração em 4 fases, guarda, dano, morte em 3 quadros, rolamento, parede e investida;
  - rastro da arma nos quadros de golpe e brilho ao conjurar;
  - a identidade de cada herói foi mantida (mesmo desenho de antes).
- **Peso na tela:** golpes fortes, contusões, críticos, explosões e golpes pesados tremem a câmera conforme o dano e a distância.
- **Leitura do combate:**
  - fundo levemente apagado para personagens e efeitos se destacarem;
  - brilho da cor da equipe sob cada herói;
  - brilho de aviso na arma ao preparar uma habilidade.
  - projéteis inimigos com halo vermelho pulsante (os aliados não têm);
  - tropas um pouco mais escuras que os heróis e heróis com contorno escuro (o seu em cor da equipe);
  - números de dano só nos acertos que importam, empilhados em vez de encavalados, e maiores nos fortes;
  - tela de renascer sem títulos cortados: o título completo aparece só para o herói escolhido.
- **Portais:** corrigido o teleporte com a seta para CIMA, que só funcionava para os bots (a tecla era comparada com o passo já atualizado).
- **Virar na briga:** cada golpe novo (inclusive os do combo) sai para o lado que o jogador segura. O herói também pode virar na recuperação do golpe, sem esperar a ação acabar.
- **Embalo no ar:** golpe ou habilidade usados no pulo não freiam o herói, nem no ar nem ao pousar. Correr, pular, bater e cair mantém a mesma velocidade. O redutor de movimento das habilidades vale só para golpes começados no chão.
- **Pulo mais alto para todos os heróis** (de 50 a 64 px para 70 a 86 px): todos alcançam com folga as plataformas a 3 blocos do mapa novo e a escada dos castelos.
- Santuário: a água do fosso da Serpe agora vai de parede a parede.
- Protocolo 5 e versão 0.13.0.

## 0.12.0 (2026-11-29): Santuário dos Titãs

- **Mapa novo, Santuário dos Titãs** (199x64 tiles, Guerra de Castelos, Duelo, Cooperativo e Treino), com três rotas em camadas:
  - **Rota Alta:** o Aqueduto Celeste. O Colosso de Basalto fica no santuário acima do centro.
  - **Rota do Meio:** um vale com rio e ponte no centro.
  - **Rota Baixa:** uma cripta. A Serpe Abissal dorme no fosso sob a ponte central.
  - Cada castelo tem três portões (um por rota), torres internas e externas por rota, e escada e portais internos ligando os andares.
- **Selva com monstros neutros** que só atacam quando provocados e voltam a se curar se abandonados:
  - Javalis de Espinhos e Besouros de Cristal: ouro e XP;
  - **Salamandra Rubra:** Brasa Rubra, +25% de dano por 90 s;
  - **Brutamonte de Musgo:** Seiva Viva, recarga 25% mais rápida e cura por 90 s;
  - **Serpe Abissal**, a partir dos 5 min: Fôlego do Abismo para a equipe, +15% de velocidade e -15% de dano recebido por 120 s.
  - Quem mata um herói com Brasa ou Seiva herda a bênção.
- **Engenhocas:**
  - **portais** (CIMA dentro do portal), inclusive em diagonal entre as selvas dos dois lados;
  - **gêiseres** que lançam para outra camada;
  - **alçapões** abertos por alavanca. Basta acertar a alavanca, que fica no alto: flechas alcançam. Quem estiver em cima cai na camada de baixo.
- **Tropas por rota:** as ondas saem em grupos para as três rotas (máximo de 5 por rota). Tropas recrutadas vão para a rota mais vazia. As bandeiras são capturadas em ordem dentro de cada rota.
- **Bots** usam portais e gêiseres pela navegação, caçam monstros (bênçãos valem mais) e disputam a Serpe.
- **Arte nova, estilo pixel art detalhado:**
  - tileset com autotile por vizinhos, profundidade e capim, raízes e musgo nas bordas;
  - paredes de fundo com oclusão;
  - fundo em 4 camadas (crepúsculo, titã distante, ilhas flutuantes);
  - água e cachoeiras animadas;
  - escuridão nas cavernas com luzes aditivas e vaga-lumes;
  - decoração procedural.
  - Tudo é gerado por `python tools/art/sanctuary_art.py`.
- **Controle:** a seta para BAIXO sozinha desce de plataformas. Antes era preciso BAIXO + pulo.
- Protocolo 4 e versão 0.12.0: clientes 0.11 não entram em salas 0.12.

## 0.11.0 (2026-11-28): Colosso de Basalto e balanceamento do cerco

- **Boss neutro, o Colosso de Basalto:** desperta numa arena fixa fora da rota das tropas (fosso sob a ponte no Vale, túnel na Floresta, plataforma central nas Ruínas). O despertar segue a duração da partida: 8:00 em 15 min, 2:40 em 5, 5:20 em 10 e 10:40 em 20; sem limite de tempo, aos 8 min. Ele volta 4 min depois de derrotado, se ainda houver partida.
- **Combate do boss:** aviso 30 s antes (feed, contagem no HUD e ponto piscando no minimapa) e barra de vida quando o jogador está perto. Ele dá soco em área e tem duas habilidades com marca no chão antes do golpe: **Pisão Sísmico** (área ao redor, atordoa) e **Chuva de Magma** (3 marcas onde estão os alvos). Se ficar sem ninguém na arena, volta ao centro e recupera a vida.
- **Bênção do Colosso** por 90 s para a equipe do golpe final:
  - tropas causam +30% de dano e recebem 25% menos;
  - heróis e tropas causam +60% de dano em portões, torres e núcleo;
  - 120 de ouro e XP para cada herói da equipe.
- **Bots:** disputam o boss quando ele está perto, contam os aliados que estão indo e fogem do Pisão nas dificuldades Normal e Difícil.
- **Arte e textos:** `assets/sprites/boss.png` com 6 quadros, gerada por `python tools/art/generate_art.py boss`, e textos em pt_BR/en.
- **Rede:** protocolo 3, porque o estado do boss e a bênção de cada equipe passam a ir no snapshot. Clientes 0.10 não entram em salas 0.11.
- **Balanceamento do cerco** (medido com bots, veja `DEVELOPMENT.md`):
  - portão com 1200 de vida e torre do castelo com 350;
  - torre do castelo com 9 de dano a cada 1,6 s;
  - castelo fortificado (40% do dano) até os 4 min;
  - renascimento cresce 0,6 s por minuto;
  - limite de 14 tropas;
  - cavaleiro causa 1,5× em estruturas;
  - arqueiros e cerco alcançam as torres do alto da muralha.
- **Seleção de mapa:** nome longo no menu (ex.: "Ruínas dos Quatro Reis") passa para a fonte menor em vez de invadir o rótulo.
- **Ferramentas:** `scripts/measure_balance.py` mede partidas bot x bot (torres, portões, núcleo e boss). O resultado do headless ganhou `castleKills`, `bossKills` e `bossSpawns`.

## 0.10.0 (2026-11-28): servidor online dedicado

- Protocolo de rede atualizado para a versão 2, com nova porta mestre UDP (`47900`), status do servidor, criação remota de salas e mensagens de erro padronizadas.
- Novo executável `portwars_server`: até 32 salas nas portas `47901..47932`, cada uma com `HostSession` dedicado, sala vazia fechada após 60 s e retorno automático ao lobby após a partida.
- Menu **Online** no jogo: busca/status, criação de sala, conexão por IP/host, lobby com bots, dono configurando partida e controles para iniciar, trocar tipo de vaga e expulsar jogador.
- Transferência de dono no servidor dedicado, com o criador listado na sala mesmo sem jogador local na máquina do servidor.
- Opções headless para servidor online: `--online HOST[:PORTA]`, `--create-room`, `--join-room`, `--owner-start` e `--start-delay`.
- Configuração persistida do endereço do servidor, nomes sanitizados e arquivo de palavras bloqueadas.
- Scripts de instalação systemd, atualização, empacotamento ARM64 e teste online ponta a ponta; deploy em Oracle Cloud ainda depende de acesso à VM.
- 38 testes automatizados, 9 cenários de LAN com processos reais e 2 cenários online com servidor + 3 clientes aprovados.

## 0.9.1 (2026-11-28): revisão de arte e 7 heróis

- Arte visual redesenhada do zero: heróis, tropas, estruturas, tiles, fundos parallax, decoração, projéteis, efeitos, ícones, retratos, emblemas e ícone PortMaster.
- 7 heróis jogáveis com identidade, paleta, animações, 5 habilidades, retrato, história e textos em pt_BR/en; partidas continuam com até 4 jogadores e 4 equipes.
- `tools/art/generate_art.py` gera a arte; `tools/gen_assets.py` gera apenas sons e música e não sobrescreve mais PNGs/manifesto.
- Seleção de herói com retrato e habilidades, novas flags de captura (`--hero`, `--screen`, `--map`) e validador de assets.
- 35 testes automatizados e 9 cenários de LAN com processos reais aprovados.

## 0.9.0 (2026-11-28): primeira versão jogável completa

- Simulação autoritativa a 30 Hz com 4 classes, 6 tropas, 8 fortificações, castelos (portão, torres, núcleo), captura de bandeiras, economia, progressão em 5 níveis e vitória por núcleo, por pontos ou por morte súbita.
- Modos Guerra de Castelos (2x2), Duelo, Quatro Reinos, Cooperativo, Treinamento e tutorial interativo.
- Três mapas em JSON, com gerador e validador.
- Multiplayer LAN com ENet:
  - descoberta por broadcast e conexão por IP;
  - lobby com bots;
  - predição e reconciliação;
  - reconexão por token e aviso de queda do host.
- Bots com dificuldade fácil, normal e difícil.
- Arte, fonte, sons e trilhas originais gerados por código.
- Interface em pt_BR e en, controles remapeáveis, estatísticas e conquistas cosméticas.
- Builds para Windows x64 (MSVC), Linux x64 e ARM64 (R36S, via Zig), pacote PortMaster.
