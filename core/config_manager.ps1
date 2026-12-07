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

function Set-AetherConfigDefaults {
    param([Parameter(Mandatory = $true)]$Config)

    $defaults = [ordered]@{
        # Imagem / Nitidez
        motion_blur                 = "off"
        exposure                    = "default"
        gamma                       = "default"
        directional_shadow_quality  = "default"
        global_illumination_quality = "default"
        # Camera / Controles
        mouse_camera                = "direct"
        mouse_camera_sens           = "0.0015"
        ads_sensitivity             = "1.0"
        vehicle_auto_center         = "auto"
        first_person                = $false
        # Performance avançada
        descriptor_stripes          = 1
        nvapi_cvv                   = "default"
        skip_bink                   = "0"
    }

    foreach ($k in $defaults.Keys) {
        if (-not ($Config.PSObject.Properties.Name -contains $k)) {
            $Config | Add-Member -MemberType NoteProperty -Name $k -Value $defaults[$k]
        }
    }
    return $Config
}

function Import-AetherConfig {
    param(
        [Parameter(Mandatory = $true)][string]$Path
    )
    $raw = Get-Content -LiteralPath $Path -Raw -Encoding UTF8
    $obj = $raw | ConvertFrom-Json
    return (Set-AetherConfigDefaults -Config $obj)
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

    $Config = Set-AetherConfigDefaults -Config $Config
    $dataDir = Join-Path $RootDir "runtime\data\7952987A"
    New-Item -ItemType Directory -Force -Path $dataDir | Out-Null
    $iniPath = Join-Path $dataDir "settings.ini"

    $upscalerModeIni = $Config.upscaler_mode
    if ($upscalerModeIni -match "^\d+(\.\d+)?$") {
        # settings.ini aceita nomes simbolicos; o valor float exato vai por LARP_UPSCALER_SCALE
        $upscalerModeIni = "balanced"
    }

    $lines = @(
        "; Gerado automaticamente pelo AetherFork Unified (config_manager.ps1)",
        "[picture]",
        "language = pt-BR",
        "resolution = $($Config.resolution)",
        "frame_rate = $($Config.frame_rate)",
        "upscaler = $($Config.upscaler)",
        "upscaler_mode = $upscalerModeIni",
        "upscaler_sharpening = $($Config.sharpening)",
        "exposure = $($Config.exposure)",
        "frame_generation = $($Config.frame_generation)",
        "frame_generator = $($Config.frame_generator)",
        "reflex = $($Config.reflex)",
        "texture_detail = $($Config.texture_detail)",
        "nvapi_cvv = $($Config.nvapi_cvv)",
        "first_person = $(if ($Config.first_person) { 'on' } else { 'off' })",
        "motion_blur = $($Config.motion_blur)",
        "gamma = $($Config.gamma)",
        "",
        "[untested]",
        "directional_shadow_quality = $($Config.directional_shadow_quality)",
        "global_illumination_quality = $($Config.global_illumination_quality)",
        "",
        "[layer]",
        "keep_graphics_pipelines = off"
    )
    Set-Content -LiteralPath $iniPath -Value ($lines -join "`r`n") -Encoding UTF8
    return $iniPath
}
