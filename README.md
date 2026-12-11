# ⚡ GTA VI — AetherFork Unified

> **Fluidez real, zero pop-in e fim dos fechamentos (`0x887A0005`).**  
> Um launcher unificado com **Menu de Configuração Manual completo**, perfis prontos para **Series S** e **Series X (10 GB+ VRAM)** e proteções automáticas contra crashes.

---

## 🎯 Por que usar o AetherFork Unified?

- **🚀 Mais leve e fluido:** Motor de memória D3D12MA com baixa carga de CPU e zero engasgos desnecessários de cópia/leitura.
- **🛡️ Proteção Anti-Crash (`0x887A0005`):** Detecta automaticamente se o **Shader Heap da NVIDIA** está travado em `512 MiB` e corrige para `2048 MiB` com 1 clique.
- **🎨 Sem falhas de textura / pop-in:** Orçamento de streaming calibrado (`3200–3800 MB`) + cache de MIPs configurável.
- **🎛️ Controle Manual Total:** Chega de presets fechados — ajuste resolução, DLSS/FSR, Frame Generation, Reflex, VRAM, cache de MIPs e threads direto no menu e salve seus próprios perfis.
- **🩺 Diagnóstico Automático:** Se algo fechar, o analisador lê o log na hora e mostra o motivo exato e como resolver.

---

## 📦 Passo a Passo de Instalação

### 1. Pré-requisitos
- **Windows 10 ou 11 (64-bit)** com driver de GPU atualizado (RTX / RX com suporte a DXR + Mesh Shaders).
- **Arquivos originais do jogo** (`game_scarlett_master.exe` e pastas `.rpf` / `data`) já no seu PC.

### 2. Baixar o AetherFork Unified
Clone o repositório ou baixe o ZIP e extraia em uma pasta (ex.: `C:\Jogos\AetherFork_Unified`):
```powershell
git clone https://github.com/UrbanEdu19/AetherFork_Unified.git
```

### 3. Instalar as DLLs de Upscaling e DirectX 12 (1ª vez)
Abra o PowerShell na pasta do projeto e execute:
```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\setup-sdks.ps1
```
*(Isso baixa automaticamente as DLLs oficiais do **D3D12 Agility SDK**, **AMD FSR 3.1**, **Intel XeSS 3.0.2** e **NVIDIA DLSS** para `runtime\bin\`.)*

### 4. Abrir o Menu e Configurar
1. Dê duplo clique em **`AetherFork.cmd`**.
2. Pressione **`G`** e informe o caminho da pasta onde está o `game_scarlett_master.exe`.
3. *(Apenas GPUs NVIDIA, na 1ª vez)* Pressione **`7`** (**Corrigir NVIDIA Shader Heap para 2048 MiB**) e aceite a permissão de Administrador — **isso elimina a principal causa de fechamentos no meio do jogo.**
4. *(Recomendado na 1ª vez)* Pressione **`8`** (**Pre-compilar Pipelines**) para evitar travadinhas de shader durante o gameplay.

### 5. Escolher o Perfil e Jogar
No menu principal, pressione **`6`** para escolher um perfil pronto (ou ajuste tudo manualmente nos menus **`2`**, **`3`**, **`4`** e **`5`**):

| Perfil | Para quem é |
|---|---|
| `series_s_balanced_fg.json` | **Recomendado (Fluidez):** Series S + DLSS Balanced + FSR 3 FG 2x, sem artefatos de textura |
| `series_s_fps_boost.json` | **Mais FPS Base + Nitidez:** Escala `0.54`, Sharpening `0.5`, sem Motion Blur, `Descriptor Stripes = 1` |
| `series_s_quality_native.json` | **Máxima Nitidez:** Series S + DLSS Quality (sem Frame Generation) |
| `rtx3080_10gb_cidade_fluida.json` | **RTX 3080 10 GB (Cidade Fluida v0.5.5):** Series X + 1440p + DLSS Balanced (Preset M) + FSR FG 2x + Async Compute + Raw Mouse |
| `series_x_safe_10gb.json` | **Series X em 10 GB VRAM:** 1440p + DLSS Balanced + ajuste seguro de texturas para não travar |
| `hybrid_aether.json` | **Híbrido:** Leveza do Series S com streaming máximo (`3600 MB`) + cache de MIPs (`512 MB`) |

Depois é só apertar **`1`** para iniciar o jogo!

---

## 🎮 Atalhos Dentro do Jogo
- **`F9`** — Liga/desliga o painel de FPS, frametime e VRAM.
- **`F10`** — Abre o menu interno de ajustes em tempo real.
- **`F7`** — Alterna câmera em primeira pessoa.

---

## ⚠️ Aviso Legal
Este repositório **não contém nenhum arquivo, asset ou executável do jogo**. É necessário possuir os arquivos localmente para executar.
