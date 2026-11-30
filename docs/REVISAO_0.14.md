# Revisão completa da build 0.14.0

Data: 30/11/2026. Base: build `builds/windows` (0.14.0), código em `src/`, dados em `data/`.
Capturas tiradas da build atual: `docs/screenshots/revisao_0.14/`.
Referência de acabamento pedida: **Neon Abyss**. A ideia é trazer de lá a sensação de controle e a linguagem visual. A estrutura de jogo é outra: o Neon Abyss é um roguelite de tiro, e este jogo é ação e estratégia por objetivos.

---

## 0. Veredito

A base técnica é sólida: motor próprio leve, rede autoritativa com predição, 8 heróis, 4 mapas e 41 testes passando. O que separa o jogo de um acabamento "top" está em quatro frentes:

1. **Bugs que mudam o combate:**
   - a barreira deixa o herói quase imortal;
   - o bloqueio pode ser segurado para sempre;
   - o congelamento do Yohann não funciona em heróis;
   - uma habilidade do Pedragon não faz nada.
2. **Game feel:** o pulo é flutuante, o hitstop é desigual entre os dois lados e as entradas se perdem durante ele.
3. **Interface sem rigor de layout:**
   - textos se sobrepõem;
   - pixel art é ampliada em escala quebrada e girada;
   - os cartões são transparentes e o castelo do fundo vaza para dentro de todas as telas;
   - não há tela de seleção de herói de verdade;
   - a pausa não tem Configurações.
4. **Ninguém jogou ainda.** O DEVELOPMENT.md confirma: sem pessoas jogando e sem teste no R36S. Neon Abyss é bom porque foi ajustado jogando milhares de vezes, e nenhuma revisão de código substitui isso.

---

## 1. Resolução

**Como está:** o mundo é desenhado em **320×240** e ampliado 2× para a interface de **640×480**, com escala só por número inteiro (`gfx.cpp:97-99`) e tudo fixo em 4:3.

| Tela | Resultado atual | Avaliação |
|---|---|---|
| R36S (640×480) | 1:1, perfeito | Ótimo. É o alvo certo. |
| PC 1920×1080 em tela cheia | 2× = 1280×960 com faixas pretas de 320 px nas laterais e 60 px em cima e embaixo | Fraco: um terço da tela fica preto. |
| PC 2560×1440 | 3× = 1920×1440, faixas laterais | Aceitável |
| Janela no PC | 1280×960 numa tela 1080p (cabe com a barra) | Ok |

Problemas:

- **Campo de visão pequeno demais para um jogo de estratégia.** 320×240 mostra 20×15 tiles, e um herói de 32 px ocupa 1/7 da altura. O HUD (5 ícones + minimapa embaixo, barra de vida e recursos em cima) cobre cerca de 25% do mundo. O Neon Abyss mostra uns 30×17 tiles. Aqui o jogador nunca vê o que vem, nem tropa, nem projétil, nem portão.
- **Densidade de pixel misturada.** O mundo tem pixel de 2×2 e o texto da HUD e os nomes ("Bot Edmar") têm pixel de 1×1. É uma escolha válida, mas a fonte do corpo (`ui_body`, ~8 px de altura e traço fino) fica **ilegível numa tela de 3,5"**. O "Jogador" no canto da HUD mal aparece.
- **Escala quebrada nos menus**, que deixa pixels de tamanhos diferentes (o mesmo problema que a escala inteira do jogo evita):
  - retrato 96 → 68 px (`menus.cpp:893`);
  - herói 24 → 60 px, ou seja 2,5× (`menus.cpp:897`), e ainda usando a folha antiga `heroes.png` (24 px) quando o jogo usa `heroes32.png`;
  - cartão de vidro 280×250 esticado para 262×334 e **girado** −3° e +3,5° (`uiCard`). Pixel art girada fica serrilhada, e é o principal motivo de os menus parecerem "amadores".

Recomendação:

1. **R36S:** manter 320×240.
2. **PC:** criar um modo **16:9** com mundo de **427×240** e interface de **854×480**:
   - 1080p dá 2,25×. Usar escala inteira 2× com faixas de 47 px, ou a técnica "escala inteira + leve suavização final", que preenche a tela sem borrão visível;
   - exige ancorar a interface (esquerda, centro, direita) em vez das coordenadas fixas espalhadas hoje (`362`, `620`, `UI_W/2`...). É o trabalho estrutural mais importante da interface.
3. **Opção "Zoom do mundo" (Perto / Longe) no R36S:** 320×240 ou 400×300 com escala não inteira. Vale testar no aparelho. O Longe ajuda muito na leitura estratégica.
4. Subir a fonte do corpo para ~10-11 px com traço mais grosso, ou usar o contorno já desenhado na textura em vez de desenhar o texto 9 vezes.
5. Nos menus, **só escala inteira e nunca girar sprite**.

---

## 2. Menus e interface

### 2.1 Defeitos concretos (vistos nas capturas)

| Tela | Problema | Onde |
|---|---|---|
| Ajuste de partida (`setup.png`) | Nomes das 5 habilidades **sobrepostos** ("Golpe S̶M̶u̶r̶o̶..."): colunas de 76 px sem corte nem quebra | `menus.cpp:901-907` |
| Ajuste de partida | Título e subtítulo iguais ("Guerra de Castelos / Guerra de Castelos") | `menus.cpp:882` |
| Ajuste de partida | Herói escolhido por uma linha "Classe ◀ ▶", sem tela de seleção | — |
| Todas com cartão | Cartão translúcido: **o castelo do fundo aparece dentro do cartão** (bandeira rosa e janelas cortando o texto) | `uiCard` / `glass_card.png` |
| Principal, Ajuste, Config., Controles | Os 3 heróis de fundo passam **por baixo e por cima** do cartão e da lista | `drawBackdrop` |
| Principal | O cartão repete o nome do item ("Jogar" na lista e "Jogar" no cartão) e mostra "Jogador: Jogador" | — |
| Configurações | Percentual "60%" encostado na barra; aba Áudio com só 2 itens e um cartão enorme com o ícone genérico "A" e o texto "L1 / R1" | — |
| Rodapé (todas) | O quadradinho **"A" é sempre desenhado**, mesmo quando o texto fala em Esc, L1/R1 ou B | `uiFooter` (`menus.cpp:129`) |
| Rodapé | Mistura teclado ("Enter / Esc") e controle no mesmo texto; não detecta o dispositivo em uso de forma consistente | — |
| Controles | 12 linhas apertadas; os nomes dos botões invadem a arte; sem desenho do controle | — |
| Créditos | Parede de texto centralizado, com caminho interno de ferramenta ("tools/gen_assets.py") e uma linha vertical rosa atravessando o meio | — |
| Pausa | Só "Continuar" e "Sair da partida": **falta Configurações, Controles e Reiniciar** | `drawPause` (`hud.cpp:852`) |
| Pausa / Carregando | Cartão girado e translúcido de novo | — |
| Online | Estado vazio sem nenhum indicador de busca ou carregamento; conexão bloqueia a interface até 2 s (DNS síncrono) | `online.cpp:150-178` |
| Estatísticas | Conquistas sem estado claro de bloqueada/desbloqueada nem progresso | — |
| HUD | Texto pequeno e de baixo contraste; o número solto "150" sem rótulo; nenhum indicador de objetivo | `hud.cpp` |

### 2.2 Direção para chegar em "profissional"

Um **design system** curto, aplicado em todas as telas:

- **Grade fixa:** margens de 24 px, colunas com âncora, alturas de linha 32/40. Nada de coordenadas soltas.
- **Painéis opacos** (~92%) com uma borda neon de 1 px e um brilho (glow) atrás. O fundo do título fica **desfocado e escurecido** atrás de qualquer menu que não seja a abertura (pré-renderizar uma versão escura do fundo).
- **Sem rotação e só escala inteira.** O ar "dinâmico" vem de animação (entrada escalonada dos itens, deslize de 8 px com easing, brilho pulsando no item ativo), não de cartão torto.
- **3 tamanhos de texto e 4 cores com função fixa:**
  - título em dourado;
  - item em branco;
  - descrição em lilás claro;
  - destaque em ciano.
- **Glifos de botão reais** (A/B/X/Y/L1/R1 e teclas) desenhados como ícones e trocados automaticamente pelo último dispositivo usado.
- **Som em tudo:** mover, confirmar, voltar, erro, trocar de aba e abrir painel. A maioria desses já existe.

Telas que precisam nascer ou ser refeitas:

1. **Seleção de herói (a mais importante):**
   - grade 4×2 com os 8 retratos em escala inteira;
   - herói animado grande ao lado (`heroes32`, 3×);
   - barras de Vida, Dano, Alcance, Mobilidade e Dificuldade;
   - 5 habilidades em lista vertical com ícone, botão, nome e uma linha de descrição; a linha `describeAbility` já existe e não é mostrada;
   - um botão "ver demonstração" opcional.
   - Na LAN, os 4 jogadores escolhem nessa mesma tela, com indicação de pronto.
2. **Pausa:** Continuar, Configurações, Controles, Placar e objetivos, Sair. Em partida local, também **Reiniciar**.
3. **Configurações:**
   - abas com conteúdo de verdade:
     - Vídeo: tela cheia, escala, zoom do mundo, partículas, tremor, FPS;
     - Jogo: idioma, dificuldade padrão, dicas;
     - Acessibilidade: tamanho do texto, daltonismo nas cores de equipe, reduzir flashes;
   - prévia ao vivo e "Restaurar padrão" por aba.
4. **Resultado da partida:** linha do tempo com bandeiras, portões e boss, MVP e estatísticas por herói, XP e desbloqueios.
5. **Créditos:** rolagem automática com seções e música, sem caminhos de ferramenta.
6. **Primeira execução:** escolher idioma, ajustar o nome e oferecer o tutorial.

---

## 3. Jogabilidade

### 3.1 Bugs (confirmados no código)

1. **Barreira quase imortal.** `combat.cpp:110` faz `amt *= (1 - barrierMult)`, mas o `value` no JSON é 1,6 ou 2,0, o que dá fator negativo, e a linha 115 sobe o dano para 1. Cada golpe tira 1 de vida durante a barreira:
   - Yohann: 3,2 s a cada 9 s;
   - Vithur: 4 s;
   - Pedragon: 2 s.

   Correção: `amt *= 1 - std::min(value, 0.8f)` com o JSON em 0..1, ou transformar a barreira em escudo de vida.
2. **Bloqueio infinito.** `combat.cpp:513-516` só começa a recarga ao **soltar** o botão; `duration` e `value` do JSON são ignorados. O Elyel segura o bloqueio para sempre tomando cerca de 16% do dano.
3. **Congelamento do Yohann não pega em heróis.** O stun é aplicado antes (`combat.cpp:124`) e liga a imunidade, então o `if` do freeze (129) sempre falha.
4. **`iron_bulwark` (Pedragon) não faz nada.** É do tipo Block num slot de habilidade, e `fireAbility` não trata Block. Gasta 6 s de recarga sem efeito, e o bot ainda a usa.
5. **Portão reforçado ignorado:**
   - `gatesDown()` e `teamScore()` (`sim.cpp:57`, `206`) só contam ST_GATE;
   - não recebe a proteção inicial;
   - custa 160 e tem a mesma vida do portão comum.
6. **Entrada perdida no hitstop.** O `continue` em `sim.cpp:466` pula o `prevInput = input`: um toque rápido some. O stun da vítima continua correndo durante o hitstop.
7. Tropa corpo a corpo acerta alvo que já saiu do alcance (`units.cpp:164`).
8. Campos do JSON sem efeito:
   - a Chuva ignora stun, knock e gravity;
   - o veneno do `venom_bolt` não existe;
   - o `knockUp` dos projéteis não é usado.

### 3.2 Game feel (a parte "Neon Abyss")

O que faz o controle do Neon Abyss ser gostoso, e o que falta aqui:

| Pilar | Hoje | Mudar para |
|---|---|---|
| **Pulo** | Mesma gravidade (900) na subida e na queda; ~0,85 s no ar, flutuante | Gravidade 1,8× na queda, meia gravidade perto do ápice, pulo curto ao soltar o botão, `maxFall` 420 → 520 |
| **Resposta** | Pulo engolido durante a recuperação de slams (`mult > 0.2`, `physics.cpp:201`) | Buffer de 0,12 s que **sobrevive** à recuperação, e o pulo sai no primeiro quadro livre |
| **Descer da plataforma** | Qualquer toque para baixo derruba (`physics.cpp:198`); o direcional do R36S causa quedas sem querer | Baixo + pulo, ou baixo segurado por 3 ticks |
| **Hitstop** | Desigual (atacante 0,05-0,08 s, vítima 0,035-0,12 s); bater em estrutura não dá hitstop | Igual para os dois lados (~0,05-0,07 s, maior no crítico e no golpe final); estrutura com 0,03 s e faíscas |
| **Hitstun × controle** | Qualquer stun dá 1 s de imunidade, então o básico "gasta" o stun do slam | Hitstun leve sem imunidade; só stun e freeze pesados dão imunidade (diminishing returns) |
| **Cancelamentos** | Habilidade não cancela a recuperação do básico; o bloqueio não sai durante o golpe | Habilidade e esquiva cancelam a recuperação do básico |
| **Knockback** | Sobrescreve `vel.x`; o spin empurra o alvo para fora e perde acertos | Knockback pequeno nos acertos intermediários e grande só no último |
| **Feedback** | Flash, tremor e câmera lenta na morte já existem | Números de dano com cor por tipo, faíscas direcionais, "squash & stretch" no pulo e na aterrissagem, tremor direcional (não aleatório), vibração do controle (`SDL_GameControllerRumble`) |
| **Dash** | Só a esquiva | Considerar um dash curto universal com i-frames, que é o coração do Neon Abyss e resolve a falta de mobilidade dos frágeis |

### 3.3 Balanceamento

DPS do ataque básico × vida efetiva (vida × (60+def)/60):

| Herói | DPS | Vida efetiva | Leitura |
|---|---|---|---|
| Brunor | 86 | 208 | Forte demais |
| Pedragon | 76 | 275 | Forte demais |
| Elyel | 73 | 225 | O melhor do jogo (slam a cada 4 s + bloqueio infinito) |
| Vithur | 69 | 102 | Ok |
| Leonhart | 67 | 160 | Ok |
| Carolyna | 64 | 111 | Fraca |
| Yohann | 57 | 91 | Fraco (morre para o Brunor em ~1 s) |
| Danyel | 41 | 133 | Depende da torreta (duas no mapa ao mesmo tempo) |

- Os pesados têm o maior dano **e** a maior vida. A única contrapartida é a velocidade. Sugestão inicial: pesados com −15% de DPS e frágeis com +15% ou mais mobilidade.
- **Bola de neve:** bandeiras permanentes, +10% de dano por bandeira, recurso extra e domínio aos 5 min. Quem pega a frente cedo não perde mais. Precisa de mecanismo de virada: bandeiras retomáveis após 8 min, bônus de recompensa por derrubar o líder, ou um boss que favoreça quem está atrás.
- Bênção do Colosso para quem dá o último golpe favorece "roubar" o boss.
- Partidas de 15-20 min são longas para um portátil. Considerar 10 min como padrão.

### 3.4 IA dos bots

- Só enxergam herói a 160 px e atacam o mais próximo; não priorizam alvo com pouca vida.
- Não reagem a projéteis, então quem joga à distância mantém o bot afastado sem risco.
- Bloqueiam parados e só de frente: pular por cima e bater nas costas sempre funciona.
- Batem no portão durante a proteção inicial.
- Constroem ao acaso (`chooseBuild`).
- Nunca derrotam o Colosso.
- O Fácil não foge do Pisão.

### 3.5 Clareza para quem começa

Faltam na HUD:

- **"Capture a bandeira X primeiro"**: a bandeira fica cinza sem explicação;
- **contagem da proteção do castelo (4 min) e do domínio (5 min)**;
- **placar por pontos** durante a partida (bandeira 150, portão 200, núcleo 1000);
- seta indicando o próximo objetivo.

Até o minuto 4 o jogador não sabe o que deveria estar fazendo.

### 3.6 Visual em partida (leitura)

As capturas de Vale, Floresta e Santuário mostram fundos muito detalhados e saturados, e os heróis (32 px) e as tropas se perdem no meio. O Neon Abyss resolve isso com:

- fundo **escuro e dessaturado**, com as camadas de trás em tons frios;
- personagens com **contorno de 1 px** e luz de borda na cor da equipe;
- projéteis e efeitos **sempre** mais claros que o fundo, com brilho aditivo;
- inimigos com uma silhueta de cor que nunca aparece no cenário.

Aplicar aqui:

- passar as camadas de fundo por uma gradação mais escura;
- contorno de equipe nos heróis e tropas;
- brilho aditivo (`SDL_BLENDMODE_ADD`) nos projéteis e habilidades;
- nomes acima dos bots só quando perto ou mirados.

---

## 4. Parte técnica

### 4.1 Rede (prioridade alta, o servidor online é público)

1. `MSG_HELLO` não testa se o peer já tem slot (`session.cpp:408`): um cliente ocupa todos os slots.
2. Token de reconexão previsível (`session.h:142` começa em `0x5A17` + LCG). Qualquer um assume o herói de quem caiu no servidor online. Usar `std::random_device`.
3. `cosmetic` sem validação: `world_render.cpp:582` lê `cic[h.cosmetic]` fora do vetor (crash em todos os clientes) e permite usar cosmético não desbloqueado.
4. Sem prazo para o HELLO: 6 a 8 conexões vazias trancam uma sala.
5. `maximumPacketSize` do ENet não definido: aceita remontar até 32 MB.
6. Servidor mestre:
   - amplificação UDP (10 bytes geram até 32 respostas);
   - `limits_` cresce sem limite;
   - criação de sala com IP forjado.
7. `readSnapshot` não valida dono e equipe das bandeiras, tipos nem NaN.

### 4.2 Robustez

- **Save:** o "atômico" faz `remove` e depois `rename`, sem `fsync`. Desligar o R36S na chave pode apagar o save. Usar `MoveFileEx(...WRITE_THROUGH)` no Windows e `fsync` + `rename` no POSIX, e recuperar o `.tmp`.
- **Caminhos ANSI no Windows** (`paths.cpp`): com nome de usuário acentuado (comum no Brasil) o save falha. Usar `_wfopen` com UTF-8.
- **Controle desconectado:** botões ficam "presos" (`rawHeld_` não zera), não há hotplug e o jogo não pausa sozinho.
- Perder o foco da janela não limpa o input.
- Nomes cortados no meio de um caractere UTF-8 (`substr(0,15)`).

### 4.3 Desempenho no R36S (não medido ainda)

- **Escuridão do Santuário:** cerca de 1.340 `fill` por quadro. Pré-renderizar numa textura uma vez por mapa (1 chamada e mais suave).
- **Cortina de transição:** 960 `fill` de 1 px por quadro.
- **Texto com contorno:** desenha 9 vezes, e a HUD faz isso cerca de 30 vezes por quadro, com `std::to_string` a cada quadro. Fazer cache.
- Busca de glifo linear e troca de alpha/cor a cada sprite.

### 4.4 Testes, build e entrega

- `pwtests.exe` sem argumentos: **41/41 passam**. Mas `pwtests --data .` roda **0 testes e retorna sucesso** (falso verde).
- Não há testes do Santuário (portais, gêiseres, alçapões, água) nem uma partida completa nele.
- Os executáveis em `builds/` são das 19:22; `menus.cpp`, `hud.cpp` e `tests.cpp` mudaram às 19:36. A build pode estar desatualizada.
- CMake no Linux nativo quebra (alvos `SDL2_image::`/`SDL2_mixer::`); só o build cruzado funciona.
- Windows release abre console (`WIN32_EXECUTABLE OFF`).
- Música em WAV (3,6 MB): converter para OGG.
- Dev: `--demo castle --map ruinas` volta em silêncio para a abertura (Ruínas é só para todos contra todos). Deveria avisar.

---

## 5. Roteiro sugerido

| Fase | Conteúdo | Tamanho |
|---|---|---|
| **1. Correções** | Bugs 3.1 (1-6), rede 4.1 (1-5), falso verde dos testes, sobreposição do Setup, input ao desconectar o controle | 1-2 dias |
| **2. Game feel** | Pulo com gravidade dupla, hitstop simétrico + buffer, hitstun × controle, cancelamentos, descida de plataforma, vibração, passada de balanceamento | 2-3 dias + testes com pessoas |
| **3. Design system + telas** | Grade, painéis opacos, sem rotação, fontes maiores, glifos dinâmicos; **seleção de herói**, pausa completa, configurações reais, resultados, créditos | 4-6 dias |
| **4. Passada neon** | Fundos escuros, contorno de equipe, brilho aditivo, números de dano, HUD de objetivos | 3-4 dias |
| **5. 16:9 no PC + zoom no R36S** | Interface ancorada, modo 854×480, opção Perto/Longe | 3-4 dias |
| **6. Robustez e entrega** | Save seguro, UTF-8, servidor mestre, desempenho (escuridão, texto), testes do Santuário, OGG, rebuild e pacotes | 2-3 dias |
| **Contínuo** | **Jogar.** Sessões gravadas com 2-4 pessoas a cada fase, e teste no R36S físico | — |

As fases 1 e 2 dão o maior salto de qualidade por esforço. A fase 3 resolve a impressão de "não profissional" dos menus.
