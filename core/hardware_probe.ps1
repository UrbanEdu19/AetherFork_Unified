# core\hardware_probe.ps1
# Sonda de hardware, caminhos do jogo, commit limit e NVIDIA Shader Heap.

function Get-AetherHardwareInfo {
    param(
        [Parameter(Mandatory = $true)][string]$RootDir
    )

    $info = [ordered]@{
        GpuName           = "Desconhecida"
        VramMb            = 0
        IsNvidia          = $false
        IsAmd             = $false
        RamGb             = 16
        CommitLimitGb     = 0
        CommitTotalGb     = 0
        CpuThreads        = [Environment]::ProcessorCount
        NvShaderHeapMb    = $null
        NvShaderHeapText  = "Desconhecido"
        GameDir           = ""
        GameExeExists     = $false
        TtdbGraphicsOk    = $false
        LarpExePath       = (Join-Path $RootDir "runtime\bin\larp.exe")
        HagsEnabled       = $true
        DeveloperMode     = $false
        GpuPrefHighPerf   = $true
        ConflictingApps   = @()
    }

    # 1. GPU via nvidia-smi (preferencial) ou WMI
    $nvSmi = Get-Command "nvidia-smi" -ErrorAction SilentlyContinue
    if ($nvSmi) {
        try {
            $smiOut = & nvidia-smi --query-gpu=name,memory.total --format=csv,noheader,nounits 2>$null | Select-Object -First 1
            if ($smiOut -and $smiOut -match "^(.+?),\s*(\d+)") {
                $info.GpuName = $Matches[1].Trim()
                $info.VramMb = [int]$Matches[2]
                $info.IsNvidia = $true
            }
        } catch {}
    }

    if ($info.VramMb -eq 0) {
        try {
            $gpu = Get-CimInstance Win32_VideoController -ErrorAction SilentlyContinue |
                Sort-Object AdapterRAM -Descending | Select-Object -First 1
            if ($gpu) {
                $info.GpuName = $gpu.Name
                if ($gpu.AdapterRAM) {
                    $info.VramMb = [math]::Round($gpu.AdapterRAM / 1MB)
                }
                if ($gpu.Name -match "NVIDIA|GeForce|RTX|GTX") {
                    $info.IsNvidia = $true
                } elseif ($gpu.Name -match "AMD|Radeon") {
                    $info.IsAmd = $true
                }
            }
        } catch {}
    }

    # 2. RAM fisica e Commit Limit (Virtual Memory)
    try {
        $cs = Get-CimInstance Win32_ComputerSystem -ErrorAction SilentlyContinue
        if ($cs -and $cs.TotalPhysicalMemory) {
            $info.RamGb = [math]::Round($cs.TotalPhysicalMemory / 1GB)
        }
        $os = Get-CimInstance Win32_OperatingSystem -ErrorAction SilentlyContinue
        if ($os) {
            $info.CommitLimitGb = [math]::Round(($os.TotalVirtualMemorySize) / 1MB, 1)
            $usedKb = $os.TotalVirtualMemorySize - $os.FreeVirtualMemory
            $info.CommitTotalGb = [math]::Round($usedKb / 1MB, 1)
        }
    } catch {}

    # 3. NVIDIA Shader Heap via vodka/larp.exe nvprofile (exit 0 = elevado/2048+, exit 2 = precisa UAC/512)
    if ($info.IsNvidia -and (Test-Path -LiteralPath $info.LarpExePath)) {
        try {
            $nvOut = (& $info.LarpExePath nvprofile 2>&1) -join "`n"
            $nvExit = $LASTEXITCODE
            $info.NvShaderHeapText = $nvOut.Trim()
            if ($nvExit -eq 0) {
                $info.NvShaderHeapMb = 2048
            } elseif ($nvExit -eq 2) {
                $info.NvShaderHeapMb = 512
            } elseif ($nvOut -match "(\d+)\s*MiB") {
                $info.NvShaderHeapMb = [int]$Matches[1]
            } elseif ($nvOut -match "default|512|none|not set|no profile") {
                $info.NvShaderHeapMb = 512
            }
        } catch {}
    }

    # 3b. HAGS (Hardware-Accelerated GPU Scheduling) e Preferencia de GPU no Windows
    if ($info.IsNvidia) {
        try {
            $gdKey = "HKLM:\SYSTEM\CurrentControlSet\Control\GraphicsDrivers"
            $hwSch = (Get-ItemProperty -Path $gdKey -Name "HwSchMode" -ErrorAction SilentlyContinue).HwSchMode
            $info.HagsEnabled = ($hwSch -eq 2)
        } catch {}
    }
    try {
        $devKey = "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\AppModelUnlock"
        $devVal = (Get-ItemProperty -Path $devKey -Name "AllowDevelopmentWithoutDevLicense" -ErrorAction SilentlyContinue).AllowDevelopmentWithoutDevLicense
        $info.DeveloperMode = ($devVal -eq 1)
    } catch {}
    try {
        $prefKey = "HKCU:\Software\Microsoft\DirectX\UserGpuPreferences"
        $prefVal = (Get-ItemProperty -Path $prefKey -Name $info.LarpExePath -ErrorAction SilentlyContinue).($info.LarpExePath)
        $adapters = @(Get-CimInstance Win32_VideoController -ErrorAction SilentlyContinue)
        if ($adapters.Count -ge 2) {
            $info.GpuPrefHighPerf = ($prefVal -and $prefVal -match "GpuPreference=2")
        }
    } catch {}

    # 3c. Overlays e remappers conflitantes (inspirado em vodka-main pcsetup.rs)
    try {
        $procs = @(Get-Process -ErrorAction SilentlyContinue | Select-Object -ExpandProperty ProcessName)
        $suspects = @("DS4Windows", "reWASD", "RTSS", "RivaTuner", "MSIAfterburner", "SpecialK", "Medal", "Overwolf")
        $info.ConflictingApps = @($suspects | Where-Object { $procs -contains $_ })
    } catch {}

    # 4. Caminho do jogo e integridade basica
    $gameDirFile = Join-Path $RootDir "runtime\game-dir.txt"
    if (Test-Path -LiteralPath $gameDirFile) {
        $gd = (Get-Content -LiteralPath $gameDirFile -TotalCount 1 -ErrorAction SilentlyContinue)
        if ($gd) {
            $info.GameDir = $gd.Trim()
            $exePath = Join-Path $info.GameDir "game_scarlett_master.exe"
            $info.GameExeExists = Test-Path -LiteralPath $exePath
            $ttdb = Join-Path $info.GameDir "data\ttdb\graphics\ttdb_graphics.ttpf"
            $info.TtdbGraphicsOk = Test-Path -LiteralPath $ttdb
        }
    }

    return [PSCustomObject]$info
}

function Set-AetherGameDir {
    param(
        [Parameter(Mandatory = $true)][string]$RootDir,
        [Parameter(Mandatory = $true)][string]$GameDir
    )
    $clean = $GameDir.Trim().Trim('"')
    $exe = Join-Path $clean "game_scarlett_master.exe"
    if (-not (Test-Path -LiteralPath $exe)) {
        throw "Executavel nao encontrado em: $exe"
    }
    $gameDirFile = Join-Path $RootDir "runtime\game-dir.txt"
    Set-Content -LiteralPath $gameDirFile -Value $clean -Encoding ASCII
    return $clean
}
