# core\stability_guard.ps1
# Validacao pre-voo, protecoes anti-crash/anti-stutter e execucao controlada do runtime.

function Invoke-AetherNvProfileFix {
    param(
        [Parameter(Mandatory = $true)][string]$LarpExePath,
        [int]$SizeMb = 2048
    )
    Write-Host "`nSolicitando elevacao (UAC) para configurar NVIDIA Shader Heap para $SizeMb MiB..." -ForegroundColor Yellow
    try {
        $p = Start-Process -FilePath $LarpExePath -ArgumentList "nv-profile --mb $SizeMb" -Verb RunAs -PassThru -Wait
        if ($p.ExitCode -eq 0) {
            Write-Host "NVIDIA Shader Heap atualizado para $SizeMb MiB com sucesso!" -ForegroundColor Green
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
    $env:LARP_SHADER_REPLACE = Join-Path $binDir "shader-replace"
    $env:LARP_LANGUAGE = "pt-BR"

    # Video & Upscaling
    $env:LARP_RESOLUTION = [string]$Config.resolution
    $env:LARP_FRAME_RATE = [string]$Config.frame_rate
    $env:LARP_UPSCALER = [string]$Config.upscaler
    $env:LARP_UPSCALER_SCALE = [string]$Config.upscaler_mode
    $env:LARP_DLSS_PRESET = [string]$Config.dlss_preset
    $env:LARP_SHARPENING = [string]$Config.sharpening
    $env:LARP_FRAME_GENERATION = [string]$Config.frame_generation
    $env:LARP_FRAME_GENERATOR = [string]$Config.frame_generator
    $env:LARP_FG_HUDLESS = if ($Config.fg_hudless) { "1" } else { "0" }
    $env:LARP_FG_PACE_MADE = if ($Config.fg_pace_made) { "1" } else { "0" }
    $env:LARP_REFLEX = [string]$Config.reflex
    $env:LARP_DISPLAY_MODE = if ($Config.borderless) { "borderless" } else { "windowed" }
    $env:LARP_SKIP_INTRO = if ($Config.skip_intro) { "1" } else { "0" }
    $env:LARP_SKIP_BINK = [string]$Config.skip_bink

    # Memoria, VRAM & Anti-Pop-in
    $env:LARP_TEXTURE_DETAIL = [string]$Config.texture_detail
    $env:LARP_KEPT_MIPS_MB = [string]$Config.kept_mips_mb
    $env:LARP_HOST_RAM_FLOOR_MB = [string]$Config.host_ram_floor_mb
    $env:LARP_OWNERLESS_VIEWS = "1048576"
    $env:LARP_RESIDENCY_PRIORITY = "1"
    $env:LARP_OPT_COPY_BATCH = "1"
    $env:LARP_OPT_VIEW_MIRROR = "1"
    $env:LARP_OPT_LIST_REUSE = "1"

    # Pipelines, Threads & Estabilidade
    $env:LARP_PIPELINE_WAIT_MS = [string]$Config.pipeline_wait_ms
    $env:LARP_KEEP_DRAWN_PIPELINES = if ($Config.keep_drawn_pipelines) { "1" } else { "0" }
    $env:LARP_KEEP_WORLD_LOAD = if ($Config.keep_world_load) { "1" } else { "0" }
    $env:LARP_TEXTURE_AT_CACHE = if ($Config.texture_at_cache) { "1" } else { "0" }
    $env:LARP_COPY_MEMO = if ($Config.copy_memo) { "1" } else { "0" }
    $env:LARP_AUDIO_LOCK = if ($Config.audio_lock) { "1" } else { "0" }
    $env:LARP_DESCRIPTOR_STRIPES = [string]$Config.descriptor_stripes
    if ($Config.nvapi_cvv -eq "on") { $env:LARP_CVV = "1" } elseif ($Config.nvapi_cvv -eq "off") { $env:LARP_CVV = "0" }

    # Imagem & Camera / Controles
    if ($Config.exposure -and $Config.exposure -ne "default") {
        $env:LARP_EXPOSURE = [string]$Config.exposure
    }
    $env:LARP_MOUSE_CAMERA = [string]$Config.mouse_camera
    $env:LARP_MOUSE_CAMERA_SENS = [string]$Config.mouse_camera_sens
    $env:LARP_ADS_SENS = [string]$Config.ads_sensitivity
    $env:LARP_VEHICLE_AUTO_CENTER = [string]$Config.vehicle_auto_center
    if ($Config.first_person) { $env:LARP_FIRST_PERSON = "1" }

    if ($Config.dstorage_workers -and $Config.dstorage_workers -ne "auto") {
        $env:LARP_DSTORAGE_WORKERS = [string]$Config.dstorage_workers
    }
    if ($Config.preload_threads -and $Config.preload_threads -ne "auto") {
        $env:LARP_PRELOAD_THREADS = [string]$Config.preload_threads
    }

    # Diagnostico & Watchdog
    $env:LARP_D3D12_DRED = if ($Config.d3d12_dred) { "1" } else { "0" }
    $env:LARP_STACKS_AT_KILL = if ($Config.stacks_at_kill) { "1" } else { "0" }
    if (-not $Config.title_watchdog) {
        $env:LARP_TITLE_WATCHDOG = "0"
    }
    $env:LARP_PERF_OVERLAY = [string]$Config.perf_overlay
    $env:LARP_DS_TRIGGERS = "1"
    $env:LARP_PROMPTS = "auto"
    $env:LARP_TRAINER = "1"

    if ($PreloadOnly) {
        $env:LARP_PRELOAD = "1"
    }

    $titleExe = Join-Path $Hw.GameDir "game_scarlett_master.exe"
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

    $logPath = Join-Path $logsDir "play.log"
    $errPath = "$logPath.err"

    Write-Host "`nIniciando AetherFork Unified..." -ForegroundColor Cyan
    Write-Host "  Console: $($Config.console) | Res: $($Config.resolution) | Upscaler: $($Config.upscaler) ($($Config.upscaler_mode), preset $($Config.dlss_preset))" -ForegroundColor Gray
    Write-Host "  FG: $($Config.frame_generation) ($($Config.frame_generator)) | Stream: $($Config.stream_budget_mb) MB | Card: $($Config.card_budget_mb) MB | Mips: $($Config.kept_mips_mb) MB" -ForegroundColor Gray
    Write-Host "  Log: $logPath" -ForegroundColor DarkGray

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
