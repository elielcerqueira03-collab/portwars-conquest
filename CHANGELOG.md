# Changelog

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
