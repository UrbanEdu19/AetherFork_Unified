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
        # Imagem / Nitidez / HDR / Ultrawide
        motion_blur                 = "off"
        exposure                    = "default"
        gamma                       = "default"
        directional_shadow_quality  = "default"
        global_illumination_quality = "default"
        hdr                         = $false
        hdr_max_nits                = "auto"
        hdr_paper_white             = 150
        no_tearing                  = $false
        tearing                     = $true
        vsync                       = $false
        hide_pipeline_banner        = $false
        weather_fix                 = $false
        async_compute               = $false
        game_language               = "pt-BR"
        hud_placement               = "centered"
        hud_scale                   = "100%"
        upscaler_sharpener          = "rcas"
        ray_reconstruction          = "off"
        depth_of_field              = $true
        vignette                    = $true
        aim_vignette                = $true
        dark_edges                  = $true
        heat_haze                   = $true
        ultrawide                   = $false
        # Camera / Controles / DualSense
        mouse_camera                = "direct"
        mouse_camera_sens           = "0.0015"
        mouse_raw_thread            = $true
        turn_limit                  = $false
        ads_sensitivity             = "1.0"
        vehicle_auto_center         = "auto"
        first_person                = $false
        first_person_fov            = "default"
        panel_scale                 = "100%"
        overlay_theme               = "aether"
        parachute_guard             = $true
        aether_menu                 = $true
        # Recursos In-Game & Mods Unificados (AetherMandy, AetherRadio/Spotify, AetherWardrobe, AetherSwap, NativeControls)
        mandy_edition               = $false
        mandy_outfit_key            = "="
        aether_radio                = $true
        aether_radio_station        = "Aether FM"
        aether_radio_source         = "spotify"
        aether_radio_pause_unfocused = $false
        aether_radio_volume         = 80
        aether_radio_album_art      = $true
        aether_radio_continuous     = $false
        aether_radio_pause_on_start = $true
        aether_radio_world_radios   = $false
        aether_radio_controller_skip = $true
        aether_radio_auto_update    = "off"
        native_controls             = $false
        aether_mp                   = $false
        homestead                   = $true
        vise_enabled                = $false
        mod_bank_heist              = $false
        mod_leonida_patrol          = $false
        mod_flying_cars             = $false
        mod_extended_shops          = $false
        mod_garage_lens             = $false
        mod_help_me                 = $false
        mod_fruitbridge             = $false
        dlss_keep_sr                = $false
        aether_wardrobe             = $false
        aether_wardrobe_autobackup  = $true
        aether_swap                 = $false
        aether_swap_lucia           = "Lucia"
        aether_swap_jason           = "Jason"
        aether_swap_own_body        = $true
        record_priority             = $false
        sun_tile_pack               = $false
        ds_haptics                  = $true
        ds_touchpad                 = "auto"
        # Performance avancada / Memoria / Stream (VODKA v0.7.7)
        descriptor_stripes          = 1
        nvapi_cvv                   = "default"
        skip_bink                   = "0"
        dstorage_staging_mb         = "64"
        fg_backend                  = "ngx"
        mfg_unlocker                = $false
        reflex_sleep                = $true
        frame_warp                  = $false
        frame_warp_reach            = "1.9"
        wait_spin_us                = 20
        nvidia_shadow_replace       = "auto"
        residency_priority          = $true
        ownerless_views             = 1048576
        memory_orphans              = $true
        warm_manifest               = $true
        opt_release_held            = $true
        fast_heap_tables            = $true
        dsp_reverb                  = $true
        amd_glass_prepass           = $false
        driver_cache_trim           = $true
        audio_async                 = $true
        audio_cores                 = "fast"
        audio_mmcss                 = $false
        rt_fast_trace               = $true
        rt_compact_prebuilt         = $true
        copy_slab_reuse             = $true
        send_as_prepared            = $true
        thin_stream_yield           = $false
        sync_log                    = $false
        rain_fix                    = $false
        perf_alerts                 = "auto"
        draw_scale                  = "100%"
        hdr_peak_brightness         = 1000
        hdr_black_level             = 50
        hdr_brightness              = 50
        tree_tessellation_enabled   = "off"
        crowd_density               = "default"
        traffic_density             = "default"
        dlss_int8                   = $false
        thin_largest_first          = $true
        gpu_detile                  = $true
        compact_textures            = $true
        # Otimizacoes VODKA v0.8.0 / v0.8.1 (CPU Parallelism, EcoQoS, Frame Pacing & Overlay)
        disable_ecoqos              = $true
        pingpong_exchange           = $false
        subrender_workers           = "auto"
        lighting_split              = "on"
        p11_split                   = $true
        frame_catch_up              = $true
        flip_rebase                 = $true
        sl_reflex_sleep             = "auto"
        present_max_inflight        = 0
        overlay_opacity             = "80%"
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

    # Preserva quaisquer overrides customizados das secoes [picture], [untested] e [controller] ja salvos pelo menu F10
    $preservedPicture = @()
    $preservedUntested = @()
    $preservedController = @()
    $pictureManagedKeys = @(
        "resolution", "display_mode", "hdr", "hdr_peak_brightness", "hdr_black_level",
        "hdr_brightness", "hdr_paper_white", "frame_rate", "upscaler", "upscaler_mode",
        "upscaler_sharpening", "upscaler_sharpener", "ray_reconstruction", "frame_generation",
        "frame_generator", "reflex", "texture_detail", "depth_of_field", "first_person",
        "first_person_fov", "panel_scale", "perf_alerts", "draw_scale", "vignette",
        "aim_vignette", "dark_edges", "heat_haze", "motion_blur", "gamma", "full_reflections"
    )
    if (Test-Path -LiteralPath $iniPath) {
        $section = ""
        foreach ($existingLine in (Get-Content -LiteralPath $iniPath -ErrorAction SilentlyContinue)) {
            $trim = $existingLine.Trim()
            if ($trim -match "^\[([^\]]+)\]$") {
                $section = $Matches[1].ToLowerInvariant()
                continue
            }
            if (-not $trim -or ($trim -match "^[;#]")) { continue }
            if ($section -eq "picture" -and ($trim -match "^([^=\s]+)\s*=")) {
                $key = $Matches[1].ToLowerInvariant()
                if ($pictureManagedKeys -notcontains $key) {
                    $preservedPicture += $trim
                }
            } elseif ($section -eq "untested") {
                if ($trim -notmatch "^(directional_shadow_quality|global_illumination_quality|tree_tessellation_enabled)\s*=") {
                    $preservedUntested += $trim
                }
            } elseif ($section -eq "controller") {
                $preservedController += $trim
            }
        }
    }

    $lines = @(
        "; Gerado automaticamente pelo AetherFork Unified (config_manager.ps1)",
        "[picture]",
        "resolution = $($Config.resolution)",
        "display_mode = $(if ($Config.borderless) { 'borderless' } else { 'windowed' })",
        "hdr = $(if ($Config.hdr) { 'on' } else { 'off' })",
        "hdr_peak_brightness = $($Config.hdr_peak_brightness)",
        "hdr_black_level = $($Config.hdr_black_level)",
        "hdr_brightness = $($Config.hdr_brightness)",
        "hdr_paper_white = $($Config.hdr_paper_white)",
        "frame_rate = $($Config.frame_rate)",
        "upscaler = $($Config.upscaler)",
        "upscaler_mode = $upscalerModeIni",
        "upscaler_sharpening = $($Config.sharpening)",
        "upscaler_sharpener = $($Config.upscaler_sharpener)",
        "ray_reconstruction = $($Config.ray_reconstruction)",
        "frame_generation = $($Config.frame_generation)",
        "frame_generator = $($Config.frame_generator)",
        "reflex = $($Config.reflex)",
        "texture_detail = $($Config.texture_detail)",
        "depth_of_field = $(if ($Config.depth_of_field) { 'on' } else { 'off' })",
        "first_person = $(if ($Config.first_person) { 'on' } else { 'off' })",
        "first_person_fov = $($Config.first_person_fov)",
        "panel_scale = $($Config.panel_scale)",
        "perf_alerts = $($Config.perf_alerts)",
        "draw_scale = $($Config.draw_scale)",
        "vignette = $(if ($Config.vignette) { 'on' } else { 'off' })",
        "aim_vignette = $(if ($Config.aim_vignette) { 'on' } else { 'off' })",
        "dark_edges = $(if ($Config.dark_edges) { 'on' } else { 'off' })",
        "heat_haze = $(if ($Config.heat_haze) { 'on' } else { 'off' })",
        "motion_blur = $($Config.motion_blur)",
        "gamma = $($Config.gamma)",
        "full_reflections = on"
    )
    if ($preservedPicture.Count -gt 0) {
        $lines += $preservedPicture
    }
    $lines += @(
        "",
        "[untested]",
        "directional_shadow_quality = $($Config.directional_shadow_quality)",
        "global_illumination_quality = $($Config.global_illumination_quality)",
        "tree_tessellation_enabled = $($Config.tree_tessellation_enabled)"
    )
    if ($preservedUntested.Count -gt 0) {
        $lines += $preservedUntested
    }
    if ($preservedController.Count -gt 0) {
        $lines += ""
        $lines += "[controller]"
        $lines += $preservedController
    }
    Set-Content -LiteralPath $iniPath -Value ($lines -join "`r`n") -Encoding UTF8
    return $iniPath
}
