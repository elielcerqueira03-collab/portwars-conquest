# Protocolo de rede (versão 2)

## Topologia

- **Cliente-servidor autoritativo.** Na LAN, um jogador roda a simulação e também joga. No modo online, um `HostSession` dedicado roda a simulação sem jogador local (`localSlot=-1`) e os clientes mandam apenas **intenções de entrada**.
- **Transporte:** ENet sobre UDP, com 2 canais:
  - canal 0: confiável e ordenado (lobby, ações, eventos);
  - canal 1: não confiável (entradas e snapshots).
- **Portas LAN:** 47820/UDP para a partida e 47821/UDP para a descoberta. As duas são configuráveis em `config.json`.
- **Portas online:** 47900/UDP para a porta mestre (status/criação) e 47901..47932/UDP para as salas dedicadas, configuráveis em `data/server/server.json`.
- **Identificação:** o host recusa versão de protocolo diferente (`PW_PROTOCOL = 2`) e dados diferentes (hash FNV-1a de `balance.json`, dos 7 heróis, das tropas e das estruturas).

## Porta mestre online

Inteiros little-endian; `str` = u8 tamanho + UTF-8. O nonce é o tempo em ms usado pelo cliente para medir ping e casar a resposta.

| Sentido | Magic | Conteúdo |
|---|---|---|
| Cliente → servidor:47900 | `PWQD` (`0x44515750`) | `u32 magic`, `u16 protocolo`, `u32 nonce` |
| Servidor → cliente | `PWQR` (`0x52515750`) | `u32 magic`, `u16 protocolo`, `u32 nonce`, `str sala(32)`, `str anfitrião(32)`, `str mapa(32)`, `u8 jogadores`, `u8 máximo`, `u8 modo`, `u8 emPartida`, `u16 portaDaPartida` |
| Cliente → servidor:47900 | `PWQC` (`0x43515750`) | `u32 magic`, `u16 protocolo`, `u32 nonce`, `str sala(32)`, `str jogador(32)`, `u8 modo`, `str mapa(32)`, `u8 tempoMin`, `u8 dificuldade` |
| Cliente → servidor:47900 | `PWQS` (`0x53515750`) | `u32 magic`, `u16 protocolo`, `u32 nonce` |
| Servidor → cliente | `PWQA` (`0x41515750`) | `u32 magic`, `u16 protocolo`, `u32 nonce`, `str versão(32)`, `u16 salas`, `u16 jogadores`, `str motd(128)` |
| Servidor → cliente | `PWQX` (`0x58515750`) | `u32 magic`, `u16 protocolo`, `u32 nonce`, `u8 motivo`, `str mensagem(64)` |

Motivos de `PWQX`: `1` sala cheia, `2` versão, `3` nome inválido, `4` limite de taxa, `5` palavra bloqueada. A versão anunciada em `PWQA` é `0.13.0`. A resposta `PWQR` mantém o mesmo formato da descoberta LAN; em sala dedicada, `anfitrião` é o nome do criador ou `Servidor`.

## Descoberta LAN

| Sentido | Pacote |
|---|---|
| Cliente → broadcast 255.255.255.255:47821 (e 127.0.0.1) | `u32 "PWQD"`, `u16 protocolo`, `u32 nonce` (ms) |
| Host → cliente | `u32 "PWQR"`, `u16 protocolo`, `u32 nonce`, `str sala`, `str anfitrião`, `str mapa`, `u8 jogadores`, `u8 máximo`, `u8 modo`, `u8 emPartida`, `u16 portaDaPartida` |

O cliente calcula o ping a partir do nonce e repete a pergunta a cada 1 s. Uma sala some da lista depois de 4 s sem resposta. O endereço digitado pelo jogador usa a mesma pergunta `PWQD`, enviada por unicast (`DiscoveryClient::startTarget`), em vez de broadcast.

## Mensagens (primeiro byte = tipo; inteiros little-endian; `str` = u8 tamanho + UTF-8)

| Tipo | Sentido | Canal | Conteúdo |
|---|---|---|---|
| HELLO (1) | C→S | 0 | `u32 magic`, `u16 protocolo`, `u32 hashDados`, `str nome`, `u32 tokenReconexão`, `u8 cosmético` |
| WELCOME (2) | S→C | 0 | `u8 slot`, `u32 token`, `u8 éReconexão` |
| REJECT (3) | S→C | 0 | `u8 motivo` (1 cheia, 2 versão, 3 dados, 4 em partida, 5 inválido) |
| LOBBY (4) | S→C | 0 | sala, modo, mapa, tempo, dificuldade, emPartida, `u8 dono` (`255` = sem dono) e 4 vagas: tipo, nome, equipe, herói (0 a 6), pronto, cosmético, ping, conectado |
| LOBBY_SET (5) | C→S | 0 | `u8 equipe`, `u8 classe`, `u8 pronto` |
| START (6) | S→C | 0 | `u32 semente` + configuração completa (modo, dificuldade, mapa, tempo, vagas) |
| INPUT (7) | C→S | 1 | `u8 n` (até 8) × (`u32 seq`, `i8 mx`, `i8 my`, `u16 botões`). As últimas 4 entradas vão repetidas em cada pacote para cobrir perdas |
| ACTION (8) | C→S | 0 | `u8 tipo` (construir, classe, renascimento, comprar, vender), `u8 arg`, `u8 arg2` |
| SNAPSHOT (9) | S→C | 1 | estado completo (abaixo) + eventos visuais desde o snapshot anterior |
| FEED (10) | S→C | 0 | eventos importantes: abates, capturas, castelos, saída e volta de jogadores, fim |
| END (11) | — | — | reservado; não usado nesta versão |
| TO_LOBBY (12) | S→C | 0 | revanche: todos voltam ao lobby sem recriar a sala |
| PLAYER_STATUS (13) | — | — | reservado; não usado nesta versão |
| CHAT (14) | — | — | reservado; não usado nesta versão |
| ROOM_CONFIG (15) | C→S | 0 | `u8 modo`, `u8 tempoMin` (0 ou 5..20), `u8 dificuldade`, `str mapa(32)`; só o dono em sala dedicada |
| SLOT_KIND (16) | C→S | 0 | `u8 slot`, `u8 tipo` (vazio, bot ou fechado); só o dono em sala dedicada |
| START_REQUEST (17) | C→S | 0 | sem corpo; só o dono em sala dedicada |
| KICK (18) | C→S | 0 | `u8 slot`; só o dono em sala dedicada |

As mensagens 15 a 18 são ignoradas quando o remetente não é `LobbyState::owner` ou quando a sala não é dedicada. O dono é o criador da sala e é transferido para outro humano conectado quando sai.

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

O leitor valida todos os limites (quantidades, tipos, equipes, herói e herói pendente de 0 a 6, fim exato do pacote). Um pacote inválido é descartado. Snapshots com tick menor ou igual ao último recebido também são descartados por serem obsoletos.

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
| **Saída do anfitrião (LAN)** | Os clientes recebem a desconexão e voltam ao menu com o aviso `net.host_lost`. Migração de host não foi implementada |
| **Saída do dono (online)** | Outro humano conectado herda `LobbyState::owner`; o `HostSession` dedicado continua na sala |
| **Fim da partida (online)** | Todos voltam ao lobby automaticamente após 20 s, sem recriar a sala |
