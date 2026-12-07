# Relatório Técnico de Auditoria e Guia de Validação — AetherFork Unified

## 1. Origens Auditadas
- **Projeto A (`VIctory-NVIDIA`):** `C:\Users\Admin\Desktop\GTA\GTA6.Xbox.v1.0.2.1-CYBERLEEK` (logs em `%LOCALAPPDATA%\victory\logs\` e `%LOCALAPPDATA%\VIctory\data\7952987A\crashes.log`).
- **Projeto B (`Larp`):** Encontrado em `C:\Users\Admin\Desktop\Launchers\Larp` (a pasta `C:\Users\Admin\Desktop\Fork` estava vazia no momento da auditoria; logs do Larp em `Larp\logs\play.log` e `Larp\data\7952987A\crashes.log`).

## 2. Diagnóstico Confirmado nos Logs
### Projeto A (`VIctory-NVIDIA`)
- **CPU / Preparação de Frame:** `victory-nvidia-20261206-182904.log` registra `12.9 fps` (`77.4 ms/frame`), sendo **`58.6 ms` em preparação de CPU** (`22.8 ms / 51.0 MB` de `copies` e `17.3 ms / 1.0 MB` de `copying back` GPU->CPU por frame).
- **Pop-in e Travamentos (Series S / Series X):** `VICTORY_RESIDENT_AHEAD` acumulou `42.221` operações (`145.178 ms` totais, picos de `104.9 ms`, `42.360 ms` esperando `MakeResident` e `22.868 ms` esperando `Map`), além de `6.355` slots em `waiting` e `VICTORY_SLOT_EVICT` com `0` despejos efetivos no log.
- **Crashes (`crashes.log`):** `0x887A0005` / `0x887A0006`, `0x8007000E` (`E_OUTOFMEMORY` ao fechar command lists), `0x80070057` e `0xC0000005` (watchdog `+0x23cf683` e `VCRUNTIME140.dll`).

### Projeto B (`Larp`)
- **Desempenho e Redução de Carga (Series S):** `Larp\logs\play.log` registra **`19.3–24.7 fps`** (`40.4–51.7 ms/frame`), com apenas **`8.4–12.6 ms` de preparação na CPU**, **`0.1 ms` de `copies` (`0.2–0.3 MB`)** e **`0.1 ms` de `copying back` (`0.0 MB`)**. VRAM usada: **`1.610 MB` de `9.283 MB`**.
- **Por que o Larp tem falhas pontuais de textura no Series S:** `options.ini` limitava `stream_budget = 2000` (abaixo dos `3977 MB` nativos do Series S) em saída `2560x1440`.
- **Por que o Larp trava no Series X:** Series X eleva `stream_budget` nativo para `6236 MB` + render targets maiores + `reflex = boost` (clock/carga no limite), saturando GPUs de 10 GB VRAM.
- **Causa Raiz dos CTDs (`crashes.log`):**
  1. **`0x887A0005` (`DXGI_ERROR_DEVICE_REMOVED`) em 4 de 5 crashes:** O heap de shaders da NVIDIA estava no padrão **`512 MiB`**, estourando após carregar ~2.200+ pipelines (`no list was in flight and no page fault: the device was removed outside our command lists (on NVIDIA check the shader heap: larp.exe nv-profile)`).
  2. **`0xC0000005` (`write 0xc8: nothing mapped there`):** Pressão de commit / mapeamento sob 16 GB RAM.

## 3. Guia de Validação
1. Abra `AetherFork.cmd` e execute a opção **`7`** para aplicar `nv-profile --mb 2048` (requer UAC uma única vez).
2. Rode a opção **`8`** (`LARP_PRELOAD=1`) na primeira vez para aquecer o cache de pipelines sem travar no mundo aberto.
3. Teste o perfil **`series_s_balanced_fg.json`** (`stream_budget_mb = 3200`, `kept_mips_mb = 384`, `reflex = on`) para validar 60 FPS fluidos com FG sem falhas de textura e sem `0x887A0005`.
4. Teste o perfil **`series_x_safe_10gb.json`** (`2560x1440`, `stream_budget_mb = 3800`, `texture_detail = 1 level down`, `card_budget_mb = 8200`) para validar estabilidade do Series X em 10 GB VRAM.
