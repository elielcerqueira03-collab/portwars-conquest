# DEVELOPMENT: etapas, decisões e estado real

Última atualização: 2026-11-28, versão 0.9.0.

## Ambiente usado

| Ferramenta | Uso |
|---|---|
| Windows 11, Visual Studio 2019 Build Tools (MSVC 14.29), CMake 3.20 + Ninja | build Windows x64 |
| Zig 0.13.0 | compilação cruzada aarch64 e x86_64 Linux, glibc 2.28 |
| SDL2 2.32.10, SDL2_image 2.8.12, SDL2_mixer 2.8.2 (pacotes VC oficiais), ENet 1.3.18 (fonte) | bibliotecas |
| Python 3.14 + Pillow | geradores de assets e mapas, proxy de rede, scripts de teste e empacotamento |

**Não havia R36S, WSL nem Docker disponíveis.** O executável ARM64 foi compilado e inspecionado (ELF aarch64, glibc ≤ 2.27, dependências SDL2 do sistema), mas **não foi executado em aparelho físico**.

## Etapas cumpridas

1. **Fundação:**
   - CMake e a biblioteca `pwcore`, sem SDL;
   - JSON, log, caminhos, idiomas, dados de balanceamento e mapas com grafo de navegação.
2. **Rede (feita junto com a simulação, sem adiar):**
   - ENet com servidor autoritativo, lobby, descoberta por broadcast e IP manual;
   - snapshots a 15 Hz, entradas com sequência, predição, reconciliação e interpolação;
   - reconexão por token e aviso de queda do host.
3. **Jogabilidade:**
   - física de plataforma com coyote time e jump buffer, 4 classes com 5 ações cada;
   - dano, bloqueio, crítico, atordoamento com imunidade, morte e renascimento com troca de classe e escolha de ponto;
   - captura de bandeiras, castelos (portão, torres, núcleo) e vitória por núcleo, por pontos ou por morte súbita.
4. **Estratégia:** economia de ouro e suprimentos com mecanismos para quem está atrás, 6 tropas com IA por função, 4 ordens, 8 fortificações com regras de território, reparo, cerco e bots com 3 dificuldades.
5. **Conteúdo:**
   - `tools/gen_assets.py`: sprites de 4 classes × 4 equipes × 18 quadros, 6 tropas, 12 estruturas × 3 estados, tiles de 3 temas, fundos em 4 camadas, decoração, ícones, fonte com acentos, 30 sons e 2 trilhas;
   - `tools/make_maps.py`: 3 mapas;
   - textos em pt_BR e en.
6. **Cliente:**
   - telas de título, menus, configuração de partida, LAN (criar, buscar, IP, nome), lobby, partida, resultados, treino, tutorial, estatísticas, configurações, remapeamento e créditos;
   - HUD, menu radial, placar e mapa tático.
7. **Portabilidade:** Windows (MSVC), Linux x64 e ARM64 (Zig com stubs das SDL2) e pacote PortMaster (`scripts/package.py`).
8. **Qualidade:** 34 testes automatizados, 9 cenários de rede com processos reais e proxy de latência e perda, medições de desempenho e RAM. Veja `docs/TESTES.md`.

## Decisões principais

- **Motor próprio em C++17 + SDL2**, como pede a especificação. Fica leve (binário de 0,8 MB) e tem controle total do laço de 30 Hz. Engines genéricas foram descartadas pelo peso no RK3326.
- **Host também no modo offline.** Partida local e LAN usam o mesmo código (`HostSession`), o que reduz a quantidade de bugs que só aparecem em rede.
- **Snapshot completo em vez de delta.** O tamanho medido fica entre 0,7 e 1,5 KB a 15 Hz (no máximo uns 25 KB/s por cliente), suficiente para Wi-Fi e muito mais simples e robusto contra perda. A compressão por delta fica como otimização futura.
- **Stubs das SDL2 para linkar sem sysroot.** O binário usa as SDL2 do firmware, que o ArkOS e o PortMaster já trazem. A libc++ vai embutida, sem conflito com a libstdc++ do sistema.
- **Assets por código (CC0):** nenhuma API de imagem nem asset de terceiros, e tudo é reproduzível com `python tools/gen_assets.py`.
- **Renascimento avançado ligado nos 3 mapas** (renascer em bandeira própria). Sem isso, os atacantes caminhavam 25 s até a frente e nenhuma partida terminava por núcleo.

## Balanceamento: observações reais

Medido em partidas só de bots (`portwars_headless --headless-local`), 15 min, sementes 1 a 5:

- **Ruínas (todos contra todos):** núcleos destruídos com frequência, e algumas partidas terminam antes do tempo.
- **Vale e Floresta (2 equipes):** bots de mesma força costumam chegar ao fim do tempo e decidir **por pontos** (núcleo, portões, bandeiras), como a especificação prevê. Algumas terminam por núcleo (Floresta, semente 2, em 363 s).
- **Ajustes já feitos:** impulso territorial (+10% de dano por bandeira de vantagem), ondas maiores a cada 5 minutos, cerco extra nas ondas após 8 minutos, tropas que não recuam em cerco, reparo mais caro e torres do castelo um pouco mais fracas.
- **Pendente:** calibrar com pessoas jogando. Os valores estão em `data/*.json` e não exigem recompilar, mas o host e os clientes precisam usar os mesmos arquivos (verificação por hash).

## Limitações conhecidas

- **Sem teste em hardware.** Falta conferir no R36S:
  - FPS real (meta de 60, com opção de 30);
  - mapeamento dos botões pelo `SDL_GAMECONTROLLERCONFIG` do PortMaster (há remapeamento no menu);
  - áudio;
  - Wi-Fi com adaptador USB.
- O build Linux x64 também **não foi executado**, pois não havia Linux disponível.
- **Migração de host** não foi implementada: se o anfitrião sair, todos voltam ao menu, como a especificação aceita.
- **Visibilidade:** a regra "sem revelar inimigos" vale só para o minimapa. Na tela principal, tudo que está no campo de visão aparece.
- Os nomes dos botões (A/B/X/Y) seguem a convenção posicional do SDL GameController e podem aparecer trocados em alguns firmwares. Basta remapear em Configurações → Controles.
- A trilha sonora tem 2 temas curtos em loop (título e batalha); vitória e derrota são jingles.
- Os modos Cooperativo e Treinamento usam os mapas de 2 equipes.

## Como continuar

1. Testar no R36S: instalar o zip, abrir com `--fps` (ou ligar no código) e anotar o FPS em partidas de 4 jogadores com 48 tropas.
2. Testar a LAN entre dois R36S: `portwars_headless --headless-host --wait 1` em um e `--headless-client --discover` no outro, depois pelo jogo normal.
3. Ajustar o balanceamento com pessoas em `data/`.

## Atualização 2026-11-28 (tarde)

- Bandeiras permanentes (estilo torres do LoL): capturada, nunca muda de dono; só se captura a próxima bandeira neutra a partir do próprio castelo.
- Pressão para fechar a partida: maioria das bandeiras a partir de 5 min ou portão inimigo derrubado dão ondas de elite (cavaleiro + cerco) e dano dobrado em portões e núcleo. Fase final aos 12 min favorece quem lidera em bandeiras. Castelo sem portão perde a cura e renasce 50% mais devagar.
- Teclado: Espaço pula; Q W E D F = ataque, habilidade 1, habilidade 2, especial, defesa; R menu; S reparar; Tab placar; Esc pausa. HUD mostra teclas quando o teclado está em uso.
- Janela do Windows ajustada à área útil do monitor.
- Dano reduzido: bots 45/65/85% conforme dificuldade; tropas causam 45% em heróis (data/balance.json: botDamage, unitVsHero).
- Medição bot x bot, 20 min, 15 partidas: 3 a 4 terminam por núcleo (6 a 11 min); as demais por pontos. Calibrar com pessoas.
