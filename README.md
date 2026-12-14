# ⚡ GTA VI — AetherFork Unified (Motor VODKA v0.7.1)

> **Mais FPS na cidade, sombras corrigidas, zero pop-in e fim dos fechamentos (`0x887A0005`).**  
> Um launcher unificado baseado no motor **VODKA v0.7.0**, com **Menu de Configuração Manual completo**, perfis prontos para **Series S**, **Series X (10 GB+ VRAM)** e **RTX 3080**, além de proteções automáticas pré-voo e diagnóstico de logs.

---

## 🎯 Principais Recursos

- **🚀 Motor VODKA v0.7.1:**
  - Correção de sombras granuladas/quadriculadas e partículas/fumaça piscando em GPUs NVIDIA (`32 lanes`).
  - Melhoria nos reflexos da água (sem pontinhos coloridos na borda), nuvens/texturas 3D e flashes de exposição.
  - GPU Texture Detiling, Sparse Textures e compactação de VRAM para GPUs de 8–10 GB.
  - Redução de engasgos ao mirar/dar zoom, saves em thread separada e `warm-manifest-v1.bin` para boot rápido (~10 s após o 1º cache).
  - Suporte a **DLSS**, **FSR 3.1**, **Intel XeSS 3.0.2**, resoluções **16:10 / Ultrawide**, **FOV em 1ª pessoa**, **Tema visual Aether (`F9`/`F10`)** e **Mouse Raw Thread** (`1:1` sem limite de giro).
- **🎛️ AetherMenu In-Game (`F4`):**
  - Menu nativo compilado em C++ e desenhado direto dentro do jogo (sem abrir janelas externas), com opção **Liga/Desliga** pela tecla **`M`** no `AetherFork.cmd`.
  - Visual **Aether Cyan** (`#00E5FF`), idioma **PT-BR** padrão, permitindo spawnar **carros, helicópteros, tanques, barcos, Mod Shop completo, armas, bonecos/companheiros, roupas, dinheiro, teleporte, noclip e clima**.
- **🛡️ Proteção Anti-Crash (`0x887A0005` / `XDXR`):**
  - Verifica antes de abrir o jogo se a **Agility SDK (`D3D12Core.dll`)**, **`SDL3.dll`**, **Pagefile**, **NVIDIA Shader Heap (`2048 MiB`)** e caminho (fora de pastas em nuvem) estão corretos.
- **🩺 Diagnóstico Automático:**
  - Se o jogo fechar com erro, o analisador lê `crashes.log` e `play.log` na hora e mostra a causa e como resolver em português.

---

## 📦 Guia Completo: Como Baixar, Instalar e Executar (Passo a Passo)

> **⚠️ Leia antes de começar:** Siga exatamente os passos abaixo para evitar os erros mais comuns (`D3D12 XDXR Error`, `0x887A0005`, `0xE06D7363`).

### Passo 1 — Requisitos do PC
- **Sistema:** Windows 10 (build 19041 / 20H1 ou superior) ou Windows 11 (64-bit), atualizado.
- **GPU:** Placa com suporte a **DirectX 12 + DXR 1.1 (Ray Tracing)** e Mesh Shaders:
  - **NVIDIA:** RTX série 20, 30, 40 ou 50 (driver atualizado). *Placas GTX 10/16 não possuem DXR 1.1 completo.*
  - **AMD:** RX série 6000, 7000 ou 9000 (driver atualizado; suporte experimental).
- **Memória Virtual (Pagefile):** Recomendado deixar em **"Gerenciado pelo sistema"** em um SSD com espaço livre (`Commit Limit >= 32 GB` para PCs com 16 GB de RAM).
- **Arquivos do jogo:** Você já precisa ter no PC a pasta original do jogo (`game_scarlett_master.exe` + arquivos `.rpf` e pasta `data`).

### Passo 2 — Baixar para uma pasta local (FORA da nuvem!)
1. Baixe ou clone este repositório para um caminho curto, **sem acentos** e **fora de pastas sincronizadas em nuvem** (ex.: `C:\Jogos\AetherFork_Unified`):
   ```powershell
   git clone https://github.com/UrbanEdu19/AetherFork_Unified.git C:\Jogos\AetherFork_Unified
   ```
   *(Se baixar o `.zip` pelo GitHub, extraia em `C:\Jogos\AetherFork_Unified` — **não** coloque em pastas sincronizadas em nuvem.)*

### Passo 3 — Instalar os SDKs obrigatórios (1ª vez)
O GitHub não armazena as DLLs de DirectX e upscaling. **Sem este passo, o jogo dá erro `D3D12 XDXR Error` / `D3D12Core.dll` ausente.**

1. Abra o **PowerShell** dentro da pasta `C:\Jogos\AetherFork_Unified` e execute:
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\scripts\setup-sdks.ps1
   ```
2. Aguarde concluir com a mensagem verde. Isso baixa e valida (com SHA-256) para `runtime\bin\`:
   - **D3D12 Agility SDK `1.620.2`** (`D3D12\D3D12Core.dll`)
   - **NVIDIA DLSS / DLSS-RR / Streamline** (`dlss\`, `streamline\`)
   - **AMD FidelityFX FSR 3.1** (`fsr\`)
   - **Intel XeSS 3.0.2** (`xess\`)
   - **MFG-Unlocker** (`mfg\`) e **SDL3** (`SDL3.dll`)

### Passo 4 — Configurar o Launcher (1ª vez)
1. Dê duplo clique em **`AetherFork.cmd`**.
2. Pressione **`G`** e cole o caminho completo da pasta onde está o `game_scarlett_master.exe` (ex.: `C:\Jogos\GTA6`).
3. *(Obrigatório para GPUs NVIDIA na 1ª vez)* Pressione **`7`** (**Corrigir NVIDIA Shader Heap para 2048 MiB**) e aceite a janela de Administrador (UAC). Isso evita o crash `0x887A0005`.
4. *(Opcional)* Pressione **`8`** para pre-compilar os shaders antes de jogar, ou vá direto ao Passo 5.

### Passo 5 — Escolher o Perfil e Jogar
No menu principal, pressione **`6`** para escolher um perfil pronto (ou ajuste manualmente nos menus **`2`**, **`3`**, **`4`**, **`5`** e **`C`**):

| Perfil | Para quem é |
|---|---|
| `rtx3080_10gb_cidade_fluida.json` | **RTX 3080 10 GB (Cidade Fluida v0.7.0):** Series S + 1440p + DLSS Quality (Preset M) + Texturas Full + Raw Mouse |
| `series_s_balanced_fg.json` | **Fluidez Geral (8–10 GB VRAM):** Series S + DLSS Balanced + FG 2x |
| `series_s_fps_boost.json` | **Mais FPS Base + Nitidez:** Escala `0.54`, Sharpening `0.5`, sem Motion Blur |
| `series_s_quality_native.json` | **Máxima Nitidez:** Series S + DLSS Quality (sem Frame Generation) |
| `series_x_safe_10gb.json` | **Series X em 10 GB VRAM:** 1440p + DLSS Balanced + `1 level down` em texturas |
| `hybrid_aether.json` | **Híbrido:** Leveza do Series S com streaming máximo (`3600 MB`) + cache de MIPs (`512 MB`) |

Depois é só apertar **`1`** (**INICIAR JOGO**)!

---

## 🎮 Atalhos Dentro do Jogo
- **`F4`** (ou **`RB + D-Pad Esquerda`** no controle) — Abre/fecha o **AetherMenu** (carros, helicópteros, tanques, armas, bonecos, roupas, dinheiro, teleporte, noclip e mais).
- **`F9`** — Liga/desliga o painel de FPS, frametime e VRAM (com tema visual Aether e escala ajustável no menu `5`).
- **`F10`** — Abre o menu interno de ajustes gráficos em tempo real (escala, FOV em 1ª pessoa, sharpening, FPS, etc.).
- **`F7`** — Alterna câmera em primeira pessoa.

---

## 🩺 Solução Rápida de Problemas Comuns
- **`D3D12 XDXR Error: D3D12SerializeVersionedRootSignature`:** Você não rodou o `scripts\setup-sdks.ps1` (falta `runtime\bin\D3D12\D3D12Core.dll`), ou a GPU não suporta DXR 1.1, ou o projeto está em pasta sincronizada em nuvem.
- **`0x887A0005` / `DEVICE_REMOVED`:** Rode a opção **`7`** (NVIDIA Shader Heap 2048 MiB) como Administrador e use um perfil `Series S`.
- **`0xE06D7363` / `out of memory` / `Codigo de Saida: 1`:** Verifique se o Pagefile do Windows está em **"Gerenciado pelo sistema"** no SSD (`>= 32 GB` Commit Limit) e confira as últimas linhas de `runtime\logs\play.log`.

---

## ⚠️ Aviso Legal
Este repositório **não contém nenhum arquivo, asset ou executável do jogo**. É necessário possuir os arquivos localmente para executar.
