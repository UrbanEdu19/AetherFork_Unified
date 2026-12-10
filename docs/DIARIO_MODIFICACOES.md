# Diário de Modificações — GTA6 AetherFork Unified

Este diário registra todas as melhorias aplicadas ao projeto `GTA6_AetherFork_Unified` a partir da análise dos repositórios em `C:\Users\Admin\Desktop\Launchers` (**`larp-main`** e **`larp-amd-main`**), com foco em **desempenho, FPS, gráficos, estabilidade de VRAM/RAM e carregamento de cenário**.

---

## 📅 2026-12-08 — Atualização do Motor (`larp.exe`) e Scripts do Launcher

### 1. Compilação e Atualização do Binário (`larp-main` -> `runtime\bin\`)
- **Fonte compilada:** `C:\Users\Admin\Desktop\Launchers\larp-main` via `cargo build --release -p larp`.
- **Backups preservados:**
  - `runtime\bin\larp.exe.bak` (binário anterior de `07/12/2026`).
  - `runtime\bin\shader-replace.bak\` (shaders anteriores).
- **Arquivos atualizados:**
  - `runtime\bin\larp.exe` (novo executável compilado com alocador global **`mimalloc`**, reduzindo contenção multithread e fragmentação de memória no Windows).
  - `runtime\bin\shader-replace\` (243 arquivos DXIL/views/interface compilados junto com o novo motor).
- **Correção crítica de compatibilidade:** O `larp.exe` anterior (`177` variáveis `LARP_*`) não possuía suporte real às variáveis `LARP_RESIDENCY_PRIORITY`, `LARP_OWNERLESS_VIEWS`, `LARP_DESCRIPTOR_STRIPES`, `LARP_WARM_MANIFEST`, `LARP_WAIT_SPIN_US` e `LARP_DS_TOUCHPAD`. O novo binário (`200` variáveis `LARP_*`) ativa todas essas otimizações nativamente.
- **Validação pós-build:**
  - `larp.exe --version`: `larp 0.1.0` (`17.957.376` bytes).
  - Teste funcional dos módulos PowerShell (`Get-AetherHardwareInfo` + `Test-AetherPreFlight`): `GPU=NVIDIA GeForce RTX 3080 | VRAM=10240 MB | PreFlight OK: True | Errors=0 | Warnings=0`.
  - Nota: `LARP_HDR`, `LARP_MEMORY_ORPHANS` e `LARP_DSP_REVERB` constam na documentação de `larp-main`, mas ainda não aparecem no código compilado atual — ficam já integrados nos scripts do launcher para compatibilidade futura sem causar erros.

---

### 2. Melhorias nos Scripts PowerShell (`core\` e `scripts\`)

#### `core\hardware_probe.ps1`
- Adicionada detecção de GPU AMD (`IsAmd`) além de NVIDIA (`IsNvidia`), permitindo aplicar proteções específicas de GPU automaticamente.

#### `core\config_manager.ps1`
- Adicionados valores padrão de desempenho, gráficos, memória e controles em `Set-AetherConfigDefaults`:
  - **Memória / Cenário / VRAM:**
    - `residency_priority = $true` (`LARP_RESIDENCY_PRIORITY=1`): prioriza render targets, depth e frame generation na VRAM WDDM, evitando despejo prematuro em GPUs de 6–12 GB.
    - `ownerless_views = 1048576` (`LARP_OWNERLESS_VIEWS=1048576`): evita vazamento contínuo na tabela de views em sessões longas.
    - `memory_orphans = $true` (`LARP_MEMORY_ORPHANS=1`): libera cópias no host de buffers liberados pelo jogo, economizando RAM/commit.
    - `dstorage_staging_mb = "64"` (`LARP_DSTORAGE_STAGING_MB=64`): dobra o buffer de staging do DirectStorage (padrão do jogo era 32 MB) para acelerar streaming de texturas/cenário em SSDs NVMe.
  - **Desempenho / Latência / Boot:**
    - `wait_spin_us = 20` (`LARP_WAIT_SPIN_US=20`): polling curto antes de bloquear em waits de objeto único, reduzindo latência de sincronização.
    - `warm_manifest = $true` (`LARP_WARM_MANIFEST=1`): acelera inicializações subsequentes pulando tradução de shaders já compilados em disco (`warm-manifest-v1.bin`).
    - `opt_release_held = $true` (`LARP_OPT_RELEASE_HELD=1`): reduz contenção de `RELEASING` usando thread de baixa prioridade `larp-reaper`.
    - `fast_heap_tables = $true` (`LARP_FAST_HEAP_TABLES=1`): cache fast-path de tabelas de heap.
    - `fg_backend = "ngx"` (`LARP_FG_BACKEND`): permite alternar entre `ngx` e `streamline`.
    - `mfg_unlocker = $false` (`LARP_MFG_UNLOCKER`): suporte a Multi-Frame Generation (RTX 40/50) quando ativado.
    - `reflex_sleep = $true` (`LARP_REFLEX_SLEEP`): controle do sleep pré-tick do Reflex.
    - `nvidia_shadow_replace = "auto"` (`LARP_NVIDIA_SHADOW_REPLACE`): seleção automática de shader de sombra (`-O3` ou `-Od` em Blackwell para evitar `ptxas` OOM).
  - **Gráficos / Display / Ultrawide:**
    - `hdr = $false`, `hdr_max_nits = "auto"`, `hdr_paper_white = 150` (`LARP_HDR`, `LARP_HDR_MAX_NITS`, `LARP_HDR_PAPER_WHITE`).
    - `no_tearing = $false` (`LARP_NO_TEARING`).
    - `hud_placement = "centered"`, `hud_scale = "100%"` (`LARP_HUD_PLACEMENT`, `LARP_HUD_SCALE` para monitores ultrawide).
  - **Áudio / Controles / AMD:**
    - `dsp_reverb = $true` (`LARP_DSP_REVERB`): permite desativar reverb de convolução na CPU caso ocorra stutter de áudio.
    - `ds_haptics = $true`, `ds_touchpad = "auto"` (`LARP_DS_HAPTICS`, `LARP_DS_TOUCHPAD`).
    - `amd_glass_prepass = $false` (`LARP_AMD_GLASS_PREPASS`): proteção automática para GPUs AMD.

#### `core\stability_guard.ps1`
- Exporta todas as novas variáveis `LARP_*` acima de forma isolada por sessão.
- Aplica `LARP_AMD_GLASS_PREPASS` automaticamente quando `IsAmd` é detectado.
- Gera automaticamente `runtime\logs\system.log` antes de iniciar o jogo (inspirado no `larp-amd-main`), registrando GPU, VRAM, CPU, RAM, Commit Limit e perfil ativo (sem dados pessoais do usuário).

#### `core\menu_cli.ps1`
- **Menu Vídeo:** adicionadas opções **HDR10 (`H`)**, **Anti-Tearing (`T`)** e **HUD Ultrawide/Escala (`U`)**.
- **Menu Memória:** adicionadas opções **DirectStorage Staging (`6`)**, **Memory Orphans (`7`)** e **Residency Priority (`8`)**.
- **Menu Performance:** adicionadas opções **FG Backend (`B`)**, **MFG Unlocker (`M`)**, **Wait Spin (`W`)** e **NVIDIA Shadow Replace (`R`)**.
- **Menu Estabilidade:** adicionadas opções **Keep World Load (`K`)** (que existia na config mas faltava no menu), **Warm Manifest (`M`)** e **DSP Reverb CPU (`D`)**.
- **Menu Câmera & Controles:** adicionadas opções **DualSense Haptics USB (`6`)** e **DualSense Touchpad (`7`)**.

#### `core\crash_analyzer.ps1`
- Adicionado diagnóstico para:
  - Erro `ptxas` OOM em GPUs RTX 50 Blackwell (orientando `NVIDIA Shadow Replace = od`).
  - Erros NVIDIA NGX / Streamline (`0xBAD00001` / `0xBAD00004`).
  - Dica específica para AMD RX 6000 (RDNA 2) indicando o fork `larp-amd` em caso de `0x887A0005`.

#### `scripts\setup-sdks.ps1`
- Atualizado o filtro de cópia do Streamline SDK para incluir também `sl.interposer.dll`, `sl.dlss_g.dll`, `sl.reflex.dll`, `sl.pcl.dll` e `sl.common.dll` em `runtime\bin\dlss\`, viabilizando o modo `fg_backend = "streamline"` e `mfg_unlocker`.
