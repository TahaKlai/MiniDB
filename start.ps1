Set-Location -LiteralPath $PSScriptRoot
$listener = Get-NetTCPConnection -LocalPort 50920 -State Listen -ErrorAction SilentlyContinue
if ($listener) { throw "Port 50920 occupied by PID $($listener.OwningProcess)" }
wsl.exe -d Ubuntu -- bash start.sh
exit $LASTEXITCODE
