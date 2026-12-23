# scripts\build-launcher.ps1
# Compila o launcher GUI moderno (AetherFork.exe) na raiz do projeto.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$proj = Join-Path $root "launcher\AetherFork.Launcher.csproj"
$outDir = Join-Path $root "launcher\bin\publish"

Write-Host "Compilando AetherFork.exe..." -ForegroundColor Cyan
dotnet publish $proj -c Release -r win-x64 -o $outDir --nologo
if ($LASTEXITCODE -ne 0) {
    throw "Falha ao compilar o launcher!"
}

Copy-Item -Path (Join-Path $outDir "AetherFork.exe") -Destination (Join-Path $root "AetherFork.exe") -Force
Write-Host "AetherFork.exe atualizado com sucesso na raiz: $root\AetherFork.exe" -ForegroundColor Green
