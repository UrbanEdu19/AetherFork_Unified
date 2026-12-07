# core\crash_analyzer.ps1
# Analisador estruturado de logs (play.log e crashes.log) com diagnostico em PT-BR.

function Invoke-AetherLogDiagnosis {
    param(
        [Parameter(Mandatory = $true)][string]$RootDir,
        [int]$ExitCode = 0
    )

    $playLog = Join-Path $RootDir "runtime\logs\play.log"
    $crashLog = Join-Path $RootDir "runtime\data\7952987A\crashes.log"

    Write-Host ""
    Write-Host "============================================================================" -ForegroundColor Cyan
    Write-Host "  DIAGNOSTICO POS-EXECUCAO (AetherFork Unified)" -ForegroundColor Cyan
    Write-Host "============================================================================" -ForegroundColor Cyan

    $hexCode = if ($ExitCode -ne 0) { "0x{0:X8}" -f ($ExitCode -band 0xFFFFFFFF) } else { "0x00000000" }
    Write-Host "  Codigo de Saida: $ExitCode ($hexCode)" -ForegroundColor $(if ($ExitCode -eq 0) { "Green" } else { "Red" })

    if (Test-Path -LiteralPath $playLog) {
        $fpsLines = Select-String -LiteralPath $playLog -Pattern "fps," -ErrorAction SilentlyContinue | Select-Object -Last 3
        if ($fpsLines) {
            Write-Host "`n  [Ultimas metricas de performance em play.log]" -ForegroundColor Yellow
            foreach ($l in $fpsLines) {
                Write-Host "   $($l.Line.Trim())"
            }
        }

        $memLines = Select-String -LiteralPath $playLog -Pattern "card memory, the system's count" -ErrorAction SilentlyContinue | Select-Object -Last 2
        if ($memLines) {
            Write-Host "`n  [Uso de VRAM observado]" -ForegroundColor Yellow
            foreach ($m in $memLines) {
                Write-Host "   $($m.Line.Trim())"
            }
        }

        $advisor = Select-String -LiteralPath $playLog -Pattern "\[advisor\]" -ErrorAction SilentlyContinue
        if ($advisor) {
            Write-Host "`n  [Avisos do Advisor]" -ForegroundColor Magenta
            foreach ($a in $advisor) {
                Write-Host "   $($a.Line.Trim())"
            }
        }
    } else {
        Write-Host "  play.log ainda nao encontrado em $playLog" -ForegroundColor DarkGray
    }

    if (Test-Path -LiteralPath $crashLog) {
        $tail = Get-Content -LiteralPath $crashLog -Tail 15 -ErrorAction SilentlyContinue
        if ($tail) {
            $joined = $tail -join "`n"
            Write-Host "`n  [Ultimo registro em crashes.log]" -ForegroundColor Red
            $tail | ForEach-Object { Write-Host "   $_" -ForegroundColor DarkRed }

            Write-Host "`n  [Causa Raiz Provavel e Correcao]" -ForegroundColor Yellow
            if ($joined -match "0x887A0005|0x887A0006") {
                Write-Host "   -> DXGI_ERROR_DEVICE_REMOVED / DEVICE_HUNG ($($Matches[0]))." -ForegroundColor White
                if ($joined -match "nv-profile|no list was in flight|shader heap") {
                    Write-Host "   -> CAUSA: Heap de shaders NVIDIA (padrao 512 MiB) estourou!" -ForegroundColor Red
                    Write-Host "   -> ACAO: Use a opcao 'Corrigir NVIDIA Shader Heap (2048 MiB)' no menu principal." -ForegroundColor Green
                } else {
                    Write-Host "   -> CAUSA: Timeout/saturacao da GPU ou VRAM/TDR excedido." -ForegroundColor Red
                    Write-Host "   -> ACAO: Reduza 'card_budget_mb' (ex: 8000), 'stream_budget_mb' (ex: 2800-3200), use Reflex 'on' (nao 'boost') ou ative '1 level down' em texture_detail." -ForegroundColor Green
                }
            } elseif ($joined -match "0xc0000005") {
                Write-Host "   -> Access Violation (0xC0000005)." -ForegroundColor White
                if ($joined -match "\+0x2215c35|\+0x23cf683") {
                    Write-Host "   -> CAUSA: Watchdog de 30s do jogo encerrou a execucao apos travamento de I/O ou compilacao." -ForegroundColor Red
                    Write-Host "   -> ACAO: Rode 'Pre-compilar Pipelines' no menu ou desative 'title_watchdog' temporariamente." -ForegroundColor Green
                } else {
                    Write-Host "   -> CAUSA: Ponteiro nulo ou pagina nao mapeada no guest (pressao de commit/RAM ou recurso evicted)." -ForegroundColor Red
                    Write-Host "   -> ACAO: Verifique se o Pagefile do Windows tem >= 32 GB (System Managed em SSD) e aumente 'host_ram_floor_mb' para 1280." -ForegroundColor Green
                }
            } elseif ($joined -match "0x80000003") {
                Write-Host "   -> Breakpoint/Assertion do motor (0x80000003)." -ForegroundColor White
                if ($joined -match "0x3e42541") {
                    Write-Host "   -> CAUSA: Arquivo data\ttdb\graphics\ttdb_graphics.ttpf ausente ou incompleto na pasta do jogo." -ForegroundColor Red
                } elseif ($joined -match "0x2219650") {
                    Write-Host "   -> CAUSA: Series S nao suporta 'upscaler_mode = native' em 1080p. Use 'quality' ou 'balanced'." -ForegroundColor Red
                }
            } elseif ($ExitCode -eq -1073740791) {
                Write-Host "   -> 0xC0000409 (WaterTarget / Commit Limit)." -ForegroundColor White
                Write-Host "   -> ACAO: Verifique o Pagefile do Windows (>= 2x RAM em SSD) e force larp.exe para GPU de Alto Desempenho." -ForegroundColor Green
            }
        }
    }
    Write-Host "============================================================================" -ForegroundColor Cyan
}
