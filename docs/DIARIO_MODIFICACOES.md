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

---

## 📦 O que já existe no projeto (`GTA6_AetherFork_Unified`)

- **Motor base & Runtimes (`runtime\bin\`):**
  - `larp.exe` baseado no motor **VODKA** (com alocador `mimalloc`), D3D12 Agility SDK `1.620.2`, NVIDIA DLSS / DLSS-RR / Streamline, Universal MFG-Unlocker `1.7.3`, AMD FidelityFX `2.4.0` (FSR 3.1), **Intel XeSS `3.0.2`** e `SDL3 3.4.20`.
- **Arquitetura Modular PowerShell (`core\`):**
  - `hardware_probe.ps1`: detecção automática de GPU NVIDIA/AMD, VRAM, CPU, RAM, Commit Limit, `NvShaderHeapMb`, HAGS e conflitos de overlay.
  - `config_manager.ps1`: gerenciamento de perfis JSON + geração automática de `runtime\data\7952987A\settings.ini` preservando ajustes ao vivo do menu `F10`.
  - `stability_guard.ps1`: validação pré-voo (`Test-AetherPreFlight`), correção de NVIDIA Shader Heap (`2048 MiB`), isolamento de variáveis `LARP_*`, registro de `system.log` e captura de `play.log`.
  - `crash_analyzer.ps1`: diagnóstico automático pós-execução em PT-BR para `0x887A0005`, `0xC0000005`, `0x80000003`, `0xE06D7363`, `0xC0000409` e erros de Streamline/ptxas.
  - `menu_cli.ps1`: menu interativo completo (`AetherFork.cmd`) para Vídeo, Memória/VRAM, Performance/FG, Estabilidade, Câmera/Controles, Perfis e Preload.
- **Perfis Prontos (`profiles\`):**
  - `series_s_balanced_fg.json`, `series_s_fps_boost.json`, `series_s_quality_native.json`, `series_x_safe_10gb.json`, `hybrid_aether.json`, `Urban_1.json` e `rtx3080_10gb_cidade_fluida.json`.

---

## 📅 2026-12-11 — Atualização para VODKA v0.5.5, Fluidez na Cidade, Raw Mouse & XeSS 3.0.2

### 1. Backup de Segurança
- Criado backup completo do estado anterior em `backups\2026-12-11_pre_v055\` (incluindo `core\`, `scripts\`, `profiles\`, `docs\`, `active_config.json`, `larp.exe`, `shader-replace\` e cópia integral de `runtime\data\7952987A\saves` e `storage`).

### 2. Compilação e Atualização do Motor (`vodka-main` v0.5.5 -> `runtime\bin\`)
- **Fonte compilada:** `C:\Users\Admin\Desktop\Launchers\vodka-main` (`cargo build --release --locked -p larp` com `dxc.exe` do Vulkan SDK `1.4.363.1`).
- **Binário atualizado:** `runtime\bin\larp.exe` (`vodka 0.1.0`, `27.611.136` bytes).
- **Shaders limpos:** `runtime\bin\shader-replace\` atualizado com os **163 arquivos ativos** da v0.5.5 (excluindo os 13 shaders aposentados listados em `RETIRED`).
- **Principais ganhos trazidos do `vodka v0.5.5`:**
  - **Mais FPS na cidade e menor latência de CPU:** Async Compute Queue ativo (`LARP_ASYNC_COMPUTE=1`), pipeline compilation throttling seguro (`wait_for_commit_headroom`), fix de queda de FPS em GPUs de 8–10 GB após 15–20 min e fix de `DLSS-G` em VRAM justa.
  - **Qualidade de imagem:** correção do bug `narrow_guarded_selects` (fumaça/explosões vermelhas à noite e em interiores), correção de moiré em DLSS Ray Reconstruction, correção de maquiagem no espelho e halos na água.
  - **Movimentação e câmera fluidas:** thread dedicada de Raw Input para mouse (`vodka-raw-mouse` via `LARP_MOUSE_RAW_THREAD=1`), remoção do limite de rotação (~330°/s via `LARP_TURN_LIMIT=0`) para movimentos rápidos com DLSS/FG, e Frame Pacing aprimorado no FG (`fg_pace_made` + `fg_hudless`).
  - **Boot rápido:** suporte completo a `warm-manifest-v1.bin` (`LARP_WARM_MANIFEST=1`), pulando ~97% dos pipelines já compilados em ~70 ms após o primeiro cache.

### 3. SDKs, Scripts e Perfil Otimizado (`scripts\`, `core\`, `profiles\`)
- **`scripts\get-runtimes.ps1` e `scripts\setup-sdks.ps1`:** adicionado suporte e download verificado (SHA-256 + assinatura Intel) para **Intel XeSS SDK 3.0.2** (`libxess.dll`, `libxess_fg.dll`, `libxell.dll`) em `runtime\bin\xess\`, e adicionado `runtime/bin/xess/` ao `.gitignore`.
- **`core\config_manager.ps1` e `core\stability_guard.ps1`:**
  - Corrigida a variável de tearing para o padrão real do VODKA (`LARP_NO_TEARING` -> `LARP_TEARING`).
  - Integradas as variáveis nativas da v0.5.5: `LARP_VSYNC`, `LARP_HIDE_PIPELINE_BANNER`, `LARP_WEATHER_FIX`, `LARP_ASYNC_COMPUTE`, `LARP_MOUSE_RAW_THREAD`, `LARP_TURN_LIMIT` e `LARP_GAME_LANGUAGE`.
- **`core\menu_cli.ps1`:**
  - Adicionados **XeSS** como opção de Upscaler e Frame Generator, resoluções **16:10** (`1920x1200`, `2560x1600`, `3840x2400`), **VSync Explícito (`V`)**, **Ocultar Banner de Shaders (`B`)**, **Async Compute (`A`)**, **Mouse Raw Thread (`8`)**, **Limite de Giro 330°/s (`9`)** e **Dynamic Weather Fix (`W`)**.
- **`profiles\rtx3080_10gb_cidade_fluida.json`:**
  - Novo perfil calibrado para **RTX 3080 10 GB + 16 threads + 32 GB RAM**: `series-s` (evita o gargalo de ~9.000 draws/frame do `series-x` que derrubava para 15 FPS na cidade), `2560x1440`, `dlss` (`quality`, Preset `m`, sharpening `0.1`), `texture_detail = full`, `stream_budget_mb = 3800`, `card_budget_mb = 8800`, `kept_mips_mb = 384`, `frame_generation = off` (evita ghosting/sombra fantasma em volta do carro; opcional via menu/F10), `async_compute = false` (evita artefatos de sombra no carro), `mouse_raw_thread = true` e `turn_limit = false`.
- **Correção pós-log (`play.log`):**
  - Removidas chaves desconhecidas de `settings.ini` (`language`, `exposure`, `keep_graphics_pipelines`) que geravam avisos no log, e definido `async_compute = $false` por padrão em `config_manager.ps1`.

---

## 📅 2026-12-12 — Atualização para VODKA v0.7.0, Correção de Sombras, Pré-voo Reforçado & Guia Completo

### 1. Backup de Segurança
- Criado backup completo em `backups\2026-12-12_pre_v070\` (incluindo `core\`, `scripts\`, `profiles\`, `docs\`, `active_config.json`, `larp.exe`, `shader-replace\` e cópia integral de `runtime\data\7952987A\saves` e `storage`).

### 2. Compilação e Atualização do Motor (`vodka-main` v0.7.0 -> `runtime\bin\`)
- **Fonte compilada:** `C:\Users\Admin\Desktop\Launchers\vodka-main` (`cargo build --release --locked -p larp` com `dxc.exe` do Vulkan SDK `1.4.363.1`).
- **Binário e Shaders:** `runtime\bin\larp.exe` e `runtime\bin\shader-replace\` atualizados com os shaders ativos da `v0.7.0` (excluindo `RETIRED`).
- **Principais ganhos trazidos do `vodka v0.6.0`–`v0.7.0`:**
  - **Sombras e Reflexos:** correção de alocação de amostras de sombra ray-traced e máscaras em GPUs de 32 lanes (NVIDIA), shader de tiled shadow reescrito, alinhamento de 16 px no DLSS (v0.6.3) e correção de reflexos listrados em GI Ultra.
  - **FPS, Stutter e VRAM na Cidade:** GPU texture detiling + sparse textures + compactação em blocos menores sob pressão de VRAM, reuso de texturas ao mirar/dar zoom (elimina engasgos de mira), saves em background thread e Series S DLAA experimental até 1440p.
  - **Controles & UI:** menu inicial responsivo durante compilação de shaders, FOV em 1ª pessoa (`first_person_fov`), escala do overlay `F9` (`panel_scale` / `LARP_PANEL_SCALE`), `LARP_PARACHUTE_GUARD=1` e suporte experimental a AMD Radeon (`vodka-rdna v1.2.3`).

### 3. Melhorias nos Scripts e Documentação (`core\`, `README.md`)
- **`core\stability_guard.ps1`:** verificação obrigatória de `runtime\bin\D3D12\D3D12Core.dll` e `SDL3.dll` no pré-voo, aviso de uso em pastas sincronizadas em nuvem e exportação de `LARP_PANEL_SCALE` e `LARP_PARACHUTE_GUARD`.
- **`core\crash_analyzer.ps1`:** diagnóstico para `D3D12SerializeVersionedRootSignature` / `D3D12 XDXR Error` e exibição automática das últimas linhas de `play.log` em falhas sem `crashes.log`.
- **`core\config_manager.ps1` e `core\menu_cli.ps1`:** suporte a `first_person_fov` (menu Câmera `F`), `panel_scale` (menu Estabilidade `P`) e `parachute_guard` (menu Estabilidade `G`).
- **`README.md`:** reescrito com guia passo a passo detalhado de instalação, execução e solução de problemas para novos usuários.

---

## 📅 2026-12-13 — Motor VODKA v0.7.1 & Tema Visual Aether

### 1. Backup de Segurança
- Criado backup completo em `backups\2026-12-13_pre_v071\` (incluindo `core\`, `scripts\`, `profiles\`, `docs\`, `active_config.json`, `larp.exe`, `shader-replace\` e cópia integral de `saves` e `storage`).

### 2. Atualização do Motor (`vodka-main` v0.7.1 -> `runtime\bin\`)
- **Fonte compilada:** `C:\Users\Admin\Desktop\Launchers\vodka-main` (`cargo build --release --locked -p larp` com `dxc.exe`).
- **Melhorias integradas da `v0.7.1`:**
  - **Partículas / Fumaça em GPUs 32-lane (NVIDIA):** correção de partículas piscando e trocando de textura.
  - **Reflexos na água & Nuvens:** coordenadas full-res e separação de `scene color` na água (reduz pontos coloridos na borda), além de correção de layout de texturas 3D (nuvens) e flashes de exposição.
  - **Novas opções integradas nos menus (`core\config_manager.ps1`, `core\stability_guard.ps1`, `core\menu_cli.ps1`):** `record_priority` (`LARP_RECORD_PRIORITY`), `sun_tile_pack` (`LARP_SUN_TILE_PACK`) e **Tema Visual Aether** (`LARP_OVERLAY_THEME = "obsidian;accent=#00e5ff;bg=#090d16;ok=#38bdf8;warn=#facc15"`) para o overlay `F9` e menu `F10`.

### 3. AetherMenu In-Game (`F4`) & Melhorias de Pré-Voo
- Compilado o plugin nativo **`runtime\bin\mods\AetherMenu.asi`** (`v1.0.0-Aether`) e o addon **`runtime\bin\mods\AetherCaos.asi`** em C++ com identidade visual própria (**Aether Cyan** `#00E5FF` sem tema de Natal, wordmark `AETHERMENU` / `aetherfork`, idioma **Português Brasil `pt-BR`** forçado antes da construção dos menus, página **`Extras AetherFork`** com dinheiro rápido, combo sobrevivente e limpeza de área, **`Modo Caos Aether`** em PT-BR e atalho **`F4`** sem conflito).
- Adicionado controle **Liga/Desliga** no menu principal do `AetherFork.cmd` (tecla **`M`**), alternando o loader `xinput1_4.dll`, `AetherMenu.asi` e `AetherCaos.asi` sem abrir nenhuma janela externa.
- Adicionada verificação no pré-voo para pasta de saves duplicada (`runtime\data\7952987A\saves\saves`).
