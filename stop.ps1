Set-Location -LiteralPath $PSScriptRoot
wsl.exe -d Ubuntu -- bash stop.sh
exit $LASTEXITCODE
