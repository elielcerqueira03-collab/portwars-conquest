# Atualiza o IP do nome DuckDNS do servidor PortWars.
# Le o dominio e o token de %USERPROFILE%\.portwars\duckdns.txt (fora do repositorio):
#   linha 1: nome sem ".duckdns.org" (ex.: portwars)
#   linha 2: token da conta DuckDNS
# Uso manual:  powershell -ExecutionPolicy Bypass -File atualizar_duckdns.ps1
$cfg = Join-Path $env:USERPROFILE ".portwars\duckdns.txt"
$log = Join-Path $env:USERPROFILE ".portwars\duckdns.log"
if (-not (Test-Path $cfg)) { Write-Host "Arquivo ausente: $cfg"; exit 1 }
$lines = @(Get-Content $cfg | ForEach-Object { $_.Trim() } | Where-Object { $_ -ne "" })
if ($lines.Count -lt 2) { Write-Host "duckdns.txt precisa de 2 linhas: nome e token"; exit 1 }
$domain = $lines[0] -replace '\.duckdns\.org$', ''
$token = $lines[1]
try {
    $r = Invoke-RestMethod -UseBasicParsing -TimeoutSec 20 -Uri "https://www.duckdns.org/update?domains=$domain&token=$token&ip="
} catch { $r = "ERRO: $($_.Exception.Message)" }
$line = "{0:yyyy-MM-dd HH:mm:ss} {1}.duckdns.org -> {2}" -f (Get-Date), $domain, $r
Add-Content -Path $log -Value $line
Write-Host $line
if ("$r" -ne "OK") { exit 1 }
