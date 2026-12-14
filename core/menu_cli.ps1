# core\menu_cli.ps1
# Menu Interativo Completo de Configuracao Manual - GTA6 AetherFork Unified

param(
    [Parameter(Mandatory = $true)][string]$RootDir
)

$ErrorActionPreference = 'Stop'
. (Join-Path $RootDir "core\hardware_probe.ps1")
. (Join-Path $RootDir "core\config_manager.ps1")
. (Join-Path $RootDir "core\crash_analyzer.ps1")
. (Join-Path $RootDir "core\stability_guard.ps1")

$script:Hw = Get-AetherHardwareInfo -RootDir $RootDir
$script:Config = Initialize-AetherActiveConfig -RootDir $RootDir
$script:ActivePath = Get-AetherActiveConfigPath -RootDir $RootDir

function Save-Active {
    Export-AetherConfig -Config $script:Config -Path $script:ActivePath
}

function Read-ChoiceFromList {
    param([string]$Prompt, [string[]]$Options, [string]$Current)
    Write-Host "`n$Prompt (Atual: $Current)" -ForegroundColor Cyan
    for ($i = 0; $i -lt $Options.Count; $i++) {
        Write-Host ("  [{0}] {1}" -f ($i + 1), $Options[$i])
    }
    $raw = Read-Host "Escolha um numero (ou Enter para manter)"
    if (-not $raw) { return $Current }
    if ($raw -match "^\d+$") {
        $idx = [int]$raw - 1
        if ($idx -ge 0 -and $idx -lt $Options.Count) {
            return $Options[$idx]
        }
    }
    return $Current
}

function Read-IntInRange {
    param([string]$Prompt, [int]$Min, [int]$Max, [int]$Current)
    $raw = Read-Host "$Prompt [$Min..$Max] (Atual: $Current, Enter para manter)"
    if (-not $raw) { return $Current }
    if ($raw -match "^\d+$") {
        $val = [int]$raw
        if ($val -ge $Min -and $val -le $Max) { return $val }
    }
    Write-Host "Valor fora da faixa permitida." -ForegroundColor Yellow
    return $Current
}

function Toggle-Bool {
    param([bool]$Val)
    return (-not $Val)
}

function Show-Header {
    Clear-Host
    $heapColor = if ($script:Hw.NvShaderHeapMb -ge 2048 -or -not $script:Hw.IsNvidia) { "Green" } else { "Red" }
    $heapLabel = if ($script:Hw.IsNvidia) { "$($script:Hw.NvShaderHeapMb) MiB" } else { "N/A" }
    $gameStatus = if ($script:Hw.GameExeExists) { "OK ($($script:Hw.GameDir))" } else { "NAO CONFIGURADO" }

    Write-Host "============================================================================" -ForegroundColor Cyan
    Write-Host "  GTA VI - AetherFork Unified (Motor Hibrido + Estabilidade + Menu Manual)" -ForegroundColor Cyan
    Write-Host "============================================================================" -ForegroundColor Cyan
    Write-Host ("  GPU: {0} ({1} MB VRAM) | CPU: {2} threads | RAM: {3} GB (Commit: {4} GB)" -f `
        $script:Hw.GpuName, $script:Hw.VramMb, $script:Hw.CpuThreads, $script:Hw.RamGb, $script:Hw.CommitLimitGb)
    Write-Host -NoNewline "  NVIDIA Shader Heap: "
    Write-Host -NoNewline $heapLabel -ForegroundColor $heapColor
    Write-Host " | Jogo: $gameStatus"
    Write-Host "----------------------------------------------------------------------------" -ForegroundColor DarkGray
    Write-Host ("  Perfil Ativo : {0}" -f $script:Config.profile_name) -ForegroundColor White
    Write-Host ("  Console/Video: {0} | {1} | {2} ({3}, Preset {4}) | FG: {5} ({6})" -f `
        $script:Config.console, $script:Config.resolution, $script:Config.upscaler, `
        $script:Config.upscaler_mode, $script:Config.dlss_preset, $script:Config.frame_generation, $script:Config.frame_generator) -ForegroundColor Gray
    Write-Host ("  VRAM/Stream  : Stream={0} MB | Card={1} MB | TexDetail={2} | Mips={3} MB" -f `
        $script:Config.stream_budget_mb, $script:Config.card_budget_mb, $script:Config.texture_detail, $script:Config.kept_mips_mb) -ForegroundColor Gray
    Write-Host ("  Pacing/Prote.: FPS={0} | Reflex={1} | PipeWait={2}ms | AetherMenu(F4)={3} | Tema={4}" -f `
        $script:Config.frame_rate, $script:Config.reflex, $script:Config.pipeline_wait_ms, $script:Config.aether_menu, $script:Config.overlay_theme) -ForegroundColor Gray
    Write-Host "============================================================================" -ForegroundColor Cyan
}

function Menu-Video {
    while ($true) {
        Show-Header
        Write-Host "  [CONFIGURACAO 1: PERFIL BASE, RESOLUCAO, NITIDEZ & IMAGEM]" -ForegroundColor Yellow
        Write-Host "  1. Console Base          : $($script:Config.console)"
        Write-Host "  2. Resolucao de Saida    : $($script:Config.resolution)"
        Write-Host "  3. Upscaler              : $($script:Config.upscaler)"
        Write-Host "  4. Modo / Escala Interna : $($script:Config.upscaler_mode)"
        Write-Host "  5. Preset DLSS           : $($script:Config.dlss_preset)"
        Write-Host "  6. Nitidez (Sharpening)  : $($script:Config.sharpening)"
        Write-Host "  7. Motion Blur           : $($script:Config.motion_blur)"
        Write-Host "  8. Exposicao (EV)        : $($script:Config.exposure)"
        Write-Host "  9. Gamma (15=Padrao)     : $($script:Config.gamma)"
        Write-Host "  S. Qualidade Sombras Sol : $($script:Config.directional_shadow_quality)"
        Write-Host "  I. Iluminacao Global (GI): $($script:Config.global_illumination_quality)"
        Write-Host "  H. HDR10 Nativo          : $($script:Config.hdr) (Max Nits: $($script:Config.hdr_max_nits))"
        Write-Host "  T. Anti-Tearing (NoTear) : $($script:Config.no_tearing)"
        Write-Host "  V. VSync Explicito       : $($script:Config.vsync)"
        Write-Host "  B. Ocultar Banner Shader : $($script:Config.hide_pipeline_banner)"
        Write-Host "  U. HUD Ultrawide/Escala  : $($script:Config.hud_placement) / $($script:Config.hud_scale)"
        Write-Host "  0. Voltar"
        $c = Read-Host "`nEscolha"
        switch ($c.ToUpperInvariant()) {
            "1" { $script:Config.console = Read-ChoiceFromList "Console Base" @("series-s", "series-x") $script:Config.console; Save-Active }
            "2" { $script:Config.resolution = Read-ChoiceFromList "Resolucao" @("1280x720", "1664x936", "1920x1080", "1920x1200", "2560x1440", "2560x1600", "3440x1440", "3840x2160", "3840x2400") $script:Config.resolution; Save-Active }
            "3" { $script:Config.upscaler = Read-ChoiceFromList "Upscaler" @("dlss", "fsr", "xess", "dittosr", "off") $script:Config.upscaler; Save-Active }
            "4" { $script:Config.upscaler_mode = Read-ChoiceFromList "Modo / Escala (0.54=FPS Boost, 0.62=Sweet Spot)" @("ultra performance", "performance", "0.54", "balanced", "0.62", "quality", "ultra quality", "native") $script:Config.upscaler_mode; Save-Active }
            "5" { $script:Config.dlss_preset = Read-ChoiceFromList "DLSS Preset (m=menos halo/fios, k=mais nitido)" @("m", "k", "j", "f", "e") $script:Config.dlss_preset; Save-Active }
            "6" { $script:Config.sharpening = Read-ChoiceFromList "Sharpening (0.1-0.2 evita halo no ceu)" @("off", "0.1", "0.2", "0.3", "0.4", "0.5", "0.7") $script:Config.sharpening; Save-Active }
            "7" { $script:Config.motion_blur = Read-ChoiceFromList "Motion Blur" @("off", "on") $script:Config.motion_blur; Save-Active }
            "8" { $script:Config.exposure = Read-ChoiceFromList "Exposicao (EV)" @("default", "-0.5", "-0.25", "0.0", "+0.25", "+0.5", "+1.0") $script:Config.exposure; Save-Active }
            "9" { $script:Config.gamma = Read-ChoiceFromList "Gamma (menor=mais contraste)" @("default", "12", "14", "15", "17", "19") $script:Config.gamma; Save-Active }
            "S" { $script:Config.directional_shadow_quality = Read-ChoiceFromList "Sombras do Sol" @("default", "low", "medium", "high", "ultra") $script:Config.directional_shadow_quality; Save-Active }
            "I" { $script:Config.global_illumination_quality = Read-ChoiceFromList "Iluminacao Global" @("default", "low", "medium", "high", "ultra") $script:Config.global_illumination_quality; Save-Active }
            "H" { $script:Config.hdr = Toggle-Bool $script:Config.hdr; Save-Active }
            "T" { $script:Config.no_tearing = Toggle-Bool $script:Config.no_tearing; $script:Config.tearing = (-not $script:Config.no_tearing); Save-Active }
            "V" { $script:Config.vsync = Toggle-Bool $script:Config.vsync; Save-Active }
            "B" { $script:Config.hide_pipeline_banner = Toggle-Bool $script:Config.hide_pipeline_banner; Save-Active }
            "U" {
                $script:Config.hud_placement = Read-ChoiceFromList "Posicao do Radar (Ultrawide)" @("centered", "screen edges") $script:Config.hud_placement
                $script:Config.hud_scale = Read-ChoiceFromList "Escala do Radar" @("50%", "75%", "100%", "125%", "150%") $script:Config.hud_scale
                Save-Active
            }
            "0" { return }
        }
    }
}

function Menu-Memory {
    while ($true) {
        Show-Header
        Write-Host "  [CONFIGURACAO 2: MEMORIA, VRAM & ANTI-POP-IN]" -ForegroundColor Yellow
        Write-Host "  1. Stream Budget (MB)    : $($script:Config.stream_budget_mb) (Series S max 3977, Series X max 6236)"
        Write-Host "  2. Card Budget (MB)      : $($script:Config.card_budget_mb) (Teto de VRAM para a GPU)"
        Write-Host "  3. Detalhe de Texturas   : $($script:Config.texture_detail)"
        Write-Host "  4. Cache de Mips (MB)    : $($script:Config.kept_mips_mb) (Evita pop-in ao girar camera)"
        Write-Host "  5. Piso RAM Livre (MB)   : $($script:Config.host_ram_floor_mb) (Protecao contra OOM em 16 GB)"
        Write-Host "  6. DirectStorage Staging : $($script:Config.dstorage_staging_mb) MB (64-128 MB acelera NVMe)"
        Write-Host "  7. Memory Orphans        : $($script:Config.memory_orphans) (Libera buffers orfaos do host)"
        Write-Host "  8. Residency Priority    : $($script:Config.residency_priority) (Protege alvos de VRAM)"
        Write-Host "  0. Voltar"
        $c = Read-Host "`nEscolha"
        switch ($c) {
            "1" { $script:Config.stream_budget_mb = Read-IntInRange "Stream Budget (MB)" 1200 6236 ([int]$script:Config.stream_budget_mb); Save-Active }
            "2" { $script:Config.card_budget_mb = Read-IntInRange "Card Budget (MB)" 4096 24576 ([int]$script:Config.card_budget_mb); Save-Active }
            "3" { $script:Config.texture_detail = Read-ChoiceFromList "Detalhe de Texturas" @("full", "1 level down", "2 levels down") $script:Config.texture_detail; Save-Active }
            "4" { $script:Config.kept_mips_mb = Read-IntInRange "Cache de Mips (MB)" 0 1024 ([int]$script:Config.kept_mips_mb); Save-Active }
            "5" { $script:Config.host_ram_floor_mb = Read-IntInRange "Piso RAM Fisica Livre (MB)" 256 4096 ([int]$script:Config.host_ram_floor_mb); Save-Active }
            "6" { $script:Config.dstorage_staging_mb = Read-ChoiceFromList "DirectStorage Staging (MB)" @("auto", "32", "64", "128", "256") ([string]$script:Config.dstorage_staging_mb); Save-Active }
            "7" { $script:Config.memory_orphans = Toggle-Bool $script:Config.memory_orphans; Save-Active }
            "8" { $script:Config.residency_priority = Toggle-Bool $script:Config.residency_priority; Save-Active }
            "0" { return }
        }
    }
}

function Menu-Performance {
    while ($true) {
        Show-Header
        Write-Host "  [CONFIGURACAO 3: FPS, FRAME GEN, PACING & THREADS]" -ForegroundColor Yellow
        Write-Host "  1. Limite de FPS         : $($script:Config.frame_rate)"
        Write-Host "  2. Frame Generation      : $($script:Config.frame_generation)"
        Write-Host "  3. Gerador de Frames     : $($script:Config.frame_generator)"
        Write-Host "  4. NVIDIA Reflex         : $($script:Config.reflex) (Recomendado: 'on' em vez de 'boost')"
        Write-Host "  5. Pipeline Wait (ms)    : $($script:Config.pipeline_wait_ms) (0-16 ms, reduz micro-stutter)"
        Write-Host "  6. DirectStorage Workers : $($script:Config.dstorage_workers)"
        Write-Host "  7. Preload Threads       : $($script:Config.preload_threads)"
        Write-Host "  8. Descriptor Stripes    : $($script:Config.descriptor_stripes) (1=1024 locks, reduz contencao)"
        Write-Host "  9. NVAPI CVV (ReBAR)     : $($script:Config.nvapi_cvv)"
        Write-Host "  H. FG HUDLess (Sem UI)   : $($script:Config.fg_hudless) (desligue se houver artefatos pretos)"
        Write-Host "  B. FG Backend (DLSS-G)   : $($script:Config.fg_backend) (ngx ou streamline)"
        Write-Host "  M. MFG Unlocker (RTX 40+): $($script:Config.mfg_unlocker)"
        Write-Host "  W. Wait Spin (us)        : $($script:Config.wait_spin_us) (0-200 us, reduz latencia de espera)"
        Write-Host "  R. Shadow Replace (NV)   : $($script:Config.nvidia_shadow_replace) (auto, o3, od, 0)"
        Write-Host "  A. Async Compute Queue   : $($script:Config.async_compute) (Melhora FPS na cidade)"
        Write-Host "  0. Voltar"
        $c = Read-Host "`nEscolha"
        switch ($c.ToUpperInvariant()) {
            "1" { $script:Config.frame_rate = [int](Read-ChoiceFromList "Limite de FPS" @("30", "40", "60") ([string]$script:Config.frame_rate)); Save-Active }
            "2" { $script:Config.frame_generation = Read-ChoiceFromList "Frame Generation" @("off", "2x", "3x", "4x") $script:Config.frame_generation; Save-Active }
            "3" { $script:Config.frame_generator = Read-ChoiceFromList "Gerador de Frames" @("fsr", "dlss", "xess", "mvfg", "ditto") $script:Config.frame_generator; Save-Active }
            "4" { $script:Config.reflex = Read-ChoiceFromList "NVIDIA Reflex" @("off", "on", "boost") $script:Config.reflex; Save-Active }
            "5" { $script:Config.pipeline_wait_ms = Read-IntInRange "Pipeline Wait por Frame (ms)" 0 16 ([int]$script:Config.pipeline_wait_ms); Save-Active }
            "6" { $script:Config.dstorage_workers = Read-ChoiceFromList "DirectStorage Workers" @("auto", "2", "4", "6", "8", "12") ([string]$script:Config.dstorage_workers); Save-Active }
            "7" { $script:Config.preload_threads = Read-ChoiceFromList "Preload Threads" @("auto", "low", "medium", "high", "max") ([string]$script:Config.preload_threads); Save-Active }
            "8" { $script:Config.descriptor_stripes = [int](Read-ChoiceFromList "Descriptor Stripes" @("0", "1", "2") ([string]$script:Config.descriptor_stripes)); Save-Active }
            "9" { $script:Config.nvapi_cvv = Read-ChoiceFromList "NVAPI CVV (ReBAR)" @("default", "off", "on") $script:Config.nvapi_cvv; Save-Active }
            "H" { $script:Config.fg_hudless = Toggle-Bool $script:Config.fg_hudless; Save-Active }
            "B" { $script:Config.fg_backend = Read-ChoiceFromList "FG Backend" @("ngx", "streamline") $script:Config.fg_backend; Save-Active }
            "M" { $script:Config.mfg_unlocker = Toggle-Bool $script:Config.mfg_unlocker; Save-Active }
            "W" { $script:Config.wait_spin_us = Read-IntInRange "Wait Spin (us)" 0 200 ([int]$script:Config.wait_spin_us); Save-Active }
            "R" { $script:Config.nvidia_shadow_replace = Read-ChoiceFromList "NVIDIA Shadow Replace" @("auto", "o3", "od", "0") $script:Config.nvidia_shadow_replace; Save-Active }
            "A" { $script:Config.async_compute = Toggle-Bool $script:Config.async_compute; Save-Active }
            "0" { return }
        }
    }
}

function Menu-Camera {
    while ($true) {
        Show-Header
        Write-Host "  [CONFIGURACAO DE CAMERA & CONTROLES]" -ForegroundColor Yellow
        Write-Host "  1. Modo Camera Mouse     : $($script:Config.mouse_camera) (direct = 1:1 nativa)"
        Write-Host "  2. Sensibilidade Mouse   : $($script:Config.mouse_camera_sens)"
        Write-Host "  3. Sensibilidade Mira ADS: $($script:Config.ads_sensitivity)"
        Write-Host "  4. Auto-Centralizar Carro: $($script:Config.vehicle_auto_center)"
        Write-Host "  5. Iniciar em 1a Pessoa  : $($script:Config.first_person) (F7 alterna no jogo)"
        Write-Host "  6. DualSense Haptics USB : $($script:Config.ds_haptics)"
        Write-Host "  7. DualSense Touchpad    : $($script:Config.ds_touchpad)"
        Write-Host "  8. Mouse Raw Thread      : $($script:Config.mouse_raw_thread) (Camera mais lisa)"
        Write-Host "  9. Limite Giro 330deg/s  : $($script:Config.turn_limit) (false = giro rapido sem blur)"
        Write-Host "  F. FOV 1a Pessoa (v0.7)  : $($script:Config.first_person_fov) (default ou 70..120)"
        Write-Host "  0. Voltar"
        $c = Read-Host "`nEscolha"
        switch ($c.ToUpperInvariant()) {
            "1" { $script:Config.mouse_camera = Read-ChoiceFromList "Modo Camera Mouse" @("direct", "stick") $script:Config.mouse_camera; Save-Active }
            "2" { $script:Config.mouse_camera_sens = Read-ChoiceFromList "Sensibilidade Camera Mouse" @("0.0010", "0.0015", "0.0020", "0.0025", "0.0035") $script:Config.mouse_camera_sens; Save-Active }
            "3" { $script:Config.ads_sensitivity = Read-ChoiceFromList "Sensibilidade Mira (ADS)" @("0.6", "0.8", "1.0", "1.2", "1.5") $script:Config.ads_sensitivity; Save-Active }
            "4" { $script:Config.vehicle_auto_center = Read-ChoiceFromList "Auto-Centralizar Camera no Carro" @("auto", "off", "on") $script:Config.vehicle_auto_center; Save-Active }
            "5" { $script:Config.first_person = Toggle-Bool $script:Config.first_person; Save-Active }
            "6" { $script:Config.ds_haptics = Toggle-Bool $script:Config.ds_haptics; Save-Active }
            "7" { $script:Config.ds_touchpad = Read-ChoiceFromList "DualSense Touchpad" @("auto", "map", "split", "off") $script:Config.ds_touchpad; Save-Active }
            "8" { $script:Config.mouse_raw_thread = Toggle-Bool $script:Config.mouse_raw_thread; Save-Active }
            "9" { $script:Config.turn_limit = Toggle-Bool $script:Config.turn_limit; Save-Active }
            "F" { $script:Config.first_person_fov = Read-ChoiceFromList "FOV 1a Pessoa (graus em 16:9)" @("default", "75", "85", "90", "95", "100", "110") ([string]$script:Config.first_person_fov); Save-Active }
            "0" { return }
        }
    }
}

function Menu-Stability {
    while ($true) {
        Show-Header
        Write-Host "  [CONFIGURACAO 4: PROTECOES, CACHE & DIAGNOSTICO]" -ForegroundColor Yellow
        Write-Host "  1. D3D12 DRED (Rastreia GPU Hang) : $($script:Config.d3d12_dred)"
        Write-Host "  2. Keep Drawn Pipelines           : $($script:Config.keep_drawn_pipelines)"
        Write-Host "  3. Texture@ Cache (Anti-Contencao): $($script:Config.texture_at_cache)"
        Write-Host "  4. Copy Memo (Menos Lookups)      : $($script:Config.copy_memo)"
        Write-Host "  5. Audio Lock (Anti-Stutter Som)  : $($script:Config.audio_lock)"
        Write-Host "  6. Watchdog 30s do Jogo           : $($script:Config.title_watchdog)"
        Write-Host "  7. Overlay de Performance (F9)    : $($script:Config.perf_overlay) (Escala: $($script:Config.panel_scale))"
        Write-Host "  8. Modo Borderless                : $($script:Config.borderless)"
        Write-Host "  9. Pular Intro (-skipToIIS)       : $($script:Config.skip_intro)"
        Write-Host "  B. Pular Videos Bink (TV verde!)  : $($script:Config.skip_bink) (0=recomendado)"
        Write-Host "  K. Keep World Load (Anti-Stutter) : $($script:Config.keep_world_load)"
        Write-Host "  M. Warm Manifest (Boot Rapido)    : $($script:Config.warm_manifest)"
        Write-Host "  D. DSP Reverb CPU                 : $($script:Config.dsp_reverb) (off reduz stutter de som)"
        Write-Host "  W. Dynamic Weather Fix (Exp.)     : $($script:Config.weather_fix)"
        Write-Host "  P. Escala Overlay F9 (v0.7.0)     : $($script:Config.panel_scale)"
        Write-Host "  T. Tema Overlay F9/F10 (Aether)   : $($script:Config.overlay_theme)"
        Write-Host "  G. Parachute Guard (v0.7.0)       : $($script:Config.parachute_guard)"
        Write-Host "  R. Record Priority (v0.7.1)       : $($script:Config.record_priority)"
        Write-Host "  S. Sun Tile Pack (v0.7.1)         : $($script:Config.sun_tile_pack)"
        Write-Host "  0. Voltar"
        $c = Read-Host "`nEscolha"
        switch ($c.ToUpperInvariant()) {
            "1" { $script:Config.d3d12_dred = Toggle-Bool $script:Config.d3d12_dred; Save-Active }
            "2" { $script:Config.keep_drawn_pipelines = Toggle-Bool $script:Config.keep_drawn_pipelines; Save-Active }
            "3" { $script:Config.texture_at_cache = Toggle-Bool $script:Config.texture_at_cache; Save-Active }
            "4" { $script:Config.copy_memo = Toggle-Bool $script:Config.copy_memo; Save-Active }
            "5" { $script:Config.audio_lock = Toggle-Bool $script:Config.audio_lock; Save-Active }
            "6" { $script:Config.title_watchdog = Toggle-Bool $script:Config.title_watchdog; Save-Active }
            "7" { $script:Config.perf_overlay = Read-ChoiceFromList "Overlay inicial" @("off", "mini", "medium") $script:Config.perf_overlay; Save-Active }
            "8" { $script:Config.borderless = Toggle-Bool $script:Config.borderless; Save-Active }
            "9" { $script:Config.skip_intro = Toggle-Bool $script:Config.skip_intro; Save-Active }
            "B" { $script:Config.skip_bink = Read-ChoiceFromList "Skip Bink (0 mantem TV funcionando)" @("0", "1", "all") $script:Config.skip_bink; Save-Active }
            "K" { $script:Config.keep_world_load = Toggle-Bool $script:Config.keep_world_load; Save-Active }
            "M" { $script:Config.warm_manifest = Toggle-Bool $script:Config.warm_manifest; Save-Active }
            "D" { $script:Config.dsp_reverb = Toggle-Bool $script:Config.dsp_reverb; Save-Active }
            "W" { $script:Config.weather_fix = Toggle-Bool $script:Config.weather_fix; Save-Active }
            "P" { $script:Config.panel_scale = Read-ChoiceFromList "Escala do Overlay F9" @("75%", "85%", "100%", "125%") ([string]$script:Config.panel_scale); Save-Active }
            "T" { $script:Config.overlay_theme = Read-ChoiceFromList "Tema de Cores F9/F10" @("aether", "obsidian", "ember", "zinc", "ink") ([string]$script:Config.overlay_theme); Save-Active }
            "G" { $script:Config.parachute_guard = Toggle-Bool $script:Config.parachute_guard; Save-Active }
            "R" { $script:Config.record_priority = Toggle-Bool $script:Config.record_priority; Save-Active }
            "S" { $script:Config.sun_tile_pack = Toggle-Bool $script:Config.sun_tile_pack; Save-Active }
            "0" { return }
        }
    }
}

function Menu-Profiles {
    Show-Header
    Write-Host "  [PERFIS SALVOS]" -ForegroundColor Yellow
    $files = Get-AetherProfilesList -RootDir $RootDir
    for ($i = 0; $i -lt $files.Count; $i++) {
        $p = Import-AetherConfig -Path $files[$i].FullName
        Write-Host ("  [{0}] {1} ({2})" -f ($i + 1), $p.profile_name, $files[$i].Name)
    }
    Write-Host "  [S] Salvar configuracao atual como novo perfil"
    Write-Host "  [0] Voltar"
    $c = Read-Host "`nEscolha"
    if ($c -eq "0" -or -not $c) { return }
    if ($c -match "^[sS]$") {
        $name = Read-Host "Nome do arquivo (sem .json, ex: meu_perfil_series_x)"
        if ($name) {
            $clean = ($name -replace "[^a-zA-Z0-9_-]", "_")
            $title = Read-Host "Titulo descritivo do perfil"
            if ($title) { $script:Config.profile_name = $title }
            $outPath = Join-Path (Get-AetherProfilesDir -RootDir $RootDir) "$clean.json"
            Export-AetherConfig -Config $script:Config -Path $outPath
            Save-Active
            Write-Host "Perfil salvo em $outPath" -ForegroundColor Green
            Start-Sleep -Seconds 1
        }
        return
    }
    if ($c -match "^\d+$") {
        $idx = [int]$c - 1
        if ($idx -ge 0 -and $idx -lt $files.Count) {
            $script:Config = Import-AetherConfig -Path $files[$idx].FullName
            Save-Active
            Write-Host "Perfil carregado: $($script:Config.profile_name)" -ForegroundColor Green
            Start-Sleep -Seconds 1
        }
    }
}

# Loop Principal
while ($true) {
    Show-Header
    Write-Host "  [ACOES PRINCIPAIS]" -ForegroundColor Green
    Write-Host "  1. INICIAR JOGO com a configuracao atual"
    Write-Host "  2. Configurar Perfil Base, Resolucao & Upscaler"
    Write-Host "  3. Configurar Memoria, VRAM & Anti-Pop-in"
    Write-Host "  4. Configurar FPS, Frame Gen, Pacing & Threads"
    Write-Host "  5. Configurar Estabilidade, Protecoes & Logs"
    Write-Host "  C. Configurar Camera, Sensibilidade & 1a Pessoa"
    Write-Host "  M. AetherMenu In-Game (F4 - Carros/Armas/Mods): $($script:Config.aether_menu)"
    Write-Host "  6. Carregar / Salvar Perfis (Series S, Series X Safe, Hibrido, Custom)"
    Write-Host "  7. Corrigir NVIDIA Shader Heap para 2048 MiB (Anti-0x887A0005)"
    Write-Host "  8. Pre-compilar Pipelines (LARP_PRELOAD=1)"
    Write-Host "  9. Analisar Ultimo Log / Crash"
    Write-Host "  G. Alterar Pasta do Jogo (game_scarlett_master.exe)"
    Write-Host "  Q. Sair"
    $opt = Read-Host "`nEscolha uma opcao"

    switch ($opt.ToUpperInvariant()) {
        "1" {
            $null = Start-AetherGame -RootDir $RootDir -Hw $script:Hw -Config $script:Config
            Read-Host "`nPressione Enter para voltar ao menu"
        }
        "2" { Menu-Video }
        "3" { Menu-Memory }
        "4" { Menu-Performance }
        "5" { Menu-Stability }
        "C" { Menu-Camera }
        "M" { $script:Config.aether_menu = Toggle-Bool $script:Config.aether_menu; Save-Active }
        "6" { Menu-Profiles }
        "7" {
            if ($script:Hw.IsNvidia) {
                $null = Invoke-AetherNvProfileFix -LarpExePath $script:Hw.LarpExePath -SizeMb 2048
                $script:Hw = Get-AetherHardwareInfo -RootDir $RootDir
            } else {
                Write-Host "GPU nao NVIDIA detectada." -ForegroundColor Yellow
            }
            Read-Host "Pressione Enter para continuar"
        }
        "8" {
            $null = Start-AetherGame -RootDir $RootDir -Hw $script:Hw -Config $script:Config -PreloadOnly
            Read-Host "`nPreload finalizado. Pressione Enter para voltar ao menu"
        }
        "9" {
            Invoke-AetherLogDiagnosis -RootDir $RootDir -ExitCode 0
            Read-Host "`nPressione Enter para voltar ao menu"
        }
        "G" {
            $newDir = Read-Host "Informe o caminho da pasta onde esta game_scarlett_master.exe"
            if ($newDir) {
                try {
                    $null = Set-AetherGameDir -RootDir $RootDir -GameDir $newDir
                    $script:Hw = Get-AetherHardwareInfo -RootDir $RootDir
                    Write-Host "Caminho atualizado com sucesso!" -ForegroundColor Green
                } catch {
                    Write-Host $_.Exception.Message -ForegroundColor Red
                }
                Start-Sleep -Seconds 1
            }
        }
        "Q" { return }
    }
}
