# Relatório de testes (2026-11-28)

## Aprovados (executados no Windows 11, x64)

**Unidade e integração: `builds/windows/pwtests.exe`, 34 de 34 aprovados.**

Esses testes cobrem:
- JSON, dados e balanceamento;
- mapas e navegação: de cada castelo dá para chegar a todas as bandeiras e portões inimigos;
- mapa inválido recusado;
- movimento, pulo, coyote time e jump buffer;
- portão que bloqueia só o inimigo;
- dano, empurrão e bloqueio; atordoamento sem travamento infinito; projéteis e limite do pool;
- morte, renascimento e troca de classe; nível;
- captura em 6 s e disputa; renda de ouro e suprimentos; recrutamento e limite de 12;
- tropas avançando e chegando aos portões nos 3 mapas;
- regras de construção (território, suprimentos, só no castelo, ocupado) e engenheiro mais rápido;
- reparo e destruição; vitória por núcleo; Quatro Reinos (último núcleo); pontuação e morte súbita;
- partidas completas de bots em 4 modos;
- desempenho da simulação;
- snapshot: ida e volta, 2.000 pacotes aleatórios recusados, pacote truncado recusado;
- serialização do lobby;
- salvamento com arquivo corrompido (cria backup e volta aos padrões);
- LAN real em loopback com 4 jogadores: entradas, ação confiável, queda, reconexão com o mesmo slot, revanche e queda do host;
- dados diferentes recusados; descoberta por broadcast.

**Rede com processos reais: `scripts/test_lan.py`, 9 de 9 aprovados.**

São 1 host e 3 clientes, cada um num processo, na mesma máquina. A latência, o jitter e a perda vêm do proxy `tools/netsim_proxy.py`.

| Cenário | Resultado |
|---|---|
| base | ~458 snapshots em 30 s por cliente (15 Hz), 4 heróis vistos |
| descoberta | sala encontrada por broadcast |
| latência 20 / 100 / 200 ms | aprovado; com 200 ms o ping medido foi de 214 a 216 ms e o erro médio de predição de 0,7 a 1,7 px (máximo de 49 px, corrigido suavemente) |
| perda 1% + jitter 15 ms | aprovado |
| perda 5% + jitter 25 ms | aprovado (424 a 436 snapshots em 30 s) |
| reconexão | cliente cai em 6 s, volta com o token e recebe o mesmo slot; o host registra a saída e a volta |
| queda do host | os 3 clientes detectam `net.host_lost` |

Relatório detalhado em `builds/test_lan_report.json`.

**Desempenho medido no PC** (o hardware real ainda precisa ser medido):

| Medida | Valor |
|---|---|
| Simulação | ~0,006 ms por tick com até 43 tropas (o orçamento a 30 Hz é de 33 ms) |
| Renderização | 60 FPS na demonstração |
| RAM | pico de 124 MB no Windows com Direct3D (meta: abaixo de 180 MB) |
| Snapshot | 0,7 a 1,5 KB |
| Pacote R36S | 4,2 MB (meta: abaixo de 100 MB) |

## Não executados / dependem de hardware

- Execução no **R36S**: o binário ARM64 foi compilado e validado como ELF aarch64 com glibc ≤ 2.27, mas não foi rodado. Faltam FPS, controles, áudio e Wi-Fi USB no aparelho.
- Execução do build **Linux x64** (não havia Linux disponível).
- LAN entre aparelhos físicos diferentes. Todos os testes de rede foram feitos na mesma máquina.

## Reprovados

Nenhum na execução final. Os bugs encontrados durante o desenvolvimento foram corrigidos e cobertos por testes:
- salto no ar mirando o lugar errado (tropas e bots);
- tropa congelada quando o alvo morria no meio do golpe;
- erro de conversão no Clang;
- JSON com BOM recusado.
