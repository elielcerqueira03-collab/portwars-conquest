# Cria a tarefa agendada "PortWars DuckDNS" que roda atualizar_duckdns.ps1 no logon e a cada 5 minutos.
# Rode uma vez, no PowerShell normal (nao precisa ser administrador).
$script = Join-Path $PSScriptRoot "atualizar_duckdns.ps1"
$action = New-ScheduledTaskAction -Execute "powershell.exe" -Argument "-NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File `"$script`""
$t1 = New-ScheduledTaskTrigger -AtLogOn -User $env:USERNAME
$t2 = New-ScheduledTaskTrigger -Once -At (Get-Date) -RepetitionInterval (New-TimeSpan -Minutes 5)
$settings = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -StartWhenAvailable
Register-ScheduledTask -TaskName "PortWars DuckDNS" -Action $action -Trigger @($t1, $t2) -Settings $settings -Description "Mantem o nome DuckDNS do servidor PortWars no IP atual" -Force | Out-Null
Write-Host "Tarefa 'PortWars DuckDNS' criada. Rodando agora uma vez..."
Start-ScheduledTask -TaskName "PortWars DuckDNS"
Start-Sleep -Seconds 5
Get-Content (Join-Path $env:USERPROFILE ".portwars\duckdns.log") -Tail 1 -ErrorAction SilentlyContinue
