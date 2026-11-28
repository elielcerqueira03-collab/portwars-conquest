# Changelog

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
