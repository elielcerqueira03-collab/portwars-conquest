# Servidor Online PortWars: Conquest

## Arquitetura

O `portwars_server` é um executável dedicado sem SDL. Ele abre uma **porta mestre UDP** (padrão `47900`) para descoberta/criação de salas e até **32 salas de jogo** nas portas `47901..47932`. Cada sala usa `HostSession` em modo dedicado (sem jogador local, `localSlot=-1`), com o mesmo fluxo de lobby/partida do host do jogo.

- Porta mestre: recebe `PWQD` (descoberta), `PWQC` (criar sala) e `PWQS` (status).
- Salas: cada sala ativa escuta em uma porta UDP própria via ENet/HostSession.
- Limites por IP na porta mestre: 80 pacotes/s, 4 criações/min, 8 conexões/criações por minuto. Excesso é descartado silenciosamente.
- Sala vazia: fechada após 60 s sem humano conectado. Salas fixas podem ser recriadas no boot/config.

## Configuração

Arquivo: `data/server/server.json`

```json
{
  "masterPort": 47900,
  "firstRoomPort": 47901,
  "maxRooms": 32,
  "motd": "PortWars: Conquest - servidor oficial",
  "badWords": "data/server/badwords.txt",

  "logFile": "server.log",
  "fixedRooms": [
    { "name": "Sala Fixa 1", "mode": 0, "mapId": "vale", "timeLimit": 15, "difficulty": 1 }
  ]
}
```

Campos:
- `masterPort`: porta UDP mestre.
- `firstRoomPort`: primeira porta de sala.
- `maxRooms`: quantidade máxima de salas (1..32).
- `motd`: mensagem de status.
- `badWords`: arquivo com palavras bloqueadas em nomes; caminho relativo é resolvido a partir da pasta que contém `data/`.
- `logFile`: caminho do log. Caminho relativo é resolvido na pasta gravável (`$XDG_DATA_HOME/portwarsconquest` ou `$HOME/.local/share/portwarsconquest` no systemd); para um local fixo, use um caminho absoluto.

- `fixedRooms`: opcional. Se vazio/ausente, nenhuma sala fixa é criada no boot.

Argumentos CLI:
- `--data <dir>`: pasta `data/`.
- `--config <arquivo>`: caminho do `server.json`.
- `--master-port <porta>`
- `--first-port <porta>`
- `--rooms <n>`

## Instalação (Ubuntu/Oracle Linux)

Pré-requisitos: pacote `PortWars-Server-ARM64.tar.gz` ou binário `portwars_server` + `data/` + `scripts/server/`.

1. Copie o pacote para a VM:
   ```bash
   scp -i <CAMINHO_CHAVE> dist/PortWars-Server-ARM64.tar.gz ubuntu@<IP_PUBLICO>:/tmp/
   ```
2. Extraia e instale:
   ```bash
   ssh -i <CAMINHO_CHAVE> ubuntu@<IP_PUBLICO>
   sudo mkdir -p /opt/portwars
   sudo tar -xzf /tmp/PortWars-Server-ARM64.tar.gz -C /opt/portwars --strip-components=1
   cd /opt/portwars
   sudo bash scripts/server/install.sh
   ```

O `install.sh`:
- cria usuário de sistema `portwars`;
- copia binário, `data/` e scripts para `/opt/portwars`;
- abre UDP `47900-47932` no iptables e salva com `netfilter-persistent` quando disponível;
- instala e habilita o serviço systemd `portwars-server`.

## Atualização

1. Envie o novo pacote:
   ```bash
   scp -i <CAMINHO_CHAVE> dist/PortWars-Server-ARM64.tar.gz ubuntu@<IP_PUBLICO>:/tmp/
   ```
2. Na VM:
   ```bash
   ssh -i <CAMINHO_CHAVE> ubuntu@<IP_PUBLICO>
   sudo rm -rf /tmp/portwars-server-update && sudo mkdir -p /tmp/portwars-server-update
   sudo tar -xzf /tmp/PortWars-Server-ARM64.tar.gz -C /tmp/portwars-server-update --strip-components=1
   cd /tmp/portwars-server-update
   sudo bash scripts/server/update.sh
   ```

O `update.sh` para o serviço, troca binário/data/scripts e reinicia.

## Teste local

No Windows, `scripts\build_windows.ps1` gera `builds\windows\portwars_server.exe`. Para validar servidor + 3 clientes em loopback:

```powershell
python scripts\test_online.py
```

O script cria `builds\online_tests\server.json` com portas isoladas, executa os cenários `status` e `match` e grava `builds\test_online_report.json`.

Para empacotar o binário ARM64 que vai para a VM:

```powershell
python scripts\build_cross.py r36s
python scripts\server\package_server.py
```

## Firewall Oracle Cloud


Além do iptables na VM, libere na Oracle Cloud (VCN > Security List/NSG da instância):

- Ingress Rule: `UDP`, source `0.0.0.0/0`, destination port `47900-47932`, descrição `PortWars dedicated server`.

Na VM:
```bash
sudo iptables -I INPUT -p udp --dport 47900:47932 -j ACCEPT
sudo netfilter-persistent save
```

## Logs e operação

- Serviço: `sudo systemctl status portwars-server`
- Logs do systemd: `sudo journalctl -u portwars-server -f`
- Log do servidor: por padrão `$XDG_DATA_HOME/portwarsconquest/server.log` (ou `$HOME/.local/share/portwarsconquest/server.log` no serviço); configure `logFile` com um caminho absoluto para trocar. Rotação simples em 1 MB (`server.log.1`).

- O log registra IP, criação/fechamento de sala, erros e início/fim de partida. Não registra outros dados pessoais.

## Servidor padrão do cliente

O cliente lê `data/online.json` (`{"defaultServer": "portwars.duckdns.org"}`). Se o jogador não configurou um servidor, o menu **Online** usa esse endereço; um servidor digitado nas configurações tem prioridade, e apagá-lo volta ao padrão. Para trocar de máquina (PC de casa → VM Oracle), basta apontar o nome DuckDNS para o novo IP, sem novo pacote.

O IP do nome é mantido por `scripts/duckdns/atualizar_duckdns.ps1` (lê nome e token de `%USERPROFILE%\.portwars\duckdns.txt`, fora do repositório). `scripts/duckdns/instalar_tarefa.ps1` cria a tarefa agendada que roda no logon e a cada 5 minutos. Na VM Linux, use o cron equivalente: `*/5 * * * * curl -s "https://www.duckdns.org/update?domains=portwars&token=<TOKEN>&ip="`.

## Segurança/Operação

- Não grave credenciais, chaves privadas ou OCIDs no repositório/pacote.
- Use placeholders `<IP_PUBLICO>` e `<CAMINHO_CHAVE>` em comandos.
- Mantenha o serviço rodando como usuário `portwars`, sem shell interativo.
