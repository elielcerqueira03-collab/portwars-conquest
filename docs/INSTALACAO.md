# Instalação

## R36S e outros portáteis com PortMaster (aarch64)

**Requisitos:**
- Firmware com PortMaster: ArkOS, dArkOS, ROCKNIX ou AmberELEC.
- Bibliotecas `libSDL2-2.0.so.0`, `libSDL2_image-2.0.so.0` e `libSDL2_mixer-2.0.so.0`, que o ArkOS e o PortMaster normalmente já trazem.
- glibc 2.28 ou mais nova.

**Passos:**
1. Desligue o aparelho e coloque o cartão SD no computador. Use o cartão de jogos (o segundo, se o aparelho tiver dois).
2. Extraia `PortWars-Conquest-R36S-ARM64.zip` na **raiz** do cartão. Devem aparecer:
   - `ports/PortWars Conquest.sh`
   - `ports/portwarsconquest/` (executável, assets, data, conf, licenses)
3. Devolva o cartão, ligue o aparelho e abra **Ports → PortWars Conquest**. Se o item não aparecer, atualize a lista de jogos do frontend.
4. Para sair do jogo, use o menu ou aperte **Start + Select**.

**Onde ficam os arquivos:**
- Configurações, estatísticas e conquistas: `ports/portwarsconquest/conf/`.
- Registro da última execução: `ports/portwarsconquest/log.txt`.

**Se o firmware não tiver SDL2_image ou SDL2_mixer:** copie as versões aarch64 dessas bibliotecas para `ports/portwarsconquest/libs.aarch64/`. O script do port já as procura nessa pasta.

## Multiplayer na rede local

1. Coloque todos os aparelhos na **mesma rede Wi-Fi**. Um hotspot de celular funciona, desde que não tenha "isolamento de clientes".
   - O R36S comum não tem Wi-Fi: use um adaptador **Wi-Fi USB OTG** compatível com o firmware.
   - Não é preciso internet nem abrir portas no roteador.
2. Um jogador entra em **Multiplayer LAN → Criar sala**, escolhe o modo e o mapa e cria a sala. O IP dele aparece no lobby.
3. Os outros entram em **Buscar salas** e escolhem a sala. Se a busca não encontrar nada, use **Conectar por IP** com o IP mostrado no lobby.
4. Cada um escolhe equipe (esquerda/direita) e classe (X) e marca **pronto** (A). O anfitrião aperta **START**. Vagas vazias podem receber bots (Y).

**Portas UDP:**
- 47820: partida.
- 47821: descoberta de salas.

As duas podem ser alteradas em `conf/config.json` (`gamePort`, `discoveryPort`).

**Quedas de conexão:**
- Se um jogador cair, um bot assume o lugar. Ao reconectar (Conectar por IP ou Buscar salas), ele volta ao mesmo lugar.
- Se o anfitrião sair, todos voltam ao menu com um aviso.

## Windows

Extraia o `.zip` e rode `portwarsconquest.exe`. Use o argumento `--fullscreen` para tela cheia. Controles USB e Bluetooth são reconhecidos pelo SDL, e o teclado também funciona (veja CONTROLES.md).

## Linux x64

1. Instale as bibliotecas:
   ```bash
   sudo apt install libsdl2-2.0-0 libsdl2-image-2.0-0 libsdl2-mixer-2.0-0
   ```
2. Extraia o pacote e rode `./portwarsconquest.sh`.

## Nintendo Switch (homebrew)

Roda só em Switch desbloqueado, com Atmosphère e Homebrew Menu. Não é uma versão oficial da eShop.

1. Extraia o `PortWars-Conquest-Switch.zip`.
2. Copie a pasta `switch/` para a raiz do cartão SD. O jogo fica em `sdmc:/switch/PortWarsConquest/PortWarsConquest.nro`.
3. Abra o Homebrew Menu (segure R ao abrir um jogo) e escolha **PortWars: Conquest**.

**Como funciona:**
- **Dados:** vão dentro do `.nro`.
- **Saves e `log.txt`:** ficam em `sdmc:/switch/PortWarsConquest/`.
- **Tela:** ocupa a tela inteira em 16:9 (854x480 lógicos), no portátil e na TV. O mapa mostra mais dos lados, e os menus ficam centralizados. A ampliação é nítida: 2x sem filtro e depois redução suave.
- **Controles:** Joy-Con e Pro Controller funcionam como os controles do PC. O botão de baixo do losango confirma.
- **Rede:** LAN e online usam o Wi-Fi do console.

**Para compilar:**
```bash
python scripts/switch/fetch_devkitpro.py   # baixa o devkitPro mínimo (uns 120 MB) para third_party/devkitpro
python scripts/switch/build_switch.py      # gera builds/switch/PortWarsConquest.nro
```

## Testes de rede sem vídeo

O executável `portwars_headless` (incluído em todos os pacotes) roda host e clientes automáticos, útil para testar a rede entre aparelhos.

No aparelho que será o host:

```bash
./portwars_headless --headless-host --wait 1 --max-seconds 60
```

No outro aparelho:

```bash
./portwars_headless --headless-client --discover
```
