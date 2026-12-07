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

    # 3. NVIDIA Shader Heap via larp.exe nv-profile
    if ($info.IsNvidia -and (Test-Path -LiteralPath $info.LarpExePath)) {
        try {
            $nvOut = (& $info.LarpExePath nv-profile 2>&1) -join "`n"
            $info.NvShaderHeapText = $nvOut.Trim()
            if ($nvOut -match "(\d+)\s*MiB") {
                $info.NvShaderHeapMb = [int]$Matches[1]
            } elseif ($nvOut -match "default|512|none|not set|no profile") {
                $info.NvShaderHeapMb = 512
            }
        } catch {}
    }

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
