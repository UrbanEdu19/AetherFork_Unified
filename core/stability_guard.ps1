# core\stability_guard.ps1
# Validacao pre-voo, protecoes anti-crash/anti-stutter e execucao controlada do runtime.

function Invoke-AetherNvProfileFix {
    param(
        [Parameter(Mandatory = $true)][string]$LarpExePath,
        [int]$SizeMb = 2048
    )
    Write-Host "`nSolicitando elevacao (UAC) para configurar NVIDIA Shader Heap ($SizeMb MiB)..." -ForegroundColor Yellow
    try {
        $p = Start-Process -FilePath $LarpExePath -ArgumentList "nvprofile" -Verb RunAs -PassThru -Wait
        if ($p.ExitCode -eq 0 -or $p.ExitCode -eq 3) {
            Write-Host "NVIDIA Shader Heap atualizado com sucesso!" -ForegroundColor Green
            return $true
        } else {
            Write-Host "Falha ao atualizar NVIDIA Shader Heap (ExitCode: $($p.ExitCode))." -ForegroundColor Red
            return $false
        }
    } catch {
        Write-Host "Elevacao UAC cancelada ou falhou: $($_.Exception.Message)" -ForegroundColor Red
        return $false
    }
}

function Test-AetherPreFlight {
    param(
        [Parameter(Mandatory = $true)]$Hw,
        [Parameter(Mandatory = $true)]$Config,
        [switch]$AutoPromptNvFix
    )

    $warnings = @()
    $errors = @()

    $binDir = Split-Path -Parent $Hw.LarpExePath
    $nestedSaves = Join-Path (Split-Path -Parent $binDir) "data\7952987A\saves\saves"
    if (Test-Path -LiteralPath $nestedSaves) {
        $warnings += "Pasta duplicada detectada em runtime\data\7952987A\saves\saves (pode impedir o jogo de ler seu save)."
    }
    $d3d12Core = Join-Path $binDir "D3D12\D3D12Core.dll"
    $sdl3Dll = Join-Path $binDir "SDL3.dll"
    if (-not (Test-Path -LiteralPath $d3d12Core)) {
        $errors += "Agility SDK (runtime\bin\D3D12\D3D12Core.dll) nao encontrado! Execute 'powershell -ExecutionPolicy Bypass -File .\scripts\setup-sdks.ps1' antes de jogar (causa erro D3D12SerializeVersionedRootSignature / XDXR)."
    }
    if (-not (Test-Path -LiteralPath $sdl3Dll)) {
        $errors += "runtime\bin\SDL3.dll nao encontrada! Execute 'powershell -ExecutionPolicy Bypass -File .\scripts\setup-sdks.ps1'."
    }
    if ($Hw.LarpExePath -match "OneDrive") {
        $warnings += "Projeto esta dentro da pasta OneDrive. Recomenda-se mover para C:\Jogos\AetherFork_Unified para evitar bloqueio de arquivos de cache/save e erros de caminho."
    }

    if (-not $Hw.GameExeExists) {
        $errors += "Executavel do jogo (game_scarlett_master.exe) nao encontrado. Configure o caminho da pasta do jogo."
    } elseif (-not $Hw.TtdbGraphicsOk) {
        $warnings += "Arquivo data\ttdb\graphics\ttdb_graphics.ttpf nao encontrado; pode causar crash 0x80000003 (+0x3e42541) ao entrar no mundo."
    }

    if ($Hw.IsNvidia -and ($null -eq $Hw.NvShaderHeapMb -or $Hw.NvShaderHeapMb -lt 2048)) {
        $msg = "NVIDIA Shader Heap atual ($($Hw.NvShaderHeapMb) MiB) < 2048 MiB. Causa principal de crash 0x887A0005!"
        if ($AutoPromptNvFix) {
            Write-Host "`n[PROTECAO ANTI-CRASH] $msg" -ForegroundColor Red
            $ans = Read-Host "Deseja corrigir para 2048 MiB agora (pede UAC)? [S/N]"
            if ($ans -match "^[sSyY]") {
                $null = Invoke-AetherNvProfileFix -LarpExePath $Hw.LarpExePath -SizeMb 2048
            } else {
                $warnings += $msg
            }
        } else {
            $warnings += $msg
        }
    }

    if ($Hw.RamGb -le 16 -and $Hw.CommitLimitGb -gt 0 -and $Hw.CommitLimitGb -lt 28) {
        $warnings += "Commit Limit do Windows ($($Hw.CommitLimitGb) GB) esta baixo para 16 GB RAM. Recomendado Pagefile 'Gerenciado pelo sistema' em SSD (>= 32 GB total)."
    }

    if ($Hw.VramMb -gt 0) {
        $safeMaxCard = $Hw.VramMb - 800
        if ([int]$Config.card_budget_mb -gt $safeMaxCard) {
            $warnings += "card_budget_mb ($($Config.card_budget_mb) MB) muito proximo da VRAM fisica ($($Hw.VramMb) MB). Ajustado automaticamente para $safeMaxCard MB."
            $Config.card_budget_mb = $safeMaxCard
        }
        if ($Hw.VramMb -le 10500 -and $Config.console -eq "series-x" -and [int]$Config.stream_budget_mb -gt 4500) {
            $warnings += "Series X com stream_budget_mb > 4500 MB em GPU de 10 GB pode causar travamentos/OOM. Recomendado: 3600-4000 MB + texture_detail = '1 level down'."
        }
    }

    if ($Config.console -eq "series-s" -and $Config.resolution -eq "2560x1440" -and [int]$Config.stream_budget_mb -lt 2400) {
        $warnings += "stream_budget_mb < 2400 MB em 1440p pode causar falhas pontuais de textura (recomendado: 3000-3600 MB)."
    }

    if ($Config.console -eq "series-s" -and $Config.upscaler_mode -eq "native" -and $Config.resolution -eq "1920x1080") {
        $warnings += "Series S nao suporta upscaler_mode 'native' em 1080p (crash +0x2219650). Ajustado para 'quality'."
        $Config.upscaler_mode = "quality"
    }

    if ($Hw.IsNvidia -and -not $Hw.HagsEnabled) {
        $warnings += "Agendamento de GPU acelerado por hardware (HAGS) esta desativado; recomendado ativar no Windows para DLSS Frame Generation e menor latencia."
    }
    if ($Config.frame_generation -ne "off" -and -not $Hw.DeveloperMode) {
        $warnings += "Modo de Desenvolvedor do Windows esta desativado; recomendado ativar (Configuracoes > Sistema > Para desenvolvedores) para melhor compatibilidade com Frame Generation / Streamline."
    }
    if (-not $Hw.GpuPrefHighPerf) {
        $warnings += "Mais de uma GPU detectada e $($Hw.LarpExePath) nao esta forcado para 'Alto Desempenho' nas Configuracoes Graficas do Windows (risco de 0xC0000409)."
    }
    if ($Hw.ConflictingApps -and $Hw.ConflictingApps.Count -gt 0) {
        $warnings += "Apps/overlays ativos que podem causar conflito ou queda de FPS: $($Hw.ConflictingApps -join ', ')."
    }

    if (Get-Command Test-AetherModsConflicts -ErrorAction SilentlyContinue) {
        $modWarnings = Test-AetherModsConflicts -Config $Config -RootDir (Split-Path -Parent $binDir | Split-Path -Parent)
        if ($modWarnings) { $warnings += $modWarnings }
    }

    return [PSCustomObject]@{
        Ok       = ($errors.Count -eq 0)
        Errors   = $errors
        Warnings = $warnings
    }
}

function Start-AetherGame {
    param(
        [Parameter(Mandatory = $true)][string]$RootDir,
        [Parameter(Mandatory = $true)]$Hw,
        [Parameter(Mandatory = $true)]$Config,
        [switch]$PreloadOnly
    )

    $pre = Test-AetherPreFlight -Hw $Hw -Config $Config -AutoPromptNvFix:(-not $PreloadOnly)
    if (-not $pre.Ok) {
        foreach ($e in $pre.Errors) { Write-Host "[ERRO] $e" -ForegroundColor Red }
        return 1
    }
    foreach ($w in $pre.Warnings) {
        Write-Host "[AVISO] $w" -ForegroundColor Yellow
    }

    $binDir = Join-Path $RootDir "runtime\bin"
    $cacheDir = Join-Path $RootDir "runtime\cache"
    $dataDir = Join-Path $RootDir "runtime\data"
    $logsDir = Join-Path $RootDir "runtime\logs"
    New-Item -ItemType Directory -Force -Path $cacheDir, $dataDir, $logsDir | Out-Null

    $Config = Set-AetherConfigDefaults -Config $Config
    $null = Sync-AetherSettingsIni -RootDir $RootDir -Config $Config

    # Limpa variaveis LARP_* herdadas para evitar contaminacao
    Get-ChildItem env:LARP_* -ErrorAction SilentlyContinue | ForEach-Object { Remove-Item "env:$($_.Name)" }

    # Caminhos e base do runtime
    $env:LARP_CACHE_DIR = $cacheDir
    $env:LARP_DATA_DIR = $dataDir
    $env:LARP_DLSS_PATH = Join-Path $binDir "dlss"
    $env:LARP_FSR_PATH = Join-Path $binDir "fsr"
    $slDir = Join-Path $binDir "streamline"
    if (Test-Path -LiteralPath $slDir) {
        $env:LARP_STREAMLINE_DIR = $slDir
    }
    $mfgDll = Join-Path $binDir "mfg\MFGUnlocker.dll"
    if ($Config.mfg_unlocker -and (Test-Path -LiteralPath $mfgDll)) {
        $env:LARP_MFG_UNLOCKER = $mfgDll
    }
    $dlssInt8Dir = Join-Path $binDir "dlss-int8"
    if ($Config.dlss_keep_sr) {
        $env:LARP_DLSS_KEEP_SR = "1"
    }
    if ($Config.dlss_int8 -and (Test-Path -LiteralPath $dlssInt8Dir)) {
        $env:LARP_DLSS_INT8 = "1"
        $env:LARP_DLSS_INT8_DIR = $dlssInt8Dir
    }
    if ($Config.crowd_density -and $Config.crowd_density -ne "default") {
        $env:LARP_CROWD_DENSITY = [string]$Config.crowd_density
    }
    if ($Config.traffic_density -and $Config.traffic_density -ne "default") {
        $env:LARP_TRAFFIC_DENSITY = [string]$Config.traffic_density
    }
    $env:LARP_SHADER_REPLACE = Join-Path $binDir "shader-replace"
    $env:LARP_LANGUAGE = "pt-BR"
    if ($Config.game_language) {
        $env:LARP_GAME_LANGUAGE = [string]$Config.game_language
    }

    # Video & Upscaling:
    # No VODKA, a resolucao precisa ser passada via LARP_RESOLUTION (a linha resolution do settings.ini e ignorada).
    if ($Config.resolution) {
        $env:LARP_RESOLUTION = [string]$Config.resolution
    }
    # Demais opcoes vao em settings.ini para permitir ajuste ao vivo no menu F10 dentro do jogo!
    # So passamos LARP_UPSCALER_SCALE se for escala numerica customizada (ex: 0.54, 0.62).
    if ($Config.upscaler_mode -match "^\d+(\.\d+)?$") {
        $env:LARP_UPSCALER_SCALE = [string]$Config.upscaler_mode
    }
    $env:LARP_DLSS_PRESET = [string]$Config.dlss_preset
    $env:LARP_SHARPENER = [string]$Config.upscaler_sharpener
    $env:LARP_RR = if ($Config.ray_reconstruction -eq "on") { "1" } else { "0" }
    $env:LARP_DEPTH_OF_FIELD = if ($Config.depth_of_field) { "1" } else { "0" }
    $env:LARP_VIGNETTE = if ($Config.vignette) { "1" } else { "0" }
    $env:LARP_AIM_VIGNETTE = if ($Config.aim_vignette) { "1" } else { "0" }
    $env:LARP_DARK_EDGES = if ($Config.dark_edges) { "1" } else { "0" }
    $env:LARP_HEAT_HAZE = if ($Config.heat_haze) { "1" } else { "0" }
    $env:LARP_ULTRAWIDE = if ($Config.ultrawide) { "1" } else { "0" }
    $env:LARP_FG_HUDLESS = if ($Config.fg_hudless) { "1" } else { "0" }
    $env:LARP_FG_PACE_MADE = if ($Config.fg_pace_made) { "1" } else { "0" }
    $env:LARP_DISPLAY_MODE = if ($Config.borderless) { "borderless" } else { "windowed" }
    $allowTearing = if ($Config.no_tearing) { $false } else { [bool]$Config.tearing }
    $env:LARP_TEARING = if ($allowTearing) { "1" } else { "0" }
    $env:LARP_VSYNC = if ($Config.vsync) { "1" } else { "0" }
    $env:LARP_HIDE_PIPELINE_BANNER = if ($Config.hide_pipeline_banner) { "1" } else { "0" }
    $env:LARP_WEATHER_FIX = if ($Config.weather_fix) { "1" } else { "0" }
    $env:LARP_ASYNC_COMPUTE = if ($Config.async_compute) { "1" } else { "0" }
    $env:LARP_HDR = if ($Config.hdr) { "1" } else { "0" }
    if ($Config.hdr -and $Config.hdr_max_nits -and $Config.hdr_max_nits -ne "auto") {
        $env:LARP_HDR_MAX_NITS = [string]$Config.hdr_max_nits
    }
    if ($Config.hdr -and $Config.hdr_paper_white) {
        $env:LARP_HDR_PAPER_WHITE = [string]$Config.hdr_paper_white
    }
    $env:LARP_HUD_PLACEMENT = [string]$Config.hud_placement
    $env:LARP_HUD_SCALE = [string]$Config.hud_scale
    $env:LARP_FG_BACKEND = [string]$Config.fg_backend
    $env:LARP_REFLEX_SLEEP = if ($Config.reflex_sleep) { "1" } else { "0" }
    $latewarpDll = Join-Path $binDir "dlss\nvngx_latewarp.dll"
    if (Test-Path -LiteralPath $latewarpDll) {
        $env:LARP_LATEWARP_PATH = $latewarpDll
    }
    if ($Config.frame_warp -and $Config.frame_warp_reach) {
        $env:LARP_FRAME_WARP_MAX_DEG = [string]$Config.frame_warp_reach
    }
    $env:LARP_NVIDIA_SHADOW_REPLACE = [string]$Config.nvidia_shadow_replace
    $env:LARP_SKIP_INTRO = if ($Config.skip_intro) { "1" } else { "0" }
    $env:LARP_SKIP_BINK = [string]$Config.skip_bink
    $env:LARP_RAIN_FIX = if ($Config.rain_fix) { "1" } else { "0" }

    # Memoria, VRAM & Anti-Pop-in
    $env:LARP_KEPT_MIPS_MB = [string]$Config.kept_mips_mb
    $env:LARP_HOST_RAM_FLOOR_MB = [string]$Config.host_ram_floor_mb
    $env:LARP_OWNERLESS_VIEWS = [string]$Config.ownerless_views
    $env:LARP_RESIDENCY_PRIORITY = if ($Config.residency_priority) { "1" } else { "0" }
    $env:LARP_MEMORY_ORPHANS = if ($Config.memory_orphans) { "1" } else { "0" }
    $env:LARP_OPT_COPY_BATCH = "1"
    $env:LARP_OPT_VIEW_MIRROR = "1"
    $env:LARP_OPT_LIST_REUSE = "1"
    $env:LARP_OPT_RELEASE_HELD = if ($Config.opt_release_held) { "1" } else { "0" }
    $env:LARP_FAST_HEAP_TABLES = if ($Config.fast_heap_tables) { "1" } else { "0" }
    if ($Config.dstorage_staging_mb -and $Config.dstorage_staging_mb -ne "auto") {
        $env:LARP_DSTORAGE_STAGING_MB = [string]$Config.dstorage_staging_mb
    }

    # Pipelines, Threads & Estabilidade
    $env:LARP_PIPELINE_WAIT_MS = [string]$Config.pipeline_wait_ms
    $env:LARP_WAIT_SPIN_US = [string]$Config.wait_spin_us
    $env:LARP_WARM_MANIFEST = if ($Config.warm_manifest) { "1" } else { "0" }
    $env:LARP_KEEP_DRAWN_PIPELINES = if ($Config.keep_drawn_pipelines) { "1" } else { "0" }
    $env:LARP_KEEP_WORLD_LOAD = if ($Config.keep_world_load) { "1" } else { "0" }
    $env:LARP_TEXTURE_AT_CACHE = if ($Config.texture_at_cache) { "1" } else { "0" }
    $env:LARP_COPY_MEMO = if ($Config.copy_memo) { "1" } else { "0" }
    $env:LARP_AUDIO_LOCK = if ($Config.audio_lock) { "1" } else { "0" }
    $env:LARP_DSP_REVERB = if ($Config.dsp_reverb) { "1" } else { "0" }
    $env:LARP_DESCRIPTOR_STRIPES = [string]$Config.descriptor_stripes
    if ($Config.nvapi_cvv -eq "on") { $env:LARP_CVV = "1" } elseif ($Config.nvapi_cvv -eq "off") { $env:LARP_CVV = "0" }
    if ($Hw.IsAmd) {
        $env:LARP_AMD_GLASS_PREPASS = if ($Config.amd_glass_prepass) { "1" } else { "0" }
    }

    # Camera / Controles / DualSense
    $env:LARP_MOUSE_CAMERA = [string]$Config.mouse_camera
    $env:LARP_MOUSE_CAMERA_SENS = [string]$Config.mouse_camera_sens
    $env:LARP_MOUSE_RAW_THREAD = if ($Config.mouse_raw_thread) { "1" } else { "0" }
    $env:LARP_TURN_LIMIT = if ($Config.turn_limit) { "1" } else { "0" }
    $env:LARP_ADS_SENS = [string]$Config.ads_sensitivity
    $env:LARP_VEHICLE_AUTO_CENTER = [string]$Config.vehicle_auto_center
    $env:LARP_DS_HAPTICS = if ($Config.ds_haptics) { "1" } else { "0" }
    $env:LARP_DS_TOUCHPAD = [string]$Config.ds_touchpad

    # Log de sistema (inspirado no larp-amd)
    $dlssNrDll = Join-Path $binDir "dlss\nvngx_dlssnr.dll"
    $dlssNrStatus = if (Test-Path -LiteralPath $dlssNrDll) { "Presente (DLSSNR/DLSS5)" } else { "Ausente" }
    $sysLogPath = Join-Path $logsDir "system.log"
    $sysInfo = @(
        "Timestamp: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')",
        "GPU: $($Hw.GpuName) | VRAM: $($Hw.VramMb) MB | NVIDIA=$($Hw.IsNvidia) | AMD=$($Hw.IsAmd)",
        "CPU Threads: $($Hw.CpuThreads) | RAM: $($Hw.RamGb) GB | Commit Limit: $($Hw.CommitLimitGb) GB",
        "Profile: $($Config.profile_name) | Console: $($Config.console) | Res: $($Config.resolution)",
        "Upscaler: $($Config.upscaler) ($($Config.upscaler_mode)) | FG: $($Config.frame_generation) ($($Config.frame_generator)) | nvngx_dlssnr.dll: $dlssNrStatus"
    )
    Set-Content -LiteralPath $sysLogPath -Value ($sysInfo -join "`r`n") -Encoding UTF8

    if ($Config.dstorage_workers -and $Config.dstorage_workers -ne "auto") {
        $env:LARP_DSTORAGE_WORKERS = [string]$Config.dstorage_workers
    }
    if ($Config.preload_threads -and $Config.preload_threads -ne "auto") {
        $env:LARP_PRELOAD_THREADS = [string]$Config.preload_threads
    }

    # Otimizacoes nativas do motor VODKA v0.7.7 (DXCache Trimmer, Audio P-Cores, RT Fast Trace & Compact, Copy Slab Reuse, Send As Prepared)
    $env:LARP_DRIVER_CACHE_TRIM = if ($Config.driver_cache_trim) { "1" } else { "0" }
    $env:LARP_AUDIO_ASYNC = if ($Config.audio_async) { "1" } else { "0" }
    if ($Config.audio_cores) {
        $env:LARP_AUDIO_CORES = [string]$Config.audio_cores
    }
    $env:LARP_AUDIO_MMCSS = if ($Config.audio_mmcss) { "1" } else { "0" }
    $env:LARP_THIN_LARGEST_FIRST = if ($Config.thin_largest_first) { "1" } else { "0" }
    $env:LARP_THIN_STREAM_YIELD = if ($Config.thin_stream_yield) { "1" } else { "0" }
    $env:LARP_GPU_DETILE = if ($Config.gpu_detile) { "1" } else { "0" }
    $env:LARP_COMPACT_TEXTURES = if ($Config.compact_textures) { "1" } else { "0" }
    $env:LARP_COPY_SLAB_REUSE = if ($Config.copy_slab_reuse) { "1" } else { "0" }
    $env:LARP_COPY_SLAB_BINS = "1"
    $env:LARP_COPY_SLAB_BUDGET = "1"
    $env:LARP_THIN_STEAL_SMALLEST = "1"
    $env:LARP_THIN_TAIL_BOOST = "1"
    $env:LARP_THIN_PREFIX_FLUSH = "1"
    $env:LARP_THIN_SPIN_US = "40"
    $env:LARP_THIN_EARLY_PRIORITY = "1"
    $env:LARP_THIN_BOOST_CAP_STREAMING = "1"
    $env:LARP_SUBRENDER_FAST_POP = "1"
    $env:LARP_SUBRENDER_BOOST_PRIORITY = "1"
    $env:LARP_SUBRENDER_TARGETED_WAKE = "1"
    $env:LARP_SUBRENDER_LATE_PRODUCER = "1"
    $env:LARP_COALESCE_SENDS = "1"
    $env:LARP_RT_COMPACT_PREBUILT = if ($Config.rt_compact_prebuilt) { "1" } else { "0" }
    if (-not $env:RUST_LOG) {
        $env:RUST_LOG = "info"
    }
    if ($Config.sync_log) {
        $env:LARP_SYNC_LOG = "1"
    }
    if ($Hw.RamGb -le 16 -and (-not $env:MIMALLOC_PURGE_DELAY)) {
        $env:MIMALLOC_PURGE_DELAY = "10"
    }
    # No VODKA v0.7.7, LARP_SEND_AS_PREPARED=1 (adaptive sendprep splitting) e o padrao de alta performance
    if ($null -ne $Config.send_as_prepared -and (-not $Config.send_as_prepared)) {
        $env:LARP_SEND_AS_PREPARED = "0"
    } else {
        $env:LARP_SEND_AS_PREPARED = "1"
    }
    $env:LARP_RT_FAST_TRACE = if ($Config.rt_fast_trace) { "1" } else { "0" }

    # Otimizacoes VODKA v0.8.0 / v0.8.1 (Paralelismo CPU, EcoQoS, Pacing & Reflex Sleep)
    $env:LARP_DISABLE_ECOQOS = if ($Config.disable_ecoqos) { "1" } else { "0" }
    $env:LARP_PINGPONG_EXCHANGE = if ($Config.pingpong_exchange) { "1" } else { "0" }
    if ($Config.subrender_workers -and $Config.subrender_workers -ne "auto") {
        $env:LARP_SUBRENDER_WORKERS = [string]$Config.subrender_workers
    }
    if ($Config.lighting_split -eq "off") {
        $env:LARP_LIGHTING_SPLIT = "0"
    } else {
        $env:LARP_LIGHTING_SPLIT = "1"
        if ($Config.lighting_split -eq "3way") { $env:LARP_LIGHTING_SPLIT_3WAY = "1" }
        elseif ($Config.lighting_split -eq "4way") { $env:LARP_LIGHTING_SPLIT_4WAY = "1" }
    }
    $env:LARP_P11_SPLIT = if ($Config.p11_split) { "1" } else { "0" }
    $env:LARP_FRAME_CATCH_UP = if ($Config.frame_catch_up) { "1" } else { "0" }
    $env:LARP_FLIP_REBASE = if ($Config.flip_rebase) { "1" } else { "0" }
    if ($Config.sl_reflex_sleep) {
        $env:LARP_SL_REFLEX_SLEEP = [string]$Config.sl_reflex_sleep
    }
    if ([int]$Config.present_max_inflight -gt 0) {
        $env:LARP_PRESENT_MAX_INFLIGHT = [string]$Config.present_max_inflight
    }

    # Otimizacoes de CPU/GPU (cull-first e upload arenas compartilhadas)
    $env:LARP_CULL_FIRST = "1"
    $env:LARP_UPLOAD_ARENA_SHARED = "1"
    $env:LARP_HEAP_GROW_ONE = "1"
    $env:LARP_ASYNC_RESIDENT = "1"
    $env:LARP_UPLOAD_ARENA_AHEAD = "1"
    $env:LARP_UPLOAD_HEAP_RETAIN = "1"

    # Diagnostico & Watchdog (no VODKA, LARP_D3D12_DRED usa .is_some(), entao so definimos se ativo!)
    if ($Config.d3d12_dred) {
        $env:LARP_D3D12_DRED = "1"
    }
    if ($Config.stacks_at_kill) {
        $env:LARP_STACKS_AT_KILL = "1"
    }
    if (-not $Config.title_watchdog) {
        $env:LARP_TITLE_WATCHDOG = "0"
    }
    $env:LARP_PERF_OVERLAY = [string]$Config.perf_overlay
    if ($Config.panel_scale) {
        $env:LARP_PANEL_SCALE = [string]$Config.panel_scale
    }
    if ($Config.overlay_theme) {
        if ($Config.overlay_theme -eq "aether") {
            $env:LARP_OVERLAY_THEME = "aether;accent=#22d3ee;bg=#070d18;bg-elevated=#0d1626;surface=#132038;surface-hover=#1b2d4d;border=#243b61;ok=#34d399;warn=#fbbf24"
        } else {
            $env:LARP_OVERLAY_THEME = [string]$Config.overlay_theme
        }
    }
    if ($Config.overlay_opacity) {
        $env:LARP_OVERLAY_OPACITY = [string]$Config.overlay_opacity
    }

    # Garante que o menu F4 (AetherMenu) siga o mesmo padrao visual Aether + PT-BR
    $aetherMenuIni = Join-Path $binDir "mods\AetherMenu\settings.ini"
    if (($Config.overlay_theme -eq "aether") -and (Test-Path -LiteralPath $aetherMenuIni)) {
        $iniRaw = Get-Content -LiteralPath $aetherMenuIni -Raw -ErrorAction SilentlyContinue
        if ($iniRaw) {
            $iniUpdated = $iniRaw -replace "(?m)^theme_file=.*$", "theme_file=aether.ini"
            $iniUpdated = $iniUpdated -replace "(?m)^language=.*$", "language=pt-BR"
            if ($iniUpdated -ne $iniRaw) {
                Set-Content -LiteralPath $aetherMenuIni -Value $iniUpdated -NoNewline -Encoding UTF8
            }
        }
    }
    if ($Config.parachute_guard) {
        $env:LARP_PARACHUTE_GUARD = "1"
    }
    if ($Config.record_priority) {
        $env:LARP_RECORD_PRIORITY = "1"
    }
    if ($Config.sun_tile_pack) {
        $env:LARP_SUN_TILE_PACK = "1"
    }
    $env:LARP_DS_TRIGGERS = "1"
    $env:LARP_PROMPTS = "auto"
    $env:LARP_TRAINER = "1"
    $env:LARP_MNK = "1"

    $titleExe = Join-Path $Hw.GameDir "game_scarlett_master.exe"
    if ($PreloadOnly) {
        $argsList = @("prepare-shaders", "`"$($Hw.GameDir)`"", "--pipelines")
    } else {
        $argsList = @("run", "`"$titleExe`"", "--execute", "--console", [string]$Config.console)
        if ([int]$Config.stream_budget_mb -gt 0) {
            $argsList += @("--stream-budget", [string]$Config.stream_budget_mb)
        }
        if ([int]$Config.card_budget_mb -gt 0) {
            $argsList += @("--card-budget", [string]$Config.card_budget_mb)
        }
        $argsList += "--"
        if ($Config.skip_intro) {
            $argsList += "-skipToIIS"
        }
    }

    $logPath = Join-Path $logsDir "play.log"
    $errPath = "$logPath.err"

    Write-Host "`nIniciando AetherFork Unified..." -ForegroundColor Cyan
    Write-Host "  Console: $($Config.console) | Res: $($Config.resolution) | Upscaler: $($Config.upscaler) ($($Config.upscaler_mode), preset $($Config.dlss_preset))" -ForegroundColor Gray
    Write-Host "  FG: $($Config.frame_generation) ($($Config.frame_generator)) | Stream: $($Config.stream_budget_mb) MB | Card: $($Config.card_budget_mb) MB | Mips: $($Config.kept_mips_mb) MB" -ForegroundColor Gray
    Write-Host "  Log: $logPath" -ForegroundColor DarkGray

    # Sincroniza configuracoes dos mods unificados (AetherMandy, AetherRadio, AetherWardrobe, AetherSwap)
    $modsMgrPath = Join-Path $RootDir "core\mods_manager.ps1"
    if (Test-Path -LiteralPath $modsMgrPath) {
        . $modsMgrPath
        Sync-AetherModsState -Config $Config -RootDir $RootDir -GameBinDir $binDir
    }

    # AetherMenu In-Game (F4) - Liga/Desliga via arquivo .asi e loader xinput1_4.dll
    $xinputOn = Join-Path $binDir "xinput1_4.dll"
    $xinputOff = Join-Path $binDir "xinput1_4.dll.disabled"
    $asiOn = Join-Path $binDir "mods\AetherMenu.asi"
    $asiOff = Join-Path $binDir "mods\AetherMenu.asi.disabled"
    $caosOn = Join-Path $binDir "mods\AetherCaos.asi"
    $caosOff = Join-Path $binDir "mods\AetherCaos.asi.disabled"
    $plusOn = Join-Path $binDir "mods\AetherPlus.asi"
    $plusOff = Join-Path $binDir "mods\AetherPlus.asi.disabled"
    if (($Config.aether_menu -or $Config.vise_enabled) -and (-not $PreloadOnly)) {
        if ((Test-Path -LiteralPath $xinputOff) -and (-not (Test-Path -LiteralPath $xinputOn))) {
            Move-Item -LiteralPath $xinputOff -Destination $xinputOn -Force
        }
    } else {
        if (Test-Path -LiteralPath $xinputOn) {
            Move-Item -LiteralPath $xinputOn -Destination $xinputOff -Force
        }
    }

    if ($Config.aether_menu -and (-not $PreloadOnly)) {
        if ((Test-Path -LiteralPath $asiOff) -and (-not (Test-Path -LiteralPath $asiOn))) {
            Move-Item -LiteralPath $asiOff -Destination $asiOn -Force
        }
        if ((Test-Path -LiteralPath $caosOff) -and (-not (Test-Path -LiteralPath $caosOn))) {
            Move-Item -LiteralPath $caosOff -Destination $caosOn -Force
        }
        if ((Test-Path -LiteralPath $plusOff) -and (-not (Test-Path -LiteralPath $plusOn))) {
            Move-Item -LiteralPath $plusOff -Destination $plusOn -Force
        }
    } else {
        if (Test-Path -LiteralPath $asiOn) {
            Move-Item -LiteralPath $asiOn -Destination $asiOff -Force
        }
        if (Test-Path -LiteralPath $caosOn) {
            Move-Item -LiteralPath $caosOn -Destination $caosOff -Force
        }
        if (Test-Path -LiteralPath $plusOn) {
            Move-Item -LiteralPath $plusOn -Destination $plusOff -Force
        }
    }

    Push-Location (Join-Path $RootDir "runtime")
    try {
        $proc = Start-Process -FilePath $Hw.LarpExePath -ArgumentList $argsList -NoNewWindow -PassThru `
            -RedirectStandardOutput $logPath -RedirectStandardError $errPath
        $null = $proc.Handle
        $proc.WaitForExit()
        if (Test-Path -LiteralPath $errPath) {
            Get-Content -LiteralPath $errPath -ErrorAction SilentlyContinue | Add-Content -LiteralPath $logPath
            Remove-Item -LiteralPath $errPath -Force -ErrorAction SilentlyContinue
        }
        $exitCode = $proc.ExitCode
    } finally {
        Pop-Location
    }

    if ($exitCode -ne 0) {
        Invoke-AetherLogDiagnosis -RootDir $RootDir -ExitCode $exitCode
    } else {
        Write-Host "`nSessao encerrada normalmente (ExitCode 0)." -ForegroundColor Green
    }
    return $exitCode
}
