# scripts\setup-sdks.ps1
# Baixa e valida (SHA-256 + assinatura digital) os runtimes oficiais para runtime\bin\

param(
    [string]$RootDir = (Split-Path -Parent $PSScriptRoot)
)

$ErrorActionPreference = 'Stop'
$bin = Join-Path $RootDir "runtime\bin"
New-Item -ItemType Directory -Force -Path $bin | Out-Null

Write-Host "=== AetherFork Unified - Instalador de Runtimes Verificados (VODKA) ===" -ForegroundColor Cyan

$getRuntimes = Join-Path $PSScriptRoot "get-runtimes.ps1"
if (-not (Test-Path -LiteralPath $getRuntimes)) {
    throw "Script get-runtimes.ps1 nao encontrado em $PSScriptRoot"
}

& $getRuntimes -Destination $bin -Components D3D12,DLSS,DLSSRR,Streamline,MFG,FSR,XeSS,SDL3
if ($LASTEXITCODE -ne 0) {
    throw "Falha ao baixar/verificar runtimes (ExitCode: $LASTEXITCODE)."
}

Write-Host "`nConcluido! Todos os runtimes foram verificados com SHA-256 em $bin." -ForegroundColor Green
Write-Host "Agora execute AetherFork.cmd para configurar e jogar." -ForegroundColor Cyan
