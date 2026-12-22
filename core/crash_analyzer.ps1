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

        if ($ExitCode -ne 0 -and -not (Test-Path -LiteralPath $crashLog)) {
            $errTail = Get-Content -LiteralPath $playLog -Tail 12 -ErrorAction SilentlyContinue
            if ($errTail) {
                Write-Host "`n  [Ultimas linhas de play.log]" -ForegroundColor Red
                $errTail | ForEach-Object { Write-Host "   $_" -ForegroundColor DarkRed }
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
                } elseif ($joined -match "ptxas|191ecaed66eea3b1") {
                    Write-Host "   -> CAUSA: Compilacao do shader de sombras (ptxas OOM em RTX 50 Blackwell)." -ForegroundColor Red
                    Write-Host "   -> ACAO: Defina 'NVIDIA Shadow Replace' como 'od' no menu Performance." -ForegroundColor Green
                } else {
                    Write-Host "   -> CAUSA: Timeout/saturacao da GPU ou VRAM/TDR excedido (ou bug RDNA2 em AMD RX 6000)." -ForegroundColor Red
                    Write-Host "   -> ACAO: Reduza 'card_budget_mb' (ex: 8000), 'stream_budget_mb' (ex: 2800-3200), use Reflex 'on' (nao 'boost') ou ative '1 level down' em texture_detail. Em AMD RX 6000, use o build larp-amd." -ForegroundColor Green
                }
            } elseif ($joined -match "0xBAD00001|0xBAD00004") {
                Write-Host "   -> Erro NVIDIA NGX / Streamline ($($Matches[0]))." -ForegroundColor White
                Write-Host "   -> ACAO: Verifique as DLLs em runtime\bin\dlss\ (rode scripts\setup-sdks.ps1) ou volte 'FG Backend' para 'ngx' e desative 'MFG Unlocker'." -ForegroundColor Green
            } elseif ($joined -match "0xc0000005") {
                Write-Host "   -> Access Violation (0xC0000005)." -ForegroundColor White
                if ($joined -match "\+0x2215c35|\+0x23cf683") {
                    Write-Host "   -> CAUSA: Watchdog de 30s do jogo encerrou a execucao apos travamento de I/O ou compilacao." -ForegroundColor Red
                    Write-Host "   -> ACAO: Rode 'Pre-compilar Pipelines' no menu ou tente iniciar novamente (shaders ja compilados ficam salvos)." -ForegroundColor Green
                } elseif ($joined -match "amdxc64\.dll") {
                    Write-Host "   -> CAUSA: Falha no compilador de shaders AMD (amdxc64.dll)." -ForegroundColor Red
                    Write-Host "   -> ACAO: Atualize o driver AMD Radeon, limpe o cache de shaders e teste o perfil Series S." -ForegroundColor Green
                } elseif ($joined -match "nvwgf2umx\.dll|sl\.interposer|mfgunlocker") {
                    Write-Host "   -> CAUSA: Falha no driver NVIDIA / Streamline / MFG-Unlocker ($($Matches[0]))." -ForegroundColor Red
                    Write-Host "   -> ACAO: Desative 'MFG Unlocker' ou 'Frame Generation' e atualize o driver NVIDIA." -ForegroundColor Green
                } elseif ($joined -match "larp-image-") {
                    Write-Host "   -> CAUSA: Access Violation dentro do codigo do jogo (possivel Pagefile baixo ou .rpf corrompido)." -ForegroundColor Red
                    Write-Host "   -> ACAO: Verifique se o Pagefile do Windows e 'Gerenciado pelo sistema' (>= 2x RAM) e valide os arquivos .rpf." -ForegroundColor Green
                } else {
                    Write-Host "   -> CAUSA: Ponteiro nulo ou pagina nao mapeada no guest (pressao de commit/RAM ou recurso evicted)." -ForegroundColor Red
                    Write-Host "   -> ACAO: Verifique se o Pagefile do Windows tem >= 32 GB (System Managed em SSD) e teste desativar MFG-Unlocker." -ForegroundColor Green
                }
            } elseif ($joined -match "0x80000003") {
                Write-Host "   -> Breakpoint/Assertion do motor (0x80000003)." -ForegroundColor White
                if ($joined -match "0x3e42541") {
                    Write-Host "   -> CAUSA: Arquivo data\ttdb\graphics\ttdb_graphics.ttpf ausente ou incompleto na pasta do jogo." -ForegroundColor Red
                } elseif ($joined -match "0x2237178|0x2237320") {
                    Write-Host "   -> CAUSA: appdata0.rpf ausente ou corrompido. Garanta que game_scarlett_master.exe esta na mesma pasta dos .rpf." -ForegroundColor Red
                } elseif ($joined -match "0x2219650") {
                    Write-Host "   -> CAUSA: Series S nao suporta 'upscaler_mode = native' em 1080p. Use 'quality' ou 'balanced'." -ForegroundColor Red
                } elseif ($joined -match "0x1ce6e13|0x29defb1") {
                    Write-Host "   -> CAUSA: Arquivo .rpf corrompido ou truncado na pasta do jogo. Re-copie os arquivos do jogo." -ForegroundColor Red
                } elseif ($joined -match "0x247af2d") {
                    Write-Host "   -> CAUSA: Falha de alocacao/leitura de arquivo ou recurso ausente (+0x247af2d). Valide a pasta do jogo e o Pagefile." -ForegroundColor Red
                } elseif ($joined -match "0x2215c35|0x23cf683") {
                    Write-Host "   -> CAUSA: Watchdog de 30s durante compilacao inicial de shaders/pipelines." -ForegroundColor Red
                    Write-Host "   -> ACAO: Inicie novamente ou rode 'Pre-compilar Pipelines' — os shaders ja compilados ficam salvos." -ForegroundColor Green
                }
            } elseif ($joined -match "0x[Ee]06[Dd]7363") {
                Write-Host "   -> Excecao C++ nao tratada (0xE06D7363)." -ForegroundColor White
                if ($joined -match "title said:\s*(.+)") {
                    Write-Host "   -> Mensagem do jogo: $($Matches[1].Trim())" -ForegroundColor Yellow
                }
                if ($joined -match "D3D12SerializeVersionedRootSignature|D3D12 XDXR Error") {
                    Write-Host "   -> CAUSA: Falha ao serializar Root Signature DXR (geralmente falta D3D12Core.dll da Agility SDK ou driver de GPU/Windows desatualizado)." -ForegroundColor Red
                    Write-Host "   -> ACAO: 1) Rode 'scripts\setup-sdks.ps1' para instalar runtime\bin\D3D12\D3D12Core.dll; 2) Atualize o driver da GPU; 3) Mova a pasta para fora do OneDrive (ex: C:\Jogos\AetherFork_Unified)." -ForegroundColor Green
                } elseif ($joined -match "887a0005|887a0006|887a0007") {
                    Write-Host "   -> CAUSA: Reset do driver da GPU. Rode 'Corrigir NVIDIA Shader Heap (2048 MiB)' e use Series S em GPUs de 8 GB." -ForegroundColor Red
                } elseif ($joined -match "8007000e|bad_alloc|out of memory") {
                    Write-Host "   -> CAUSA: Falta de memoria/Pagefile no Windows. Configure o Pagefile como 'Gerenciado pelo sistema' e feche apps pesados." -ForegroundColor Red
                } elseif ($joined -match "sl\.|mfgunlocker|nvngx") {
                    Write-Host "   -> CAUSA: Falha em DLSS / Streamline / Frame Generation. Desative MFG-Unlocker ou Frame Generation e atualize o driver." -ForegroundColor Red
                } else {
                    Write-Host "   -> ACAO: Atualize o driver da GPU e teste sem Frame Generation / MFG-Unlocker." -ForegroundColor Green
                }
            } elseif ($ExitCode -eq 78) {
                Write-Host "   -> GPU sem suporte a DirectX 12 Hardware Ray Tracing (exit 78)." -ForegroundColor Red
                Write-Host "   -> ACAO: O jogo exige GPU com suporte a DXR (NVIDIA RTX serie 20+ ou AMD RX serie 6000+)." -ForegroundColor Green
            } elseif ($ExitCode -eq -1073740791) {
                Write-Host "   -> 0xC0000409 (WaterTarget / Commit Limit / iGPU selecionada)." -ForegroundColor White
                Write-Host "   -> ACAO: Verifique o Pagefile do Windows (>= 2x RAM em SSD) e force larp.exe para GPU de Alto Desempenho nas Configuracoes Graficas do Windows." -ForegroundColor Green
            } elseif ($ExitCode -eq -2005270523) {
                Write-Host "   -> 0x887A0005 (DXGI_ERROR_DEVICE_REMOVED): GPU travou ou Shader Heap NVIDIA < 2048 MiB." -ForegroundColor Red
                Write-Host "   -> ACAO: Rode a opcao [7] (NVIDIA Shader Heap 2048 MiB) no menu principal e verifique a temperatura/OC da GPU." -ForegroundColor Green
            } elseif ($ExitCode -eq -1073741819) {
                Write-Host "   -> 0xC0000005 (Access Violation): Memoria insuficiente, mod conflitante ou DLL desatualizada." -ForegroundColor Red
            } elseif ($ExitCode -eq -2147483645) {
                Write-Host "   -> 0x80000003 (Breakpoint): Verifique arquivos .rpf, ttdb_graphics.ttpf ou Pagefile." -ForegroundColor Red
            }
        }
    }
    Write-Host "============================================================================" -ForegroundColor Cyan
}
