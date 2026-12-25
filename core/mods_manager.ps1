# core\mods_manager.ps1
# Gerenciador Unificado de Recursos e Mods In-Game - GTA6 AetherFork Unified
# Implementacao propria inspirada em:
# - Mandy Edition (baseado em substituicao fixa de protagonista)
# - AetherRadio (baseado em estacao de radio customizada local/streaming)
# - AetherWardrobe (baseado em editor de personagem e guarda-roupa)
# - AetherSwap (baseado em troca livre de protagonistas)
# - Utilitarios de Saves e Cache (baseado em StivenLVDK e DropItLikeItsHot)

function Get-AetherModsConfigDir {
    param([Parameter(Mandatory = $true)][string]$RootDir)
    $dir = Join-Path $RootDir "runtime\aether_mods"
    if (-not (Test-Path $dir)) {
        New-Item -ItemType Directory -Path $dir -Force | Out-Null
    }
    return $dir
}

function Sync-AetherModsState {
    param(
        [Parameter(Mandatory = $true)]$Config,
        [Parameter(Mandatory = $true)][string]$RootDir,
        [string]$GameBinDir = ""
    )

    $modsCfgDir = Get-AetherModsConfigDir -RootDir $RootDir

    # Regra de seguranca: Mandy Edition e AetherSwap alteram o mesmo hook de protagonista.
    # Se ambos estiverem ativos, Mandy Edition tem prioridade e AetherSwap e desativado.
    if ($Config.mandy_edition -and $Config.aether_swap) {
        $Config.aether_swap = $false
    }

    # 1. Mandy Edition (AetherMandy)
    $mandyIni = Join-Path $modsCfgDir "aether_mandy.ini"
    $mandyContent = @(
        "[AetherMandy]"
        "enabled=$($Config.mandy_edition.ToString().ToLowerInvariant())"
        "target_character=Mandy"
        "replace_protagonist=Lucia"
        "swap_places_in_cutscenes=true"
        "naked_toggle_key=$($Config.mandy_outfit_key)"
    )
    Set-Content -Path $mandyIni -Value $mandyContent -Encoding UTF8

    # 2. AetherRadio / Spotify Radio (vi_radio.asi + vi_radio.toml + aether_radio.ini)
    $radioMusicDir = Join-Path $RootDir "runtime\radio_music"
    if (-not (Test-Path $radioMusicDir)) {
        New-Item -ItemType Directory -Path $radioMusicDir -Force | Out-Null
    }
    $radioIni = Join-Path $modsCfgDir "aether_radio.ini"
    $radioContent = @(
        "[AetherRadio]"
        "enabled=$($Config.aether_radio.ToString().ToLowerInvariant())"
        "station_name=$($Config.aether_radio_station)"
        "source=$($Config.aether_radio_source)"
        "music_dir=$radioMusicDir"
        "pause_when_unfocused=$($Config.aether_radio_pause_unfocused.ToString().ToLowerInvariant())"
        "volume=$($Config.aether_radio_volume)"
    )
    Set-Content -Path $radioIni -Value $radioContent -Encoding UTF8

    # Mapeia volume 0..100% para volume_db (-20..+4 dB; 80% = 0 dB)
    $volPct = [Math]::Max(0, [Math]::Min(100, [int]$Config.aether_radio_volume))
    if ($volPct -ge 80) {
        $volDb = [Math]::Round(($volPct - 80) * 4.0 / 20.0, 1)
    } else {
        $volDb = [Math]::Round(($volPct - 80) * 20.0 / 80.0, 1)
    }
    $volDbStr = ($volDb.ToString([System.Globalization.CultureInfo]::InvariantCulture))

    $viRadioToml = Join-Path $modsCfgDir "vi_radio.toml"
    $albumArt = if ($null -ne $Config.aether_radio_album_art) { [bool]$Config.aether_radio_album_art } else { $true }
    $continuous = if ($null -ne $Config.aether_radio_continuous) { [bool]$Config.aether_radio_continuous } else { $false }
    $pauseOnStart = if ($null -ne $Config.aether_radio_pause_on_start) { [bool]$Config.aether_radio_pause_on_start } else { $true }
    $worldRadios = if ($null -ne $Config.aether_radio_world_radios) { [bool]$Config.aether_radio_world_radios } else { $false }
    $ctrlSkip = if ($null -ne $Config.aether_radio_controller_skip) { [bool]$Config.aether_radio_controller_skip } else { $true }
    $autoUpd = if ($Config.aether_radio_auto_update) { [string]$Config.aether_radio_auto_update } else { "off" }

    $viRadioTomlContent = @(
        "# Gerado automaticamente pelo AetherFork Unified (mods_manager.ps1)"
        "volume_db = $volDbStr"
        "album_art = $($albumArt.ToString().ToLowerInvariant())"
        "continuous_playback = $($continuous.ToString().ToLowerInvariant())"
        "pause_on_start = $($pauseOnStart.ToString().ToLowerInvariant())"
        "world_radios = $($worldRadios.ToString().ToLowerInvariant())"
        "controller_skip = $($ctrlSkip.ToString().ToLowerInvariant())"
        "auto_update = `"$autoUpd`""
        "auto_update_rc = `"off`""
    )
    Set-Content -Path $viRadioToml -Value $viRadioTomlContent -Encoding UTF8

    # 3. AetherWardrobe (Editor de Personagem & Guarda-Roupa)
    $wardrobeIni = Join-Path $modsCfgDir "aether_wardrobe.ini"
    $wardrobeContent = @(
        "[AetherWardrobe]"
        "enabled=$($Config.aether_wardrobe.ToString().ToLowerInvariant())"
        "hotkey=F5"
        "auto_backup_save=$($Config.aether_wardrobe_autobackup.ToString().ToLowerInvariant())"
    )
    Set-Content -Path $wardrobeIni -Value $wardrobeContent -Encoding UTF8

    # 4. AetherSwap (Troca de Protagonista)
    $swapIni = Join-Path $modsCfgDir "aether_swap.ini"
    $swapContent = @(
        "[AetherSwap]"
        "enabled=$($Config.aether_swap.ToString().ToLowerInvariant())"
        "hotkey=F5"
        "lucia_replacement=$($Config.aether_swap_lucia)"
        "jason_replacement=$($Config.aether_swap_jason)"
        "use_character_body=$($Config.aether_swap_own_body.ToString().ToLowerInvariant())"
    )
    Set-Content -Path $swapIni -Value $swapContent -Encoding UTF8

    # Se o diretorio bin do jogo existir, espelha os .ini para a pasta mods\ se ela existir
    if ($GameBinDir -and (Test-Path $GameBinDir)) {
        $gameModsDir = Join-Path $GameBinDir "mods"
        if (Test-Path $gameModsDir) {
            Copy-Item -Path (Join-Path $modsCfgDir "*.ini") -Destination $gameModsDir -Force -ErrorAction SilentlyContinue
            Copy-Item -Path (Join-Path $modsCfgDir "vi_radio.toml") -Destination $gameModsDir -Force -ErrorAction SilentlyContinue

            # Gerencia AetherMandy.asi / AetherMandy.asi.disabled se presente na pasta mods
            $mandyOn = Join-Path $gameModsDir "AetherMandy.asi"
            $mandyOff = Join-Path $gameModsDir "AetherMandy.asi.disabled"
            if ($Config.mandy_edition) {
                if ((Test-Path -LiteralPath $mandyOff) -and (-not (Test-Path -LiteralPath $mandyOn))) {
                    Move-Item -LiteralPath $mandyOff -Destination $mandyOn -Force
                }
            } else {
                if (Test-Path -LiteralPath $mandyOn) {
                    Move-Item -LiteralPath $mandyOn -Destination $mandyOff -Force
                }
            }

            # Gerencia vi_radio.asi / vi_radio.asi.disabled (Spotify Radio)
            $radioOn = Join-Path $gameModsDir "vi_radio.asi"
            $radioOff = Join-Path $gameModsDir "vi_radio.asi.disabled"
            if ($Config.aether_radio -and ($Config.aether_radio_source -eq "spotify")) {
                if ((Test-Path -LiteralPath $radioOff) -and (-not (Test-Path -LiteralPath $radioOn))) {
                    Move-Item -LiteralPath $radioOff -Destination $radioOn -Force
                }
            } else {
                if (Test-Path -LiteralPath $radioOn) {
                    Move-Item -LiteralPath $radioOn -Destination $radioOff -Force
                }
            }

            # Gerencia native_input.dll / native_input.dll.disabled (JF PC Native Controls)
            $natOn = Join-Path $gameModsDir "native_input.dll"
            $natOff = Join-Path $gameModsDir "native_input.dll.disabled"
            if ($Config.native_controls) {
                if ((Test-Path -LiteralPath $natOff) -and (-not (Test-Path -LiteralPath $natOn))) {
                    Move-Item -LiteralPath $natOff -Destination $natOn -Force
                }
            } else {
                if (Test-Path -LiteralPath $natOn) {
                    Move-Item -LiteralPath $natOn -Destination $natOff -Force
                }
            }

            # Gerencia sixm.dll + sixm_host.dll (AetherMP / FasterMP - F8)
            foreach ($mpFile in @("sixm.dll", "sixm_host.dll")) {
                $mpOn = Join-Path $gameModsDir $mpFile
                $mpOff = Join-Path $gameModsDir "$mpFile.disabled"
                if ($Config.aether_mp) {
                    if ((Test-Path -LiteralPath $mpOff) -and (-not (Test-Path -LiteralPath $mpOn))) {
                        Move-Item -LiteralPath $mpOff -Destination $mpOn -Force
                    }
                } else {
                    if (Test-Path -LiteralPath $mpOn) {
                        Move-Item -LiteralPath $mpOn -Destination $mpOff -Force
                    }
                }
            }

            # Gerencia homestead.dll / homestead.dll.disabled (Homestead - Tecla H no Pause)
            $hsOn = Join-Path $gameModsDir "homestead.dll"
            $hsOff = Join-Path $gameModsDir "homestead.dll.disabled"
            $hsEnabled = if ($null -ne $Config.homestead) { [bool]$Config.homestead } else { $true }
            if ($hsEnabled) {
                if ((Test-Path -LiteralPath $hsOff) -and (-not (Test-Path -LiteralPath $hsOn))) {
                    Move-Item -LiteralPath $hsOff -Destination $hsOn -Force
                }
            } else {
                if (Test-Path -LiteralPath $hsOn) {
                    Move-Item -LiteralPath $hsOn -Destination $hsOff -Force
                }
            }

            # Gerencia VISE xinput1_4.dll e mods .luau da comunidade em runtime\bin\scripts\
            $binDir = Split-Path -Parent $gameModsDir
            $xinputMain = Join-Path $binDir "xinput1_4.dll"
            $xinputVise = Join-Path $binDir "xinput1_4.dll.vise"
            $xinputVh   = Join-Path $binDir "xinput1_4.dll.vicehook"
            if ($Config.vise_enabled -and (Test-Path -LiteralPath $xinputVise)) {
                Copy-Item -LiteralPath $xinputVise -Destination $xinputMain -Force
            } elseif ((-not $Config.vise_enabled) -and (Test-Path -LiteralPath $xinputVh)) {
                Copy-Item -LiteralPath $xinputVh -Destination $xinputMain -Force
            }

            $scriptsDir = Join-Path $binDir "scripts"
            if (Test-Path -LiteralPath $scriptsDir) {
                $luauMap = @{
                    "bhm.luau"                      = [bool]$Config.mod_bank_heist
                    "leonida_patrol.luau"           = [bool]$Config.mod_leonida_patrol
                    "FlyingCars.luau"               = [bool]$Config.mod_flying_cars
                    "ExtendedShops_pause_icon.luau" = [bool]$Config.mod_extended_shops
                    "GarageLens.luau"               = [bool]$Config.mod_garage_lens
                    "helpme.luau"                   = [bool]$Config.mod_help_me
                    "fruitbridge_bars.luau"         = [bool]$Config.mod_fruitbridge
                }
                foreach ($kv in $luauMap.GetEnumerator()) {
                    $onPath  = Join-Path $scriptsDir $kv.Key
                    $offPath = Join-Path $scriptsDir "$($kv.Key).disabled"
                    if ($kv.Value -and $Config.vise_enabled) {
                        if ((Test-Path -LiteralPath $offPath) -and (-not (Test-Path -LiteralPath $onPath))) {
                            Move-Item -LiteralPath $offPath -Destination $onPath -Force
                        }
                    } else {
                        if (Test-Path -LiteralPath $onPath) {
                            Move-Item -LiteralPath $onPath -Destination $offPath -Force
                        }
                    }
                }
            }
        }
    }
}

function Get-AetherHotCofVIeStatus {
    param([Parameter(Mandatory = $true)][string]$RootDir)
    $binDir = Join-Path $RootDir "runtime\bin"
    $viseCore = Join-Path $binDir "vise_core.dll"
    $asiOn = Join-Path $binDir "plugins\hotcofvie.asi"
    $asiOff = Join-Path $binDir "plugins\hotcofvie.asi.disabled"
    $srcDir = Join-Path $RootDir "runtime\extras\hot-cofvie"

    return [PSCustomObject]@{
        HasSource     = (Test-Path -LiteralPath (Join-Path $srcDir "setup.cmd"))
        SourceDir     = $srcDir
        HasVise       = (Test-Path -LiteralPath $viseCore)
        IsInstalled   = ((Test-Path -LiteralPath $asiOn) -or (Test-Path -LiteralPath $asiOff))
        IsEnabled     = (Test-Path -LiteralPath $asiOn)
        AsiOnPath     = $asiOn
        AsiOffPath    = $asiOff
    }
}

function Invoke-AetherHotCofVIeSetup {
    param([Parameter(Mandatory = $true)][string]$RootDir)
    $st = Get-AetherHotCofVIeStatus -RootDir $RootDir
    if (-not $st.HasSource) {
        Write-Host "`n[ERRO] Pasta fonte do Hot CofVIe nao encontrada em $($st.SourceDir)." -ForegroundColor Red
        return
    }
    if (-not $st.HasVise) {
        Write-Host "`n[AVISO] Hot CofVIe e um plugin do VISE (nao roda apenas com ViceHook.dll)." -ForegroundColor Yellow
        Write-Host "  1. Baixe o VISE Runner Bundle (Install-VISE.cmd) em: https://github.com/letilav0/VISE/releases/latest" -ForegroundColor Gray
        Write-Host "  2. Instale o VISE apontando para a pasta: $(Join-Path $RootDir 'runtime\bin')" -ForegroundColor Gray
        Write-Host "  3. Requisitos de compilacao: Python 3.12+ (no PATH), CMake e Visual Studio 2022 (C++ Desktop)." -ForegroundColor Gray
        Write-Host "  4. Depois volte aqui para rodar a compilacao/instalacao automatica do Hot CofVIe." -ForegroundColor Gray
        return
    }
    if ($st.IsInstalled) {
        if ($st.IsEnabled) {
            Move-Item -LiteralPath $st.AsiOnPath -Destination $st.AsiOffPath -Force
            Write-Host "Hot CofVIe DESATIVADO (plugins\hotcofvie.asi.disabled)." -ForegroundColor Yellow
        } else {
            Move-Item -LiteralPath $st.AsiOffPath -Destination $st.AsiOnPath -Force
            Write-Host "Hot CofVIe ATIVADO (plugins\hotcofvie.asi)." -ForegroundColor Green
        }
        return
    }

    $binDir = Join-Path $RootDir "runtime\bin"
    Write-Host "`nIniciando setup do Hot CofVIe para o runner: $binDir" -ForegroundColor Cyan
    Push-Location $st.SourceDir
    try {
        & cmd.exe /c "setup.cmd --runner `"$binDir`""
    } finally {
        Pop-Location
    }
}

function Test-AetherModsConflicts {
    param(
        [Parameter(Mandatory = $true)]$Config,
        [Parameter(Mandatory = $true)][string]$RootDir
    )
    $warnings = @()
    $modsDir = Join-Path $RootDir "runtime\bin\mods"
    if (-not (Test-Path -LiteralPath $modsDir)) { return $warnings }

    $activeAsi = Get-ChildItem -LiteralPath $modsDir -Filter "*.asi" -ErrorAction SilentlyContinue
    $viceHook = Join-Path $modsDir "ViceHook.dll"
    $xinput = Join-Path $RootDir "runtime\bin\xinput1_4.dll"
    if ($activeAsi.Count -gt 0 -and (-not (Test-Path -LiteralPath $viceHook))) {
        $warnings += "Existem mods .asi ativos em runtime\bin\mods, mas ViceHook.dll nao foi encontrado."
    }
    if ($activeAsi.Count -gt 0 -and $Config.aether_menu -and (-not (Test-Path -LiteralPath $xinput))) {
        $warnings += "runtime\bin\xinput1_4.dll ausente: mods .asi e Homestead podem nao carregar."
    }
    $hsRoot = Join-Path $modsDir "Homestead"
    $hsDll = Join-Path $modsDir "homestead.dll"
    if ((Test-Path -LiteralPath $hsDll) -and (-not (Test-Path -LiteralPath $hsRoot))) {
        $warnings += "homestead.dll esta ativo, mas a pasta runtime\bin\mods\Homestead esta ausente."
    }
    return $warnings
}

function Open-AetherRadioMusicFolder {
    param([Parameter(Mandatory = $true)][string]$RootDir)
    $radioMusicDir = Join-Path $RootDir "runtime\radio_music"
    if (-not (Test-Path $radioMusicDir)) {
        New-Item -ItemType Directory -Path $radioMusicDir -Force | Out-Null
    }
    Start-Process explorer.exe $radioMusicDir
}

function Backup-AetherSaves {
    param(
        [Parameter(Mandatory = $true)][string]$RootDir,
        [string]$GameDir = ""
    )
    $backupRoot = Join-Path $RootDir "backups\saves"
    if (-not (Test-Path $backupRoot)) {
        New-Item -ItemType Directory -Path $backupRoot -Force | Out-Null
    }
    $stamp = Get-Date -Format "yyyyMMdd_HHmmss"
    $dest = Join-Path $backupRoot "save_backup_$stamp"

    $candidates = @()
    if ($GameDir) {
        $candidates += (Join-Path $GameDir "data\7952987A")
        $candidates += (Join-Path $GameDir "saves")
    }
    $candidates += (Join-Path $RootDir "runtime\saves")

    $copied = $false
    foreach ($src in $candidates) {
        if (Test-Path $src) {
            New-Item -ItemType Directory -Path $dest -Force | Out-Null
            Copy-Item -Path (Join-Path $src "*") -Destination $dest -Recurse -Force -ErrorAction SilentlyContinue
            $copied = $true
            break
        }
    }

    if ($copied) {
        return $dest
    }
    return $null
}

function Clear-AetherShaderCache {
    param([string]$GameDir = "")
    $cleared = 0
    if ($GameDir -and (Test-Path $GameDir)) {
        $cacheTargets = @(
            (Join-Path $GameDir "cache"),
            (Join-Path $GameDir "shader_cache"),
            (Join-Path $GameDir "bin\cache")
        )
        foreach ($t in $cacheTargets) {
            if (Test-Path $t) {
                Get-ChildItem -Path $t -File -Recurse -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
                $cleared++
            }
        }
    }
    return $cleared
}
