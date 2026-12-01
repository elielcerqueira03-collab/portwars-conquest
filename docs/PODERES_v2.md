# Poderes v2: kits próprios por herói

## O problema hoje
- Os 40 poderes usam só 12 tipos genéricos: golpe, pancada, investida, giro, projétil, chuva, barreira, bloqueio, esquiva, reparo, torreta e reforço de cerco.
- Três heróis têm o mesmo giro e quatro têm a mesma investida. O que muda entre eles é só o número.
- Nenhum poder tem animação própria, efeito visual próprio ou estado especial: não há veneno, marca, lentidão, invisibilidade, fúria ou carga.
- A ultimate (`special`, tecla E) é só mais um golpe com recarga longa. Não tem peso nem momento.

## A nova estrutura
Cada herói passa a ter cinco peças, todas exclusivas dele:

| Tecla | Peça | Papel |
|---|---|---|
| — | **Passiva** | Mecânica que define o estilo do herói |
| Q | **Habilidade 1** | Ferramenta principal, recarga curta (3–6 s) |
| W | **Habilidade 2** | Mobilidade, controle ou utilidade (6–10 s) |
| E | **Ultimate** | O momento épico, recarga de 45–60 s, com cena cinematográfica |
| F | **Defesa** | Bloqueio, esquiva ou contra-ataque próprio |

### Ultimate cinematográfica (vale para os 8)
Quando alguém solta a ultimate:
1. **Tela escurece:** o mundo escurece cerca de 70% em 0,15 s. O herói e quem ele vai atingir continuam iluminados.
2. **Faixa de corte de cena** atravessa a tela na diagonal, com o retrato HD do herói, o nome do poder e a cor dele. Dura cerca de 0,6 s, no estilo das cenas de especial de jogos de luta.
3. **Parada dramática:** só o herói fica congelado nesse 0,6 s, invencível. O resto do jogo continua; nada para para os outros jogadores.
4. **O golpe** sai com clarão branco, tremor forte e efeitos próprios do herói.
5. **Aviso para os outros:** o inimigo atingido vê o escurecimento e a faixa, e entende o que aconteceu.

Opção de acessibilidade: "Reduzir clarões", que já existe nas configurações, suaviza o escurecimento e o clarão.

### Estados novos (com ícone sobre o herói)
- **Lentidão:** move 25% a 40% mais devagar. O herói ganha um tom azulado.
- **Veneno:** dano ao longo do tempo, com gotas verdes.
- **Marca:** símbolo sobre a cabeça. Usada pelo Elyel e pelo Vithur.
- **Invisível:** o inimigo não vê o herói; o aliado vê ele translúcido.
- **Fúria:** o herói fica maior, com aura vermelha.
- **Provocado:** dano causado reduzido, com ícone de escudo quebrado.

---

## Elyel: Cavaleiro das Sombras
- **Passiva, Marca do Eclipse:** cada golpe põe uma marca violeta no alvo. Na 3ª marca, o alvo explode em sombra: dano extra e 30% de lentidão por 1,5 s.
- **Q, Onda Sombria:** finca a espada e solta uma onda de sombra que corre pelo chão, cresce e atravessa inimigos. Põe uma marca em cada um que atinge.
- **W, Passo das Sombras:** some num rasgo violeta e reaparece 70 px à frente, atravessando inimigos e cortando todos no caminho. Se acertar um alvo com 2 ou mais marcas, a recarga volta pela metade.
- **E (ULT), ECLIPSE:**
  - A tela escurece e um sol negro com coroa violeta nasce atrás do Elyel.
  - Ele some e reaparece 6 vezes em 1,2 s, cortando cada inimigo numa área grande. Os cortes cruzam a tela como riscos violetas.
  - No fim cai do alto, cortando para baixo. Fica invencível durante a ultimate.
- **F, Guarda Sombria:** bloqueio. O aparo perfeito (primeiros 0,2 s) teleporta o Elyel para as costas do atacante e devolve um golpe.

## Yohann: Arauto do Inverno
- **Passiva, Frio Cortante:**
  - Cada acerto dá uma carga de Gelado: 15% de lentidão por carga, até 3 cargas.
  - Com 3 cargas, o alvo congela por 1 s e fica com contorno de cristal.
- **Q, Estilhaço Glacial:** um cristal grande que voa e, ao bater, estoura em 5 fragmentos em leque.
- **W, Muralha de Cristal:**
  - Uma parede de gelo brota do chão em 0,2 s, com espinhos.
  - Bloqueia passagem e projéteis.
  - Quem estiver no lugar onde ela nasce é jogado para cima.
- **E (ULT), INVERNO ETERNO:**
  - A tela escurece e fica azul-gelo, com nevasca pesada e flocos grandes sobre a tela.
  - Uma esfera gigante de gelo cai do céu à frente dele (3 vezes o tamanho do herói).
  - Ao bater, congela todos os inimigos numa área enorme por 1,8 s e causa dano alto.
  - O chão fica com gelo por 4 s e escorrega.
- **F, Passo de Neve:** salto curto que deixa um clone de gelo no lugar. O clone explode em 0,6 s e dá 1 carga de Gelado em quem estiver perto.

## Pedragon: Guardião de Ferro
- **Passiva, Inabalável:** não sofre empurrão enquanto bloqueia. Ao bloquear um golpe pesado, ganha um escudo de 8% da vida máxima.
- **Q, Quebra-Terra:** a martelada levanta 3 pilares de pedra em sequência, à frente. Cada pilar joga os inimigos para cima.
- **W, Provocação de Ferro:**
  - Bate o martelo no escudo e solta uma onda de som.
  - Inimigos próximos ficam provocados: dano causado −40% por 3 s, e os bots são obrigados a mirar nele.
  - Ele ganha 30% de redução de dano.
- **E (ULT), JUÍZO DO MARTELO:**
  - A tela escurece. Pedragon salta para fora da tela e, 0,5 s depois, cai como um meteoro de ferro no ponto marcado.
  - A onda de choque pega quase a tela toda: atordoa por 1,5 s, com tremor máximo, rachaduras no chão e pedras voando.
- **F, Bastião:** crava o escudo no chão. Fica 1 s imóvel e invencível, e devolve os projéteis que batem.

## Leonhart: Leão Dourado
- **Passiva, Coração de Leão:** abaixo de 40% da vida, ganha 25% de dano e cura 15% do dano que causa. A juba brilha em fogo dourado.
- **Q, Bote do Leão:** salto em arco que cai sobre o inimigo com um corte em X dourado.
- **W, Dança do Rei:** 3 cortes giratórios seguidos, cada um maior que o anterior. O último lança os inimigos.
- **E (ULT), RUGIDO DO REI:**
  - A tela escurece em dourado e um leão espectral gigante de luz ruge atrás do Leonhart.
  - O leão avança pela tela junto com ele numa investida longa que atravessa todos e causa dano alto.
  - Aliados em volta ganham 30% de dano e de velocidade por 6 s.
  - O estandarte dourado fica fincado onde ele começou.
- **F, Rugido:** bloqueio. Ao bloquear um golpe, solta um rugido curto que empurra todos à frente.

## Brunor: Demolidor
- **Passiva, Fúria:**
  - Cada acerto enche a barra de Fúria.
  - Com a barra cheia, o próximo golpe é crítico garantido, quebra a guarda e causa o triplo de dano em estruturas.
- **Q, Demolidor:** salta e crava os dois machados no chão. A cratera joga os inimigos para cima e racha o terreno.
- **W, Ciclone de Machados:** gira com os dois machados por 1,5 s, andando e puxando os inimigos para o centro.
- **E (ULT), FÚRIA DO BERSERKER:**
  - A tela escurece em vermelho e o Brunor ruge com chamas saindo do corpo.
  - Por 7 s ele fica:
    - 30% maior;
    - com 50% a mais de dano;
    - imune a atordoamento;
    - curando 20% do dano que causa;
    - com o ataque básico mais rápido.
  - Durante esse tempo, cada passo faz o chão tremer.
- **F, Ira de Ferro:** rolamento que dá armadura: 50% menos dano por 2 s.

## Vithur: Víbora
- **Passiva, Peçonha:** os golpes envenenam: dano ao longo de 3 s, acumulando até 3 vezes. Golpe pelas costas é crítico.
- **Q, Dardo Venenoso:** dardo que, ao bater, deixa uma poça de veneno por 3 s.
- **W, Passo da Víbora:** some e reaparece atrás do inimigo mais próximo à frente, virado para as costas dele, e já com o próximo golpe crítico.
- **E (ULT), MIL PICADAS:**
  - A tela escurece em verde e o Vithur fica invisível.
  - Ele marca até 3 inimigos próximos com um olho verde.
  - 0,8 s depois, aparece nas costas de cada um, um por vez, e dá um golpe crítico com veneno máximo. Os riscos verdes cruzam a tela.
- **F, Véu Esmeralda:** solta uma fumaça verde e fica invisível por 2,5 s. Os bots perdem o alvo. Atacar quebra a invisibilidade.

## Danyel: Engenheiro de Cerco
- **Passiva, Engenhoca:**
  - As construções dele custam 20% menos e as torretas duram 50% mais.
  - Cada virote que acerta uma estrutura inimiga a deixa marcada, e ela leva 15% a mais de dano de todos.
- **Q, Virote Explosivo:** tiro carregado que gruda no alvo e explode 0,8 s depois, em área.
- **W, Torreta de Arremesso:** joga a torreta em arco. Ela se monta onde cai, com animação de montagem, e atira sozinha.
- **E (ULT), BOMBARDEIO DE CERCO:**
  - A tela escurece e aparece uma retícula vermelha de mira grande no chão à frente, com bipes.
  - 1 s depois caem 8 bombas de catapulta na área, uma atrás da outra, com explosões, fumaça e muito dano em estruturas.
- **F, Muralha Portátil:** bloqueio que monta um escudo de madeira e ferro na frente dele por 2 s. O escudo segura projéteis e protege os aliados atrás.

## Carolyna: Lança do Vento
- **Passiva, Ventania:** cada salto, dash ou acerto dá uma carga de vento, até 3. Com 3 cargas, a próxima estocada solta uma lâmina de vento que voa longe.
- **Q, Investida do Vento:** dash com a lança à frente que atravessa os inimigos e deixa um rastro de vento rosa.
- **W, Tornado:** gira a lança e cria um tornado que fica 1,2 s no lugar, jogando os inimigos para cima e segurando-os no ar.
- **E (ULT), LANÇA DOS CÉUS:**
  - A tela escurece em rosa e branco. A Carolyna salta para fora da tela.
  - Uma retícula marca o chão. 0,6 s depois ela cai como uma lança gigante de luz, com dano muito alto no centro.
  - 6 lanças de vento caem em volta e lançam todos para cima.
- **F, Esquiva do Vento:** esquiva longa, invencível, que dá 1 carga de vento.

---

## Como fica no código (resumo técnico)
- **Despacho por herói:** cada poder ganha um `id` próprio, tratado num despacho por herói (`src/game/powers.cpp`, novo), no lugar dos 12 tipos genéricos. Os números continuam em `data/classes/*.json`.
- **Animação:** sai do quadro da habilidade (`act` + `actTime`), que já é sincronizado.
- **Efeitos visuais:** vão por eventos novos: `EV_POWER` com herói, poder e fase, e `EV_ULT` para a cena. Ficam num módulo novo, `src/rendering/powers_fx.cpp`.
- **Estados novos** (lentidão, veneno, marca, fúria, invisível, provocado, cargas) entram no `Hero`.
- **Bots:** aprendem a usar cada poder (quando soltar a ultimate, quando usar a invisibilidade).
- **Testes novos:** cada poder, os estados e a ultimate.

### Rede
Os estados novos precisam ir no snapshot (`src/game/snapshot.*`) para o outro jogador ver. Por exemplo, a invisibilidade e o tamanho do Brunor na Fúria. Isso exige:
- mexer no snapshot;
- subir `PW_PROTOCOL` de 6 para 7;
- atualizar o servidor online.

Até a atualização, versões antigas e novas não jogam juntas online.

## Ordem de entrega
| Fase | O que entra |
|---|---|
| A | Sistema da ultimate cinematográfica e as 8 ultimates (**feito**, 2026-12-01; mais sons novos de combate) |
| B | Passivas, Q e W dos 8 heróis e os estados novos (**feito**, 2026-12-01) |
| C | Defesas próprias, bots usando tudo, balanceamento (bot contra bot), polimento e capturas (**feito**, 2026-12-01: defesas, bots e arena de balanceamento) |
