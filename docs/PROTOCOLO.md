# Protocolo de rede (versão 1)

## Topologia

- **Cliente-servidor autoritativo.** O anfitrião roda a simulação e também joga. Os outros aparelhos são clientes e mandam apenas **intenções de entrada**.
- **Transporte:** ENet sobre UDP, com 2 canais:
  - canal 0: confiável e ordenado (lobby, ações, eventos);
  - canal 1: não confiável (entradas e snapshots).
- **Portas:** 47820/UDP para a partida e 47821/UDP para a descoberta. As duas são configuráveis em `config.json`.
- **Identificação:** o host recusa versão de protocolo diferente (`PW_PROTOCOL`) e dados diferentes (hash FNV-1a de `balance.json`, das classes, das tropas e das estruturas).

## Descoberta

| Sentido | Pacote |
|---|---|
| Cliente → broadcast 255.255.255.255:47821 (e 127.0.0.1) | `u32 "PWQD"`, `u16 protocolo`, `u32 nonce` (ms) |
| Host → cliente | `u32 "PWQR"`, `u16 protocolo`, `u32 nonce`, `str sala`, `str anfitrião`, `str mapa`, `u8 jogadores`, `u8 máximo`, `u8 modo`, `u8 emPartida`, `u16 portaDaPartida` |

O cliente calcula o ping a partir do nonce e repete a pergunta a cada 1 s. Uma sala some da lista depois de 4 s sem resposta.

## Mensagens (primeiro byte = tipo; inteiros little-endian; `str` = u8 tamanho + UTF-8)

| Tipo | Sentido | Canal | Conteúdo |
|---|---|---|---|
| HELLO (1) | C→S | 0 | `u32 magic`, `u16 protocolo`, `u32 hashDados`, `str nome`, `u32 tokenReconexão`, `u8 cosmético` |
| WELCOME (2) | S→C | 0 | `u8 slot`, `u32 token`, `u8 éReconexão` |
| REJECT (3) | S→C | 0 | `u8 motivo` (1 cheia, 2 versão, 3 dados, 4 em partida, 5 inválido) |
| LOBBY (4) | S→C | 0 | sala, modo, mapa, tempo, dificuldade, emPartida e 4 vagas: tipo, nome, equipe, classe, pronto, cosmético, ping, conectado |
| LOBBY_SET (5) | C→S | 0 | `u8 equipe`, `u8 classe`, `u8 pronto` |
| START (6) | S→C | 0 | `u32 semente` + configuração completa (modo, dificuldade, mapa, tempo, vagas) |
| INPUT (7) | C→S | 1 | `u8 n` (até 8) × (`u32 seq`, `i8 mx`, `i8 my`, `u16 botões`). As últimas 4 entradas vão repetidas em cada pacote para cobrir perdas |
| ACTION (8) | C→S | 0 | `u8 tipo` (recrutar, construir, ordem, classe, renascimento), `u8 arg`, `u8 arg2` |
| SNAPSHOT (9) | S→C | 1 | estado completo (abaixo) + eventos visuais desde o snapshot anterior |
| FEED (10) | S→C | 0 | eventos importantes: abates, capturas, castelos, saída e volta de jogadores, fim |
| TO_LOBBY (12) | S→C | 0 | revanche: todos voltam ao lobby sem recriar a sala |

## Snapshot

- Enviado a **15 Hz** (a cada 2 ticks de 30 Hz), sem confiabilidade e com fragmentação. O tamanho medido fica entre 0,7 e 1,5 KB.
- **Cabeçalho:** tick, tempo, tempo restante, morte súbita, estado, vencedor, número de equipes e bandeiras, limite de tropas.
- **Heróis** (máscara de presença):
  - estado e posição/velocidade em float;
  - temporizadores de pulo (para a predição);
  - vida, ouro, XP e recargas (0 a 255);
  - **última entrada processada (`lastSeq`)**, usada pelo cliente para reconciliar;
  - estatísticas e nome.
- **Tropas, estruturas e projéteis:** IDs únicos de 16 bits, posições quantizadas em 1/4 de pixel.
- **Bandeiras e equipes:** dono, progresso e suprimentos.

O leitor valida todos os limites (quantidades, tipos, equipes, fim exato do pacote). Um pacote inválido é descartado. Snapshots com tick menor ou igual ao último recebido também são descartados por serem obsoletos.

## Cliente

| Mecanismo | Como funciona |
|---|---|
| **Predição** | O herói local roda a mesma função de movimento do servidor (`simx::heroMove`), inclusive investida e esquiva |
| **Reconciliação** | A cada snapshot o herói volta ao estado do servidor, as entradas confirmadas (`seq` ≤ `lastSeq`) saem da fila e as pendentes são reaplicadas. A diferença visual é suavizada exponencialmente |
| **Interpolação** | As outras entidades são desenhadas cerca de 100 ms atrás do snapshot mais novo, interpolando entre os dois snapshots vizinhos |

## Host

| Situação | O que o host faz |
|---|---|
| Fila de entradas | Uma fila por jogador. Entradas com `seq` repetido ou atrasado são ignoradas. Se a fila crescer demais, as entradas são fundidas sem perder botões apertados |
| Limite de taxa | Até 200 mensagens por segundo por peer |
| **Desconexão** | Timeout do ENet de 4 a 8 s. Um bot assume o herói e um aviso vai para todos |
| **Reconexão** | HELLO com o token devolve o mesmo slot e reenvia START |
| **Saída do anfitrião** | Os clientes recebem a desconexão e voltam ao menu com o aviso `net.host_lost`. Migração de host não foi implementada |
