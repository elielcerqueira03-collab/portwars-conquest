# Changelog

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
