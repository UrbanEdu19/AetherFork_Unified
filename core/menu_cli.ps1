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
. (Join-Path $RootDir "core\mods_manager.ps1")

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

function Format-StatusBadge {
    param([bool]$Val)
    if ($Val) { return "[LIGADO]" }
    return "[DESLIGADO]"
}

function Show-InfoBalloon {
    param(
        [string]$Title = "DICA",
        [string[]]$Lines,
        [string]$BorderColor = "DarkCyan",
        [string]$TextColor = "White"
    )
    $width = 76
    $topTitle = "─ $Title "
    $fillLen = [Math]::Max(0, $width - $topTitle.Length - 2)
    Write-Host ("  ┌" + $topTitle + ("─" * $fillLen) + "┐") -ForegroundColor $BorderColor
    foreach ($line in $Lines) {
        $words = $line -split " "
        $curr = ""
        foreach ($w in $words) {
            if (($curr.Length + $w.Length + 1) -gt ($width - 4)) {
                $pad = " " * [Math]::Max(0, ($width - 4) - $curr.Length)
                Write-Host "  │ " -NoNewline -ForegroundColor $BorderColor
                Write-Host ($curr + $pad) -NoNewline -ForegroundColor $TextColor
                Write-Host " │" -ForegroundColor $BorderColor
                $curr = $w
            } else {
                $curr = if ($curr) { "$curr $w" } else { $w }
            }
        }
        if ($curr -or $line -eq "") {
            $pad = " " * [Math]::Max(0, ($width - 4) - $curr.Length)
            Write-Host "  │ " -NoNewline -ForegroundColor $BorderColor
            Write-Host ($curr + $pad) -NoNewline -ForegroundColor $TextColor
            Write-Host " │" -ForegroundColor $BorderColor
        }
    }
    Write-Host ("  └" + ("─" * ($width - 2)) + "┘") -ForegroundColor $BorderColor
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
        $script:Config.frame_rate, $script:Config.reflex, $script:Config.pipeline_wait_ms, (Format-StatusBadge $script:Config.aether_menu), $script:Config.overlay_theme) -ForegroundColor Gray
    Write-Host "============================================================================" -ForegroundColor Cyan

    if (-not $script:Hw.GameExeExists) {
        Show-InfoBalloon -Title "ATENCAO: PASTA DO JOGO NAO CONFIGURADA" -BorderColor "Yellow" -TextColor "Yellow" -Lines @(
            "O launcher ainda nao sabe onde esta o arquivo 'game_scarlett_master.exe'.",
            "Aperte [G] no menu principal e cole o caminho da pasta do seu jogo."
        )
    } elseif ($script:Hw.IsNvidia -and $script:Hw.NvShaderHeapMb -lt 2048) {
        Show-InfoBalloon -Title "DICA DE ESTABILIDADE NVIDIA" -BorderColor "Yellow" -TextColor "Yellow" -Lines @(
            "Seu Shader Heap esta abaixo de 2048 MiB. Isso pode causar fechamentos (0x887A0005).",
            "Aperte [7] no menu principal para corrigir automaticamente."
        )
    }
}

function Menu-Video {
    while ($true) {
        Show-Header
        Show-InfoBalloon -Title "DICA DE FPS & GRAFICOS" -BorderColor "Yellow" -TextColor "Gray" -Lines @(
            "Quer mais FPS? Use Console 'series-s', Escala '0.54' ou '0.62', e Sombras/GI em 'low' ou 'medium'.",
            "Quer mais qualidade? Use 'series-x', Escala 'quality' e Sombras/GI em 'high'. Ou aperte [A]!"
        )
        Write-Host "  [CONFIGURACAO 1: PERFIL BASE, RESOLUCAO, NITIDEZ & IMAGEM]" -ForegroundColor Yellow
        Write-Host "  A. [AUTO] Aplicar Preset Rapido de FPS / Graficos (1 Clique)" -ForegroundColor Green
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
        Write-Host "  O. Tessellation Arvores  : $($script:Config.tree_tessellation_enabled) ('off' evita flicker e ganha FPS)"
        Write-Host "  P. Perf Alerts (F11)     : $($script:Config.perf_alerts) (Auto=avisa gargalos; F11 dispensa)"
        Write-Host "  D. Escala Draw Distance  : $($script:Config.draw_scale)"
        Write-Host "  N. Filtro Nitidez        : $($script:Config.upscaler_sharpener) (rcas, cas, nis, off)"
        Write-Host "  E. Efeitos Visuais       : DoF=$($script:Config.depth_of_field) | Vinheta=$($script:Config.vignette) | Calor=$($script:Config.heat_haze)"
        Write-Host "  0. Voltar"
        $c = Read-Host "`nEscolha"
        switch ($c.ToUpperInvariant()) {
            "A" {
                $preset = Read-ChoiceFromList "Escolha o Preset Rapido" @("FPS Maximo (Fluidez Extrema)", "Equilibrado (Visual + FPS)", "Qualidade Cinema (Graficos Altos)") "Equilibrado (Visual + FPS)"
                if ($preset -eq "FPS Maximo (Fluidez Extrema)") {
                    $script:Config.console = "series-s"
                    $script:Config.upscaler_mode = "0.54"
                    $script:Config.directional_shadow_quality = "low"
                    $script:Config.global_illumination_quality = "low"
                    $script:Config.motion_blur = "off"
                    $script:Config.sharpening = "0.2"
                } elseif ($preset -eq "Equilibrado (Visual + FPS)") {
                    $script:Config.console = "series-s"
                    $script:Config.upscaler_mode = "0.62"
                    $script:Config.directional_shadow_quality = "medium"
                    $script:Config.global_illumination_quality = "medium"
                    $script:Config.motion_blur = "off"
                    $script:Config.sharpening = "0.1"
                } else {
                    $script:Config.console = "series-x"
                    $script:Config.upscaler_mode = "quality"
                    $script:Config.directional_shadow_quality = "high"
                    $script:Config.global_illumination_quality = "high"
                    $script:Config.motion_blur = "off"
                    $script:Config.sharpening = "0.1"
                }
                Save-Active
            }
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
            "O" { $script:Config.tree_tessellation_enabled = Read-ChoiceFromList "Tessellation de Arvores" @("off", "default", "on") $script:Config.tree_tessellation_enabled; Save-Active }
            "P" { $script:Config.perf_alerts = Read-ChoiceFromList "Perf Alerts (F11)" @("off", "auto", "always") $script:Config.perf_alerts; Save-Active }
            "D" { $script:Config.draw_scale = Read-ChoiceFromList "Escala Draw Distance" @("75%", "85%", "100%", "115%", "125%") $script:Config.draw_scale; Save-Active }
            "N" { $script:Config.upscaler_sharpener = Read-ChoiceFromList "Filtro de Nitidez" @("rcas", "cas", "nis", "off") $script:Config.upscaler_sharpener; Save-Active }
            "E" {
                $eff = Read-ChoiceFromList "Efeitos Visuais (estilo PengVIn)" @("Alternar Depth of Field", "Alternar Vinheta", "Alternar Bordas Escuras", "Alternar Distorcao de Calor (Heat Haze)") "Alternar Depth of Field"
                if ($eff -eq "Alternar Depth of Field") { $script:Config.depth_of_field = Toggle-Bool $script:Config.depth_of_field }
                elseif ($eff -eq "Alternar Vinheta") { $script:Config.vignette = Toggle-Bool $script:Config.vignette }
                elseif ($eff -eq "Alternar Bordas Escuras") { $script:Config.dark_edges = Toggle-Bool $script:Config.dark_edges }
                elseif ($eff -eq "Alternar Distorcao de Calor (Heat Haze)") { $script:Config.heat_haze = Toggle-Bool $script:Config.heat_haze }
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
        Write-Host "  9. GPU Detile / Compact. : $($script:Config.gpu_detile) / $($script:Config.compact_textures) (Economia de VRAM)"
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
            "9" {
                $script:Config.gpu_detile = Toggle-Bool $script:Config.gpu_detile
                $script:Config.compact_textures = $script:Config.gpu_detile
                Save-Active
            }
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
        Write-Host "  I. DLSS INT8 (RTX 20/30) : $($script:Config.dlss_int8) (Aceleracao INT8)"
        Write-Host "  D. Densidade Multidao    : $($script:Config.crowd_density) (Reduz carga de CPU/draws)"
        Write-Host "  T. Densidade Trafego     : $($script:Config.traffic_density) (Reduz carga de CPU/draws)"
        Write-Host "  L. Record Maior Primeiro : $($script:Config.thin_largest_first) (Multi-thread CPU)"
        Write-Host "  C. Copy Slab Reuse (0.77): $($script:Config.copy_slab_reuse) (Slabs 4 MiB, economiza VRAM)"
        Write-Host "  P. Send As Prepared      : $($script:Config.send_as_prepared) (Splitting adaptativo CPU)"
        Write-Host "  F. Reflex 2 Frame Warp   : $($script:Config.frame_warp) (Alcance: $($script:Config.frame_warp_reach) deg)"
        Write-Host "  K. RT Compact BLAS (NV)  : $($script:Config.rt_compact_prebuilt) (Economiza VRAM de Ray Tracing)"
        Write-Host "  E. Anti-EcoQoS (Win11)   : $($script:Config.disable_ecoqos) (Evita estrangulamento de CPU)"
        Write-Host "  S. Subrender Workers     : $($script:Config.subrender_workers) (Paralelismo de renderizacao)"
        Write-Host "  G. Lighting Split (0.8.0): $($script:Config.lighting_split) (on, 3way, 4way, off)"
        Write-Host "  X. Frame Catch-Up (0.8.0): $($script:Config.frame_catch_up) (Recupera ticks perdidos no FPS cap)"
        Write-Host "  0. Voltar"
        $c = Read-Host "`nEscolha"
        switch ($c.ToUpperInvariant()) {
            "1" { $script:Config.frame_rate = [int](Read-ChoiceFromList "Limite de FPS" @("30", "40", "60", "72", "90", "120") ([string]$script:Config.frame_rate)); Save-Active }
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
            "I" { $script:Config.dlss_int8 = Toggle-Bool $script:Config.dlss_int8; Save-Active }
            "D" { $script:Config.crowd_density = Read-ChoiceFromList "Densidade de Multidao" @("default", "50%", "65%", "75%", "85%", "100%") $script:Config.crowd_density; Save-Active }
            "T" { $script:Config.traffic_density = Read-ChoiceFromList "Densidade de Trafego" @("default", "50%", "65%", "75%", "85%", "100%") $script:Config.traffic_density; Save-Active }
            "L" { $script:Config.thin_largest_first = Toggle-Bool $script:Config.thin_largest_first; Save-Active }
            "C" { $script:Config.copy_slab_reuse = Toggle-Bool $script:Config.copy_slab_reuse; Save-Active }
            "P" { $script:Config.send_as_prepared = Toggle-Bool $script:Config.send_as_prepared; Save-Active }
            "F" { $script:Config.frame_warp = Toggle-Bool $script:Config.frame_warp; Save-Active }
            "K" { $script:Config.rt_compact_prebuilt = Toggle-Bool $script:Config.rt_compact_prebuilt; Save-Active }
            "E" { $script:Config.disable_ecoqos = Toggle-Bool $script:Config.disable_ecoqos; Save-Active }
            "S" { $script:Config.subrender_workers = Read-ChoiceFromList "Subrender Workers" @("auto", "2", "4", "6", "8") ([string]$script:Config.subrender_workers); Save-Active }
            "G" { $script:Config.lighting_split = Read-ChoiceFromList "Lighting Split (Paralelismo CPU/GPU)" @("on", "3way", "4way", "off") ([string]$script:Config.lighting_split); Save-Active }
            "X" { $script:Config.frame_catch_up = Toggle-Bool $script:Config.frame_catch_up; Save-Active }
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
        Write-Host "  N. Rain Fix (Chuva v0.7.4+)       : $($script:Config.rain_fix)"
        Write-Host "  A. Audio Cores (P-Cores)          : $($script:Config.audio_cores)"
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
            "N" { $script:Config.rain_fix = Toggle-Bool $script:Config.rain_fix; Save-Active }
            "A" { $script:Config.audio_cores = Read-ChoiceFromList "Cores de Audio" @("fast", "primary", "all") $script:Config.audio_cores; Save-Active }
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

function Menu-ModsUnificados {
    while ($true) {
        Show-Header
        Show-InfoBalloon -Title "COMO FUNCIONA ESTA TELA" -BorderColor "Magenta" -TextColor "Gray" -Lines @(
            "Aqui voce ativa mods e utilitarios extras sem precisar mexer em pastas.",
            "Digite o numero ou letra da opcao. Digite [?] para ver o que cada item faz."
        )
        Write-Host "  [RECURSOS & MODS IN-GAME UNIFICADOS]" -ForegroundColor Magenta
        Write-Host "  1. AetherMandy (Mandy no lugar da Lucia) : $(Format-StatusBadge $script:Config.mandy_edition) (Tecla Traje: $($script:Config.mandy_outfit_key))"
        Write-Host "  2. Tecla Traje AetherMandy               : $($script:Config.mandy_outfit_key)"
        Write-Host "  3. AetherRadio / Spotify (vi_radio): $(Format-StatusBadge $script:Config.aether_radio) [$($script:Config.aether_radio_source)]"
        Write-Host "  4. Fonte / Opcoes Spotify Radio  : Capa=$($script:Config.aether_radio_album_art) | Continuo=$($script:Config.aether_radio_continuous)"
        Write-Host "  5. Volume da AetherRadio         : $($script:Config.aether_radio_volume)%"
        Write-Host "  6. Abrir Pasta de Musicas (AetherRadio)"
        $hcStatus = Get-AetherHotCofVIeStatus -RootDir $RootDir
        $hcLabel = if ($hcStatus.IsInstalled) {
            if ($hcStatus.IsEnabled) { "[LIGADO (VISE)]" } else { "[DESLIGADO (VISE)]" }
        } elseif ($hcStatus.HasVise) {
            "[PRONTO P/ INSTALAR]"
        } else {
            "[REQUER VISE]"
        }
        Write-Host "  N. Controles Nativos Mouse/KB    : $(Format-StatusBadge $script:Config.native_controls) (JF PC Native Controls - F2)"
        Write-Host "  P. AetherMP / FasterMP (Online)  : $(Format-StatusBadge $script:Config.aether_mp) (Multiplayer - F8)"
        Write-Host "  H. Homestead (Casas & Garagens)  : $(Format-StatusBadge $script:Config.homestead) (Pause -> Homestead ou Tecla H)"
        Write-Host "  C. Hot CofVIe (Plugin VISE)      : $hcLabel"
        Write-Host "  7. AetherWardrobe (Editor de Personagem) : $(Format-StatusBadge $script:Config.aether_wardrobe) (Auto-Backup: $(Format-StatusBadge $script:Config.aether_wardrobe_autobackup))"
        Write-Host "  8. AetherSwap (Troca de Protagonista)    : $(Format-StatusBadge $script:Config.aether_swap) (Lucia->$($script:Config.aether_swap_lucia) | Jason->$($script:Config.aether_swap_jason))"
        Write-Host "  9. Personagem no lugar da Lucia (Swap)   : $($script:Config.aether_swap_lucia)"
        Write-Host "  J. Personagem no lugar do Jason (Swap)   : $($script:Config.aether_swap_jason)"
        Write-Host "  V. Runtime VISE (Insert - Mods Luau)     : $(Format-StatusBadge $script:Config.vise_enabled)"
        Write-Host "  K. Assalto ao Banco (Bank Heist)         : $(Format-StatusBadge $script:Config.mod_bank_heist)"
        Write-Host "  T. Patrulha de Leonida (Policia)         : $(Format-StatusBadge $script:Config.mod_leonida_patrol)"
        Write-Host "  F. Carros Voadores (Flying Cars)         : $(Format-StatusBadge $script:Config.mod_flying_cars)"
        Write-Host "  E. Lojas Expandidas / Garagem / Socorro  : Lojas=$(Format-StatusBadge $script:Config.mod_extended_shops) | Garagem=$(Format-StatusBadge $script:Config.mod_garage_lens) | Socorro=$(Format-StatusBadge $script:Config.mod_help_me) | Barras=$(Format-StatusBadge $script:Config.mod_fruitbridge)"
        Write-Host "  B. Fazer Backup dos Saves Agora"
        Write-Host "  L. Limpar Cache de Shaders / Pipeline"
        Write-Host "  ?. O que cada item faz? (Guia Rapido)"
        Write-Host "  0. Voltar"
        $c = Read-Host "`nEscolha"
        switch ($c.ToUpperInvariant()) {
            "1" {
                $script:Config.mandy_edition = Toggle-Bool $script:Config.mandy_edition
                if ($script:Config.mandy_edition -and $script:Config.aether_swap) {
                    $script:Config.aether_swap = $false
                    Write-Host "AetherSwap desativado automaticamente (Mandy Edition tem prioridade)." -ForegroundColor Yellow
                    Start-Sleep -Seconds 1
                }
                Save-Active
            }
            "2" { $script:Config.mandy_outfit_key = Read-ChoiceFromList "Tecla Traje AetherMandy" @("=", "F6", "F7", "F8") $script:Config.mandy_outfit_key; Save-Active }
            "3" { $script:Config.aether_radio = Toggle-Bool $script:Config.aether_radio; Save-Active }
            "4" {
                $sub = Read-ChoiceFromList "Configurar Spotify Radio" @("Alterar Fonte (spotify/local)", "Alternar Capa do Album na Roda", "Alternar Playback Continuo", "Alternar Pausar Spotify ao Iniciar") "Alternar Capa do Album na Roda"
                if ($sub -eq "Alterar Fonte (spotify/local)") {
                    $script:Config.aether_radio_source = Read-ChoiceFromList "Fonte AetherRadio" @("spotify", "local") $script:Config.aether_radio_source
                } elseif ($sub -eq "Alternar Capa do Album na Roda") {
                    $script:Config.aether_radio_album_art = Toggle-Bool $script:Config.aether_radio_album_art
                } elseif ($sub -eq "Alternar Playback Continuo") {
                    $script:Config.aether_radio_continuous = Toggle-Bool $script:Config.aether_radio_continuous
                } elseif ($sub -eq "Alternar Pausar Spotify ao Iniciar") {
                    $script:Config.aether_radio_pause_on_start = Toggle-Bool $script:Config.aether_radio_pause_on_start
                }
                Save-Active
            }
            "5" { $script:Config.aether_radio_volume = Read-IntInRange "Volume AetherRadio (%)" 0 100 $script:Config.aether_radio_volume; Save-Active }
            "6" { Open-AetherRadioMusicFolder -RootDir $RootDir }
            "N" { $script:Config.native_controls = Toggle-Bool $script:Config.native_controls; Save-Active }
            "P" { $script:Config.aether_mp = Toggle-Bool $script:Config.aether_mp; Save-Active }
            "H" { $script:Config.homestead = Toggle-Bool $script:Config.homestead; Save-Active }
            "C" {
                Invoke-AetherHotCofVIeSetup -RootDir $RootDir
                Read-Host "`nPressione Enter para continuar"
            }
            "7" { $script:Config.aether_wardrobe = Toggle-Bool $script:Config.aether_wardrobe; Save-Active }
            "8" {
                $script:Config.aether_swap = Toggle-Bool $script:Config.aether_swap
                if ($script:Config.aether_swap -and $script:Config.mandy_edition) {
                    $script:Config.mandy_edition = $false
                    Write-Host "AetherMandy desativado automaticamente para usar AetherSwap." -ForegroundColor Yellow
                    Start-Sleep -Seconds 1
                }
                Save-Active
            }
            "9" { $script:Config.aether_swap_lucia = Read-ChoiceFromList "Substituto da Lucia" @("Lucia", "Vicki", "Mandy", "Bae-Luxe", "Roxy", "Jason") $script:Config.aether_swap_lucia; Save-Active }
            "J" { $script:Config.aether_swap_jason = Read-ChoiceFromList "Substituto do Jason" @("Jason", "Cal", "Boobie Ike", "Dre'Quan", "Raul", "Brian Heder", "Lucia") $script:Config.aether_swap_jason; Save-Active }
            "V" { $script:Config.vise_enabled = Toggle-Bool $script:Config.vise_enabled; Save-Active }
            "K" { $script:Config.mod_bank_heist = Toggle-Bool $script:Config.mod_bank_heist; Save-Active }
            "T" { $script:Config.mod_leonida_patrol = Toggle-Bool $script:Config.mod_leonida_patrol; Save-Active }
            "F" { $script:Config.mod_flying_cars = Toggle-Bool $script:Config.mod_flying_cars; Save-Active }
            "E" {
                $subMod = Read-ChoiceFromList "Mods Extras VISE (Luau)" @("Lojas Expandidas (Extended Shops)", "Camera de Garagem (Garage Lens)", "Socorro Medico (Help Me)", "Barras FruitBridge") "Lojas Expandidas (Extended Shops)"
                if ($subMod -like "Lojas*") { $script:Config.mod_extended_shops = Toggle-Bool $script:Config.mod_extended_shops }
                elseif ($subMod -like "Camera*") { $script:Config.mod_garage_lens = Toggle-Bool $script:Config.mod_garage_lens }
                elseif ($subMod -like "Socorro*") { $script:Config.mod_help_me = Toggle-Bool $script:Config.mod_help_me }
                elseif ($subMod -like "Barras*") { $script:Config.mod_fruitbridge = Toggle-Bool $script:Config.mod_fruitbridge }
                Save-Active
            }
            "B" {
                $bkp = Backup-AetherSaves -RootDir $RootDir -GameDir $script:Hw.GameDir
                if ($bkp) { Write-Host "Backup salvo em: $bkp" -ForegroundColor Green } else { Write-Host "Nenhuma pasta de save encontrada para backup." -ForegroundColor Yellow }
                Read-Host "Pressione Enter para continuar"
            }
            "L" {
                $cnt = Clear-AetherShaderCache -GameDir $script:Hw.GameDir
                Write-Host "Cache limpo ($cnt diretorios verificados)." -ForegroundColor Green
                Read-Host "Pressione Enter para continuar"
            }
            "?" {
                Show-Header
                Show-InfoBalloon -Title "GUIA RAPIDO: MODS & RECURSOS" -BorderColor "Cyan" -TextColor "White" -Lines @(
                    "- AetherMandy: Joga a historia e mundo livre usando a Mandy no lugar da Lucia.",
                    "- AetherRadio: Adiciona sua propria radio no carro (musicas locais, YouTube, etc).",
                    "- AetherWardrobe: Abre o editor de corpo, rosto e roupas apertando F5 no jogo.",
                    "- AetherSwap: Troca Lucia ou Jason por outros personagens da historia.",
                    "- Homestead: Compre, venda e mobilie 13 casas e 20 garagens (Pause -> Homestead ou H).",
                    "- Hot CofVIe: Mod +18 via VISE (requer VISE instalado em runtime\bin + Python/VS2022).",
                    "- Backup de Saves: Salva uma copia de seguranca do seu progresso antes de testar mods.",
                    "- Limpar Cache: Resolve travamentos visuais ou bugs apos atualizar placa/jogo."
                )
                Read-Host "`nPressione Enter para voltar"
            }
            "0" {
                Sync-AetherModsState -Config $script:Config -RootDir $RootDir -GameBinDir $script:Hw.GameDir
                return
            }
        }
    }
}

# Loop Principal
while ($true) {
    Show-Header
    Show-InfoBalloon -Title "BEM-VINDO AO AETHERFORK UNIFIED" -BorderColor "DarkCyan" -TextColor "Gray" -Lines @(
        "Primeira vez aqui? Aperte [1] para iniciar o jogo com o perfil recomendado.",
        "Quer ajuda para entender cada opcao abaixo? Digite [?] e aperte Enter."
    )
    Write-Host "  [ACOES PRINCIPAIS]" -ForegroundColor Green
    Write-Host "  1. INICIAR JOGO com a configuracao atual" -ForegroundColor Green
    Write-Host "  2. Configurar Perfil Base, Resolucao & Upscaler"
    Write-Host "  3. Configurar Memoria, VRAM & Anti-Pop-in"
    Write-Host "  4. Configurar FPS, Frame Gen, Pacing & Threads"
    Write-Host "  5. Configurar Estabilidade, Protecoes & Logs"
    Write-Host "  C. Configurar Camera, Sensibilidade & 1a Pessoa"
    Write-Host "  M. AetherMenu In-Game (F4 - Carros/Armas/Mods): $(Format-StatusBadge $script:Config.aether_menu)"
    Write-Host "  R. Recursos & Mods In-Game (AetherMandy, Radio, Wardrobe, Swap, Saves)"
    Write-Host "  6. Carregar / Salvar Perfis (Series S, Series X Safe, Hibrido, Custom)"
    Write-Host "  7. Corrigir NVIDIA Shader Heap para 2048 MiB (Anti-0x887A0005)"
    Write-Host "  8. Pre-compilar Pipelines (LARP_PRELOAD=1)"
    Write-Host "  9. Analisar Ultimo Log / Crash"
    Write-Host "  G. Alterar Pasta do Jogo (game_scarlett_master.exe)"
    Write-Host "  ?. O que cada opcao faz? (Explicacao para iniciantes)"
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
        "R" { Menu-ModsUnificados }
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
        "?" {
            Show-Header
            Show-InfoBalloon -Title "GUIA PARA INICIANTES: O QUE CADA ITEM FAZ" -BorderColor "Cyan" -TextColor "White" -Lines @(
                "[1] Iniciar Jogo: Abre o GTA VI usando as configuracoes atuais.",
                "[2] Video/Resolucao: Ajusta qualidade da imagem, nitidez e DLSS/FSR.",
                "[3] Memoria/VRAM: Evita que o mapa suma ou demore a carregar texturas.",
                "[4] FPS/Frame Gen: Controla limite de quadros e geracao de quadros extras.",
                "[5] Estabilidade: Protecoes contra travamentos e fechamento inesperado.",
                "[M] AetherMenu (F4): Liga/desliga o menu de mods dentro do jogo (tecla F4).",
                "[R] Mods & Radio: Ativa Mandy, Radio Customizada, Editor de Personagem e Saves.",
                "[6] Perfis: Troca rapidamente entre configuracoes prontas para seu PC.",
                "[7] Shader Heap: Corrige erro comum em placas NVIDIA (0x887A0005).",
                "[8] Pre-compilar: Carrega shaders antes de jogar para reduzir engasgos.",
                "[9] Analisar Crash: Mostra o motivo se o jogo fechou sozinho.",
                "[G] Pasta do Jogo: Define onde esta o arquivo game_scarlett_master.exe."
            )
            Read-Host "`nPressione Enter para voltar ao menu"
        }
        "Q" { return }
    }
}
