# scripts\setup-sdks.ps1
# Baixa as DLLs oficiais de D3D12 Agility SDK, AMD FSR 3 e NVIDIA DLSS para runtime\bin\

param(
    [string]$RootDir = (Split-Path -Parent $PSScriptRoot)
)

$ErrorActionPreference = 'Stop'
$bin = Join-Path $RootDir "runtime\bin"
$dlssDir = Join-Path $bin "dlss"
$fsrDir = Join-Path $bin "fsr"
$d3d12Dir = Join-Path $bin "D3D12"
New-Item -ItemType Directory -Force -Path $dlssDir, $fsrDir, $d3d12Dir | Out-Null

Write-Host "=== AetherFork Unified - Instalador de SDKs ===" -ForegroundColor Cyan

# 1. D3D12 Agility SDK (NuGet oficial Microsoft.Direct3D.D3D12 1.614.1+ / 1.615+)
if (-not (Test-Path (Join-Path $d3d12Dir "D3D12Core.dll"))) {
    Write-Host "[1/3] Baixando Microsoft D3D12 Agility SDK..." -ForegroundColor Yellow
    $tmp = Join-Path $env:TEMP "aether_d3d12.zip"
    $ext = Join-Path $env:TEMP "aether_d3d12"
    Invoke-WebRequest -Uri "https://www.nuget.org/api/v2/package/Microsoft.Direct3D.D3D12/1.614.1" -OutFile $tmp
    Expand-Archive -LiteralPath $tmp -DestinationPath $ext -Force
    Copy-Item -Path "$ext\build\native\bin\x64\*.dll" -Destination $d3d12Dir -Force
    Remove-Item $tmp, $ext -Recurse -Force -ErrorAction SilentlyContinue
    Write-Host "  D3D12 Agility SDK instalado!" -ForegroundColor Green
} else {
    Write-Host "[1/3] D3D12 Agility SDK ja presente." -ForegroundColor Green
}

# 2. AMD FidelityFX FSR 3.1 / Frame Gen
if (-not (Test-Path (Join-Path $fsrDir "amd_fidelityfx_loader_dx12.dll"))) {
    Write-Host "[2/3] Baixando AMD FidelityFX SDK (FSR 3.1 + Frame Gen)..." -ForegroundColor Yellow
    $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/releases/latest"
    $asset = $rel.assets | Where-Object { $_.name -match "\.zip$" } | Select-Object -First 1
    if ($asset) {
        $tmp = Join-Path $env:TEMP "aether_fsr.zip"
        $ext = Join-Path $env:TEMP "aether_fsr"
        Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $tmp
        Expand-Archive -LiteralPath $tmp -DestinationPath $ext -Force
        Get-ChildItem -LiteralPath $ext -Recurse -Filter "amd_fidelityfx*.dll" | Where-Object { $_.FullName -match "x64|bin" } | ForEach-Object {
            Copy-Item -LiteralPath $_.FullName -Destination $fsrDir -Force
        }
        Remove-Item $tmp, $ext -Recurse -Force -ErrorAction SilentlyContinue
        Write-Host "  AMD FSR instalado!" -ForegroundColor Green
    }
} else {
    Write-Host "[2/3] AMD FSR ja presente." -ForegroundColor Green
}

# 3. NVIDIA DLSS (Streamline SDK)
if (-not (Test-Path (Join-Path $dlssDir "nvngx_dlss.dll"))) {
    Write-Host "[3/3] Baixando NVIDIA Streamline / DLSS..." -ForegroundColor Yellow
    $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/NVIDIA-RTX/Streamline/releases/latest"
    $asset = $rel.assets | Where-Object { $_.name -match "streamline-sdk.*\.zip$" } | Select-Object -First 1
    if ($asset) {
        $tmp = Join-Path $env:TEMP "aether_sl.zip"
        $ext = Join-Path $env:TEMP "aether_sl"
        Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $tmp
        Expand-Archive -LiteralPath $tmp -DestinationPath $ext -Force
        Get-ChildItem -LiteralPath $ext -Recurse -Filter "nvngx_dlss*.dll" | ForEach-Object {
            Copy-Item -LiteralPath $_.FullName -Destination $dlssDir -Force
        }
        Remove-Item $tmp, $ext -Recurse -Force -ErrorAction SilentlyContinue
        Write-Host "  NVIDIA DLSS instalado!" -ForegroundColor Green
    }
} else {
    Write-Host "[3/3] NVIDIA DLSS ja presente." -ForegroundColor Green
}

Write-Host "`nConcluido! Agora execute AetherFork.cmd para configurar e jogar." -ForegroundColor Cyan
