# ⚡ GTA VI — AetherFork Unified

> **Plug & Play, Launcher `.exe` moderno, motor próprio otimizado para FPS real, DLSS 5 / Neural Rendering nativo estilo MFG, sombras solares ultra-definidas, identidade visual exclusiva AetherFork e 100% em Português do Brasil.**

---

## 🇧🇷 Português (Brasil)

### ✨ O que há no AetherFork Unified?

- **🖥️ Launcher Gráfico (`AetherFork.exe`) & Modo Avançado (`AetherFork.cmd`):**
  - Gerenciamento de perfis com 1 clique (**RTX 3080 10 GB**, **Series S Fluido**, **Series X Safe**, **Híbrido**, **Laptop 6 GB VRAM**).
  - Configuração completa de **Vídeo & Gráficos**, **Memória & Fluidez**, **Mods In-Game**, **Sistema & SDKs** e **Logs & Diagnóstico**.
  - Sincronização em tempo real com `active_config.json` e `settings.ini`, preservando suas preferências feitas no menu **F10** dentro do jogo.
- **🚀 Motor Otimizado para FPS Real & Qualidade Gráfica:**
  - **DLSS / FSR 3.1 / XeSS 2.0.2**, **Filtro Anisotrópico 16x**, **Reflexos Completos**, **Sombras do Sol em Ultra**, **SSRO otimizado**, **Estabilizador de Quadros (Frame Pacing)**, **NVIDIA Reflex** e **Anti-EcoQoS (Windows 11)**.
  - **Neural Rendering (DLSS 5 / MFG) Nativo:** funciona diretamente dentro do jogo sem precisar de aplicativos externos, com suporte à DLL oficial `nvngx_dlssnr.dll` e shader nativo de alto contraste/micro-detalhes (`20%` a `300%`, modos `Natural`, `Padrão` e `Cinematográfico`).
  - **Otimizações de CPU/GPU:** `LARP_CULL_FIRST=1`, arenas de upload compartilhadas (`LARP_UPLOAD_ARENA_SHARED=1`), residência assíncrona de texturas (`LARP_ASYNC_RESIDENT=1`) e proteção automática anti-crash (`0x887A0005`).
- **🎨 Identidade Visual Exclusiva AetherFork:**
  - Painel **F9** e Menu **F10** com logo própria **AetherFork**, paleta azul/ciano/esmeralda e **100% traduzidos para Português do Brasil**.

### 🎮 Funções dos Menus & Atalhos no Jogo

| Atalho | Menu / Recurso | O que você controla |
|---|---|---|
| **`F4`** *(ou `RB + D-Pad Esq`)* | **AetherMenu + Plus + Caos** | Spawn de veículos, armas, roupas, teleporte, clima, dinheiro, noclip, Mod Shop e eventos dinâmicos. |
| **`F5`** | **AetherWardrobe / AetherSwap** | Editor de aparência, roupas, troca de protagonistas (Lucia/Jason) e backup automático de save. |
| **`F7`** | **Câmera em 1ª Pessoa** | Alterna entre 3ª e 1ª pessoa em tempo real (a pé ou em veículos). |
| **`F8`** | **AetherMP** | Recursos multiplayer experimentais. |
| **`F9`** | **Painel de Desempenho AetherFork** | Exibe FPS reais, frame time, 1% mín, 0.1% mín, resolução interna/saída e uso de VRAM. |
| **`F10`** | **Configurações Ao Vivo do Motor** | Menu completo em PT-BR com 7 abas: **Gráficos** (Upscaling, DLSS 5/MFG, Fluidez, Detalhes, Efeitos), **Tela** (Resolução, FPS, HDR), **Controles** (Mouse, Teclado, Direção), **Teclas**, **Controle**, **DualSense** e **Avançado** (Sombras, Iluminação, Água, Texturas, Mundo). |
| **`Insert`** | **Runtime VISE + Mods Luau** | Gerenciador de mods Luau: **Assalto ao Banco**, **Patrulha de Leonida**, **Carros Voadores**, **Lojas Expandidas**, **Câmera de Garagem**, **Socorro Médico** e **Barras FruitBridge**. |
| **`H`** *(no Pause)* | **Homestead** | Compre, venda e personalize **13 casas e 20 garagens** pelo mapa. |
| **`=`** | **AetherMandy** | Alterna o traje da personagem Mandy. |
| **Rádio do Carro** | **AetherRadio** | Integração com **Spotify** ou arquivos MP3 locais da pasta `runtime/radio_music`. |

### 📦 Passo a Passo de Instalação

1. **Baixe ou clone o projeto** em uma pasta local fora de serviços em nuvem como OneDrive (ex.: `C:\Jogos\GTA6_AetherFork_Unified`):
   ```powershell
   git clone https://github.com/UrbanEdu19/AetherFork_Unified.git C:\Jogos\GTA6_AetherFork_Unified
   ```
2. **Instale os SDKs e runtimes (1ª vez):**
   Abra o PowerShell na pasta do projeto e execute:
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\scripts\setup-sdks.ps1
   ```
3. **Configure e inicie pelo `AetherFork.exe`:**
   - Vá na aba **Sistema & SDKs**, clique em **Procurar Pasta...** e aponte para a pasta onde está o `game_scarlett_master.exe`.
   - Em placas NVIDIA, clique em **Corrigir NVIDIA Shader Heap (2048 MiB)** na primeira vez.
   - Escolha seu perfil na aba **Início & Perfis** e clique em **▶ INICIAR JOGO**.
   - Seus saves ficam armazenados com segurança em `runtime\data\7952987A\storage`.

---

## 🇺🇸 English

### ✨ What's Included in AetherFork Unified?

- **🖥️ Modern GUI Launcher (`AetherFork.exe`) & Advanced CLI (`AetherFork.cmd`):**
  - 1-click hardware profiles (**RTX 3080 10 GB**, **Series S Smooth**, **Series X Safe**, **Hybrid**, **Laptop 6 GB VRAM**).
  - Real-time sync with `active_config.json` and `settings.ini`, preserving every tweak made inside the in-game **F10** menu.
- **🚀 Engine Optimized for Real FPS & Visual Fidelity:**
  - **DLSS / FSR 3.1 / XeSS 2.0.2**, **16x Anisotropic Filtering**, **Ultra Sun Shadows**, **Full Reflections**, **Frame Pacing**, **NVIDIA Reflex**, and **Windows 11 Anti-EcoQoS**.
  - **Native DLSS 5 / Neural Rendering (MFG Style):** runs directly inside the game without external apps, supporting `nvngx_dlssnr.dll` and a built-in high-contrast/micro-detail shader (`20%` to `300%`, `Natural`, `Standard`, and `Cinematic` styles).
  - **CPU/GPU Optimizations:** `LARP_CULL_FIRST=1`, shared texture upload arenas (`LARP_UPLOAD_ARENA_SHARED=1`), asynchronous texture residency (`LARP_ASYNC_RESIDENT=1`), and automatic anti-crash protection (`0x887A0005`).

### 🎮 In-Game Menus & Hotkeys

| Hotkey | Menu / Feature | Description |
|---|---|---|
| **`F4`** *(or `RB + D-Pad Left`)* | **AetherMenu + Plus + Caos** | Vehicle/weapon spawner, outfits, teleport, weather, money, noclip, Mod Shop, and chaos events. |
| **`F5`** | **AetherWardrobe / AetherSwap** | Character & outfit editor, protagonist swap (Lucia/Jason), and automatic save backup. |
| **`F7`** | **First-Person Camera** | Toggle 1st-person view on foot or in vehicles. |
| **`F8`** | **AetherMP** | Experimental multiplayer features. |
| **`F9`** | **AetherFork Performance Overlay** | Shows real FPS, frame time graph, 1% / 0.1% lows, render/output resolution, and VRAM usage. |
| **`F10`** | **Live Engine Settings** | 7 tabs (**Graphics**, **Display**, **Controls**, **Key Bindings**, **Controller**, **DualSense**, **Advanced** — Shadows, Lighting, Water, Textures, World). |
| **`Insert`** | **VISE Runtime + Luau Mods** | **Bank Heist**, **Leonida Patrol**, **Flying Cars**, **Extended Shops**, **Garage Lens**, **Help Me**, and **FruitBridge Bars**. |
| **`H`** *(in Pause)* | **Homestead** | Buy, sell, and furnish **13 houses & 20 garages**. |
| **Car Radio** | **AetherRadio** | **Spotify** integration or local MP3 playback from `runtime/radio_music`. |

### 📦 Installation Guide (3 Steps)

1. **Clone or extract** to a local folder outside cloud-synced folders (e.g., `C:\Games\GTA6_AetherFork_Unified`):
   ```powershell
   git clone https://github.com/UrbanEdu19/AetherFork_Unified.git C:\Games\GTA6_AetherFork_Unified
   ```
2. **Download required SDKs & runtimes (first time):**
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\scripts\setup-sdks.ps1
   ```
3. **Launch `AetherFork.exe`:**
   - Open **Sistema & SDKs**, browse to your folder containing `game_scarlett_master.exe`.
   - On NVIDIA GPUs, click **Corrigir NVIDIA Shader Heap (2048 MiB)** once.
   - Pick a profile on **Início & Perfis** and click **▶ INICIAR JOGO**.

---

## ⚠️ Aviso Legal / Legal Notice
Este repositório **não contém nenhum arquivo, asset ou executável do jogo**. É necessário possuir os arquivos do jogo localmente.  
This repository **does not contain any game files, assets, or game executables**. You must own and provide the game files locally.
