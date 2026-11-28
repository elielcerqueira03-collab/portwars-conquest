# PortWars: Conquest

Jogo **original** de ação e estratégia medieval em 2D, com câmera lateral e pixel art, feito para portáteis Linux como o **R36S** (pelo PortMaster), além de Windows e Linux.

Até **4 jogadores**, cada um no seu aparelho e na mesma rede local, disputam bandeiras, recrutam tropas, constroem defesas e invadem castelos. Vence quem destruir o núcleo inimigo.

![Partida no Vale dos Reinos](docs/screenshots/gameplay.png)

## Destaques

- **Modos:** Guerra de Castelos (2x2), Duelo (1x1), Guerra dos Quatro Reinos (todos contra todos), Cooperativo contra IA, Treinamento e tutorial interativo.
- **Classes:** Guerreiro, Arqueiro, Mago e Engenheiro, cada uma com ataque básico, 2 habilidades, especial e defesa.
- **Mapas:** Vale dos Reinos, Floresta Sombria e Ruínas dos Quatro Reis, todos em JSON editável.
- **Território e economia:** bandeiras capturadas em 6 s, ouro individual e suprimentos da equipe, com mecanismos para quem está atrás reagir.
- **Exército e fortificações:**
  - 6 tipos de tropa com IA por função e ordens rápidas (atacar, defender, seguir, reagrupar);
  - 8 fortificações, castelos com portão, torres e núcleo;
  - máquinas de cerco.
- **Multiplayer LAN real:**
  - servidor autoritativo em que um dos jogadores é o anfitrião;
  - descoberta de salas por broadcast ou conexão por IP;
  - lobby com bots nas vagas livres;
  - predição, interpolação e reconciliação;
  - reconexão com o mesmo lugar na partida.
- **Bots** com 3 níveis de dificuldade, navegação por grafo de plataformas e decisões por utilidade.
- **Idiomas:** português (padrão) e inglês. Controles remapeáveis, estatísticas e conquistas cosméticas.
- **Leve:** C++17 sobre SDL2; executável ARM64 de 0,8 MB e cerca de 4 MB de assets.

## Começar rápido

| Plataforma | Como rodar |
|---|---|
| R36S / PortMaster | Extraia `PortWars-Conquest-R36S-ARM64.zip` na raiz do cartão (pasta `ports/`) e abra **PortWars Conquest** no menu Ports. |
| Windows | Extraia `PortWars-Conquest-Windows-x64.zip` e rode `portwarsconquest.exe`. |
| Linux x64 | Extraia o `.tar.gz`, instale `libsdl2-2.0-0 libsdl2-image-2.0-0 libsdl2-mixer-2.0-0` e rode `./portwarsconquest.sh`. |

Detalhes em [docs/INSTALACAO.md](docs/INSTALACAO.md) e [docs/CONTROLES.md](docs/CONTROLES.md).

## Compilar

```powershell
powershell -ExecutionPolicy Bypass -File scripts\fetch_deps.ps1
```
```powershell
powershell -ExecutionPolicy Bypass -File scripts\build_windows.ps1
```
```powershell
python scripts\build_cross.py r36s
```
```powershell
python scripts\build_cross.py linux
```
```powershell
python scripts\package.py
```

No Linux nativo: `cmake -S . -B build && cmake --build build` (requer os pacotes de desenvolvimento do SDL2).

## Documentação

- [docs/ARQUITETURA.md](docs/ARQUITETURA.md): módulos, simulação, IA e renderização
- [docs/PROTOCOLO.md](docs/PROTOCOLO.md): protocolo de rede, portas e mensagens
- [docs/TESTES.md](docs/TESTES.md): relatório de testes e desempenho
- [DEVELOPMENT.md](DEVELOPMENT.md): etapas, decisões, estado real e limitações conhecidas

## Licenças

O código usa a licença MIT. Os assets são originais em CC0, gerados por `tools/gen_assets.py`. SDL2 usa zlib e ENet usa MIT (veja `licenses/`).
