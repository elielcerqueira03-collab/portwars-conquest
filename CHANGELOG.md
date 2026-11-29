# Changelog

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
