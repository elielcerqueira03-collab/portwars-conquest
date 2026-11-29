# Relatório de testes (2026-11-28, v0.10.0)

> **Reexecução em 2026-11-29, v0.13.0 (build limpo MSVC 2019 + CMake + Ninja):** 40 testes, **39 aprovados / 1 reprovado** (`movement_jump_gravity`, tests.cpp:194; ver DEVELOPMENT.md). O restante deste relatório é o histórico da v0.10.0.

## Aprovados (executados no Windows 11, x64)

**Unidade e integração: `builds/windows/pwtests.exe`, 38 de 38 aprovados.**

Esses testes cobrem:
- JSON, dados e balanceamento dos 7 heróis, além do layout de arte/heróis no manifesto;
- mapas e navegação: de cada castelo dá para chegar a todas as bandeiras e portões inimigos;
- mapa inválido recusado;
- movimento, pulo, coyote time e jump buffer;
- portão que bloqueia só o inimigo;
- dano, empurrão e bloqueio; atordoamento sem travamento infinito; projéteis e limite do pool;
- morte, renascimento e troca de herói; nível;
- captura em 6 s e disputa; renda de ouro e suprimentos; recrutamento e limite de 12;
- tropas avançando e chegando aos portões nos 3 mapas;
- regras de construção (território, suprimentos, só no castelo, ocupado) e diferenças de `buildSpeed` entre heróis;
- reparo e destruição; vitória por núcleo; Quatro Reinos (último núcleo); pontuação e morte súbita;
- partidas completas de bots em 4 modos;
- desempenho da simulação;
- snapshot: ida e volta, 2.000 pacotes aleatórios recusados, herói/classe pendente inválidos recusados, pacote truncado recusado;
- serialização do lobby;
- salvamento com arquivo corrompido (cria backup e volta aos padrões);
- LAN real em loopback com 4 jogadores: entradas, ação confiável, queda, reconexão com o mesmo slot, revanche e queda do host;
- dados diferentes recusados; descoberta por broadcast;
- protocolo mestre v2: `PWQD`/`PWQC`/`PWQS`/`PWQR`/`PWQX`/`PWQA`, nonce, versão, sanitização de nomes e pacotes truncados;
- `RoomServer`: criação/lista/status, limite de salas, versão incompatível e nomes vazios;
- sala dedicada: criador no slot 0, transferência de dono, configuração restrita ao dono, expulsão, início e retorno automático ao lobby.

**Assets: `python tools/art/validate_assets.py`, OK.** Confere dimensões, células não vazias, alpha dos fundos, slots de ícones, metadados dos 7 heróis e pranchas.

**Rede com processos reais: `scripts/test_lan.py`, 9 de 9 aprovados.**

São 1 host e 3 clientes, cada um num processo, na mesma máquina. A latência, o jitter e a perda vêm do proxy `tools/netsim_proxy.py`.

| Cenário | Resultado |
|---|---|
| base | ~454 a 456 snapshots em 30 s por cliente (14 a 15 Hz), 4 heróis vistos |
| descoberta | sala encontrada por broadcast; ~403 a 454 snapshots |
| latência 20 / 100 / 200 ms | aprovado; ping medido de ~35, ~119 e ~215 ms; erro médio de predição de 0 a 1,6 px (máximo de 47,9 px) |
| perda 1% + jitter 15 ms | aprovado (~451 a 455 snapshots em 30 s) |
| perda 5% + jitter 25 ms | aprovado (~345 a 442 snapshots em 30 s) |
| reconexão | cliente cai, volta com o token e recebe o mesmo slot; o host registra a saída e a volta |
| queda do host | os 3 clientes detectam `net.host_lost` |

Relatório detalhado em `builds/test_lan_report.json`.

**Online com processos reais: `python scripts\test_online.py`, 2 de 2 aprovados.**

O script sobe `portwars_server` com config própria em `builds/online_tests/server.json` e usa `portwars_headless` como criador e clientes.

| Cenário | Resultado |
|---|---|
| status | versão `0.10.0`, motd `Servidor de teste online`, 0 salas antes da criação |
| match | criador no slot 0 e 2 clientes nos slots 1 e 2; 115 a 120 snapshots em ~8 s; 3 heróis vistos por cliente; ping de ~14 a 16 ms; erro médio de predição 0 |

Relatório detalhado em `builds/test_online_report.json`.

**Builds e capturas nesta rodada:** Windows x64 (MSVC), Linux x64 e ARM64 R36S (Zig) compilaram, incluindo `portwars_server`; `scripts/package.py` gerou os 4 pacotes e `scripts/server/package_server.py` gera `dist/PortWars-Server-ARM64.tar.gz`. `--screenshot` passou a forçar janela lógica de `640x480` quando usado, e as capturas finais em `art_review/after/` foram gravadas nessa resolução.

**Desempenho medido no PC** (o hardware real ainda precisa ser medido):

| Medida | Valor |
|---|---|
| Simulação | ~0,008 ms por tick com até 44 tropas (medido nesta rodada; orçamento a 30 Hz: 33 ms) |
| Renderização | 60 FPS na demonstração (medição anterior, não repetida nesta rodada) |
| RAM | pico de 124 MB no Windows com Direct3D (medição anterior, não repetida nesta rodada) |
| Snapshot | ~649 a 701 bytes nos cenários de LAN e 759 bytes no teste sintético (medido nesta rodada) |
| Pacote R36S | 4,2 MB (medido nesta rodada; meta: abaixo de 100 MB) |
| Pacote Windows | 4,9 MB (medido nesta rodada) |
| Pacote Linux | 4,0 MB (medido nesta rodada) |

## Não executados / dependem de hardware

- Execução no **R36S**: o binário ARM64 foi compilado e validado como ELF aarch64 com glibc ≤ 2.27, mas não foi rodado. Faltam FPS, controles, áudio e Wi-Fi USB no aparelho.
- Execução do build **Linux x64** (não havia Linux disponível).
- LAN entre aparelhos físicos diferentes. Todos os testes de rede foram feitos na mesma máquina.
- Deploy e exposição pública do `portwars_server` na Oracle Cloud (VM, systemd, firewall e conexão externa); o teste online foi feito em loopback.

## Reprovados

Nenhum na execução final. Nesta rodada foram corrigidos:
- soma de dois ponteiros em `src/ui/hud.cpp` na tela de resultados;
- offset errado do byte de `pendingClass` em `snapshot_rejects_garbage`;
- nome do anfitrião em sala dedicada, que antes procurava um slot local inexistente;
- expulsão pelo dono, que antes exigia um slot local;
- expectativa do teste de transferência de dono: após a saída do criador, o terceiro cliente ocupa o slot 0.

Bugs corrigidos nas rodadas anteriores e cobertos por testes:
- salto no ar mirando o lugar errado (tropas e bots);
- tropa congelada quando o alvo morria no meio do golpe;
- erro de conversão no Clang;
- JSON com BOM recusado.
