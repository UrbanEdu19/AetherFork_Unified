# core\config_manager.ps1
# Carregamento, salvamento e sincronizacao de perfis JSON com settings.ini do runtime.

function Get-AetherProfilesDir {
    param([string]$RootDir)
    return (Join-Path $RootDir "profiles")
}

function Get-AetherActiveConfigPath {
    param([string]$RootDir)
    return (Join-Path $RootDir "active_config.json")
}

function Get-AetherProfilesList {
    param([string]$RootDir)
    $dir = Get-AetherProfilesDir -RootDir $RootDir
    if (-not (Test-Path -LiteralPath $dir)) { return @() }
    return Get-ChildItem -LiteralPath $dir -Filter "*.json" | Sort-Object Name
}

function Import-AetherConfig {
    param(
        [Parameter(Mandatory = $true)][string]$Path
    )
    $raw = Get-Content -LiteralPath $Path -Raw -Encoding UTF8
    return ($raw | ConvertFrom-Json)
}

function Export-AetherConfig {
    param(
        [Parameter(Mandatory = $true)]$Config,
        [Parameter(Mandatory = $true)][string]$Path
    )
    $json = $Config | ConvertTo-Json -Depth 6
    Set-Content -LiteralPath $Path -Value $json -Encoding UTF8
}

function Initialize-AetherActiveConfig {
    param([string]$RootDir)
    $activePath = Get-AetherActiveConfigPath -RootDir $RootDir
    if (-not (Test-Path -LiteralPath $activePath)) {
        $defaultProfile = Join-Path (Get-AetherProfilesDir -RootDir $RootDir) "series_s_balanced_fg.json"
        if (Test-Path -LiteralPath $defaultProfile) {
            Copy-Item -LiteralPath $defaultProfile -Destination $activePath -Force
        }
    }
    return (Import-AetherConfig -Path $activePath)
}

function Sync-AetherSettingsIni {
    param(
        [Parameter(Mandatory = $true)][string]$RootDir,
        [Parameter(Mandatory = $true)]$Config
    )

    $dataDir = Join-Path $RootDir "runtime\data\7952987A"
    New-Item -ItemType Directory -Force -Path $dataDir | Out-Null
    $iniPath = Join-Path $dataDir "settings.ini"

    $lines = @(
        "; Gerado automaticamente pelo AetherFork Unified (config_manager.ps1)",
        "[picture]",
        "language = pt-BR",
        "resolution = $($Config.resolution)",
        "frame_rate = $($Config.frame_rate)",
        "upscaler = $($Config.upscaler)",
        "upscaler_mode = $($Config.upscaler_mode)",
        "upscaler_sharpening = $($Config.sharpening)",
        "frame_generation = $($Config.frame_generation)",
        "frame_generator = $($Config.frame_generator)",
        "reflex = $($Config.reflex)",
        "texture_detail = $($Config.texture_detail)",
        "",
        "[layer]",
        "keep_graphics_pipelines = off"
    )
    Set-Content -LiteralPath $iniPath -Value ($lines -join "`r`n") -Encoding UTF8
    return $iniPath
}
