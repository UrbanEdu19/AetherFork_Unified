# ⚡ GTA VI — AetherFork Unified

> **Plug & Play, Launcher `.exe` moderno, motor próprio otimizado para FPS real, DLSS 5 / Neural Rendering nativo estilo MFG, sombras solares ultra-definidas e pacote completo de mods in-game.**

---

## 🇧🇷 Português (Brasil)

### ✨ O que tem no AetherFork Unified?

- **🖥️ Launcher Gráfico (`AetherFork.exe`) + Modo Avançado (`AetherFork.cmd`):**
  - Perfis prontos em 1 clique (**RTX 3080 10 GB**, **Series S Fluido**, **Series X Safe**, **Híbrido** e **Laptop 6 GB VRAM**).
  - Ajuste completo de **Vídeo & Gráficos**, **Memória & Fluidez**, **Mods In-Game**, **Sistema & SDKs** e **Logs & Diagnóstico**.
  - Todas as alterações feitas dentro do jogo pelo menu **F10** são preservadas automaticamente, sem perder suas configurações nem seu save (`runtime\data\7952987A\storage`).
- **🚀 Motor Otimizado para FPS Real & Qualidade Máxima:**
  - Suporte a **DLSS**, **FSR 3.1** e **XeSS 2.0.2**, **Filtro Anisotrópico 16x**, **Sombras Solares Ultra**, **Reflexos Completos**, **Estabilizador de Quadros (Frame Pacing)**, **NVIDIA Reflex** e **Anti-EcoQoS (Windows 11)**.
  - **Neural Rendering (DLSS 5 / MFG) Nativo:** roda direto dentro do motor do jogo sem precisar abrir programas externos, com ajuste em tempo real de **Força (`20%` a `300%`)**, **Detalhe**, **Tom Local**, **Pele**, **Passadas (`1x` a `3x`)** e estilos **Natural**, **Padrão** e **Cinematográfico**.
  - **Desempenho real:** carregamento assíncrono de texturas, arenas de upload compartilhadas, `Cull-First` na GPU e proteção automática anti-crash (`0x887A0005`).
- **🎨 Identidade Visual Exclusiva AetherFork:**
  - Painel **F9** e Menu **F10** com logo própria **AetherFork**, tema azul/ciano/esmeralda e **100% em Português do Brasil**.

### 🎮 Funções dos Menus & Atalhos no Jogo

| Atalho | Menu / Recurso | O que ele faz |
|---|---|---|
| **`F4`** *(ou `RB + D-Pad Esq`)* | **AetherMenu + Plus + Caos** | Spawn de veículos, armas, roupas, dinheiro, teleporte, noclip, clima, Mod Shop e eventos dinâmicos. |
| **`F5`** | **AetherWardrobe / AetherSwap** | Editor de personagem, roupas e troca entre protagonistas (Lucia/Jason) com backup automático. |
| **`F7`** | **1ª Pessoa** | Alterna a câmera em primeira pessoa a pé ou em veículos. |
| **`F8`** | **AetherMP** | Recursos multiplayer experimentais. |
| **`F9`** | **Painel de Desempenho** | Mostra FPS reais, gráfico de frame time, 1% mín, 0.1% mín, resolução e uso de VRAM. |
| **`F10`** | **Menu de Configurações Ao Vivo** | 7 abas completas: **Gráficos**, **Tela**, **Controles**, **Teclas**, **Controle**, **DualSense** e **Avançado** (Sombras, Iluminação, Água, Texturas e Mundo). |
| **`Insert`** | **Runtime VISE + Mods Luau** | Ativa e gerencia **Assalto ao Banco**, **Patrulha de Leonida**, **Carros Voadores**, **Lojas Expandidas**, **Câmera de Garagem**, **Socorro Médico** e **Barras FruitBridge**. |
| **`H`** *(no Pause)* | **Homestead** | Compre, venda e mobilie **13 casas e 20 garagens** pelo mapa. |
| **`=`** | **AetherMandy** | Alterna o traje da personagem Mandy. |
| **Rádio do Carro** | **AetherRadio** | Rádio personalizada via **Spotify** ou MP3s locais em `runtime\radio_music`. |

### 📦 Passo a Passo para Instalar e Jogar

1. **Baixe e extraia o pacote** do AetherFork Unified em uma pasta local fora do OneDrive (exemplo: `C:\Jogos\AetherFork_Unified`).
2. **Baixe os SDKs necessários (apenas na 1ª vez):**
   Abra o PowerShell dentro da pasta do projeto e execute:
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\scripts\setup-sdks.ps1
   ```
3. **Abra o `AetherFork.exe`:**
   - Na aba **Sistema & SDKs**, clique em **Procurar Pasta...** e selecione a pasta do jogo onde está o `game_scarlett_master.exe`.
   - Se sua placa for NVIDIA, clique em **Corrigir NVIDIA Shader Heap (2048 MiB)** na primeira vez.
   - Na aba **Início & Perfis**, escolha o perfil ideal para o seu PC e clique em **▶ INICIAR JOGO**.

---

## 🇺🇸 English

### ✨ What's Inside AetherFork Unified?

- **🖥️ Modern GUI Launcher (`AetherFork.exe`) + Advanced CLI (`AetherFork.cmd`):**
  - 1-click ready-to-play profiles (**RTX 3080 10 GB**, **Series S Smooth**, **Series X Safe**, **Hybrid**, **Laptop 6 GB VRAM**).
  - Full control over **Video & Graphics**, **Memory & Smoothness**, **In-Game Mods**, **System & SDKs**, and **Logs & Diagnostics**.
  - All changes made inside the in-game **F10** menu are preserved automatically, keeping your settings and game save (`runtime\data\7952987A\storage`) safe.
- **🚀 Engine Tuned for Real FPS & Maximum Visual Quality:**
  - Supports **DLSS**, **FSR 3.1**, and **XeSS 2.0.2**, **16x Anisotropic Filtering**, **Ultra Sun Shadows**, **Full Reflections**, **Frame Pacing**, **NVIDIA Reflex**, and **Windows 11 Anti-EcoQoS**.
  - **Native DLSS 5 / Neural Rendering (MFG Style):** runs directly inside the engine without external software, with live sliders for **Strength (`20%` to `300%`)**, **Detail**, **Local Tone**, **Skin**, **Passes (`1x` to `3x`)**, and **Natural / Standard / Cinematic** styles.
  - **Real Performance:** asynchronous texture residency, shared upload arenas, GPU `Cull-First`, and automatic anti-crash protection (`0x887A0005`).

### 🎮 In-Game Menus & Hotkeys

| Hotkey | Menu / Feature | What it does |
|---|---|---|
| **`F4`** *(or `RB + D-Pad Left`)* | **AetherMenu + Plus + Caos** | Spawn vehicles, weapons, outfits, money, teleport, noclip, weather, Mod Shop, and chaos events. |
| **`F5`** | **AetherWardrobe / AetherSwap** | Character & outfit editor, protagonist swap (Lucia/Jason), and automatic save backup. |
| **`F7`** | **First-Person Camera** | Toggle 1st-person view on foot or inside vehicles. |
| **`F8`** | **AetherMP** | Experimental multiplayer features. |
| **`F9`** | **Performance Overlay** | Displays real FPS, frame time graph, 1% / 0.1% lows, resolution, and VRAM usage. |
| **`F10`** | **Live Settings Menu** | 7 tabs: **Graphics**, **Display**, **Controls**, **Key Bindings**, **Controller**, **DualSense**, and **Advanced** (Shadows, Lighting, Water, Textures, World). |
| **`Insert`** | **VISE Runtime + Luau Mods** | **Bank Heist**, **Leonida Patrol**, **Flying Cars**, **Extended Shops**, **Garage Lens**, **Help Me**, and **FruitBridge Bars**. |
| **`H`** *(in Pause)* | **Homestead** | Buy, sell, and furnish **13 houses & 20 garages**. |
| **`=`** | **AetherMandy** | Switch Mandy's outfit. |
| **Car Radio** | **AetherRadio** | Custom **Spotify** radio or local MP3 files in `runtime\radio_music`. |

### 📦 Step-by-Step Installation

1. **Download and extract** AetherFork Unified to a local directory outside cloud-synced folders (e.g., `C:\Games\GTA6_AetherFork_Unified`).
2. **Download required SDKs (first time only):**
   Open PowerShell inside the project folder and run:
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\scripts\setup-sdks.ps1
   ```
3. **Open `AetherFork.exe`:**
   - Go to **Sistema & SDKs**, click **Procurar Pasta...**, and select the folder containing `game_scarlett_master.exe`.
   - On NVIDIA GPUs, click **Corrigir NVIDIA Shader Heap (2048 MiB)** once.
   - Select your profile under **Início & Perfis** and click **▶ INICIAR JOGO**.

---

## ⚠️ Aviso Legal / Legal Notice
Este pacote **não contém arquivos, assets ou executáveis do jogo**. Você deve possuir os arquivos do jogo localmente.  
This package **does not contain any game files, assets, or executables**. You must provide your own local game files.
