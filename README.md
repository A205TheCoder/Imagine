# Imagine Studio

**Local, unlimited AI Image, Comic, and Manga generator** built with **Qt 6 C++20** and powered by [`stable-diffusion.cpp`](https://github.com/leejet/stable-diffusion.cpp) (`ggml-vulkan`), designed to run safely on **NVIDIA RTX 3050 Laptop GPUs (4 GB VRAM)** with zero cloud accounts, rate limits, or per-day generation caps.

---

## Key Features

- **Clean Start Screen & Three Studio Modes:**
  - **Image Project:** Standalone portraits, concept art, and scenes with aspect-ratio presets, unlimited batch counts (`1..999999`), and **Endless Generation Stream (`∞`)** until stopped.
  - **Comic Project:** Multi-panel Left-to-Right (LTR) Western comic pages (`GRID 1` asymmetric 4-panel, `2x2`, `1 Wide + 2`, `2x3`, `2-Panel Strip`, `1-Panel Splash`), draggable dialogue/shout/thought/caption bubbles + `Shift+Drag` tail pointers, unlimited pages, and **PNG / multi-page PDF** export.
  - **Manga Project:** Authentic Right-to-Left (RTL) panel ordering (`Manga Shonen Spread`, `Manga 4-Koma`, `Webtoon Vertical`, or mirrored `GRID 1`), SFX stamps, and CPU-side **G-Pen Ink + 45° Halftone Screentone** post-processing (`B&W Ink`).
- **Story Mode & Panel-by-Panel Mode:**
  - **Story Mode:** Enter one normal story prompt + optional style/mood tags and click **`GO`** — `StoryBeatPlanner` automatically expands it across all panels on the page and queues the entire page.
  - **Panel-by-Panel Mode:** Click any panel on the page canvas to write and generate individual scenes, camera shots, and dialogue bubbles.
- **Constant Character System (`Characters`):**
  - Starts completely empty (no pre-seeded sample characters).
  - Create custom characters with **Appearance DNA**, **Negative DNA**, **Locked Seed** (with optional per-panel pose variation), **1-Click Reference Portrait generation**, and visual reference conditioning via **IP-Adapter Plus (`sd-cli.exe -M dgl`)** or **Img2Img + Seed + DNA**.
- **RTX 3050 (4 GB VRAM) Hardware Safety Guards:**
  - Automatically detects the discrete NVIDIA Vulkan backend (e.g., `vulkan1`) instead of integrated graphics (`vulkan0`).
  - Launches `sd-server.exe` with `--max-vram 2.70`, `--max-ram 9.0`, `--offload-to-cpu`, `--flash-attn on`, and `256x256` VAE spatial tiling.
  - Auto-fits oversized dimensions into safe base generation + tiled hires passes.
  - Polls `nvidia-smi` live and automatically pauses queued batches if GPU temperature (`>= 83°C`) or free VRAM headroom (`< 400 MiB`) crosses safe limits.

---

## Project Structure

```text
Imagine/
├── CMakeLists.txt
├── CMakePresets.json              # Qt 6.12.1 MinGW + Ninja Release/Debug presets
├── .vscode/                       # VS Code CMake, IntelliSense, tasks & launch configs
├── src/
│   ├── main.cpp
│   ├── core/                      # PromptComposer, StoryBeatPlanner, CharacterManager,
│   │                              # GpuSafetyMonitor, MangaPostProcessor, PageCompositor, ProjectSerializer
│   ├── engine/                    # SdCppServerClient, GenerationQueue, ModelCatalog
│   └── ui/                        # StartPageWidget, MainWindow, PageCanvasWidget,
│                                  # CharacterVaultWidget, GalleryWidget, ModelManagerDialog, SafetySettingsDialog
├── tests/
│   └── ImagineTests.cpp           # Qt Test suite
├── runtime/sdcpp/                 # Place stable-diffusion.cpp Vulkan binaries here (ignored by git)
├── models/                        # Place AI weights here (ignored by git)
├── characters/                    # Saved Character Vault JSON & refs (ignored by git)
├── projects/                      # Saved .imagine.json comic/manga files (ignored by git)
└── outputs/                       # Generated PNGs, gallery index, exported PDFs (ignored by git)
```

---

## Installation & Build (Windows)

### 1. Prerequisites

- **Windows 10/11 (64-bit)**
- **Qt 6.12.1 (MinGW 64-bit)** installed at `C:/Qt/6.12.1/mingw_64` (along with Qt Tools `CMake_64`, `Ninja`, and `mingw1510_64`, or update paths in `CMakePresets.json`)
- **NVIDIA GPU Drivers** (for Vulkan GPU acceleration and `nvidia-smi` monitoring)
- **Git** (optional, for cloning)

### 2. Clone the Repository

```powershell
git clone https://github.com/<your-username>/Imagine.git C:\Imagine
cd C:\Imagine
```

### 3. Install the Local Inference Runtime (`stable-diffusion.cpp`)

Imagine Studio uses the prebuilt Windows Vulkan release of [`leejet/stable-diffusion.cpp`](https://github.com/leejet/stable-diffusion.cpp/releases) inside `runtime/sdcpp/` (no Python or CUDA Toolkit installation required):

```powershell
New-Item -ItemType Directory -Force -Path C:\Imagine\runtime\sdcpp | Out-Null
curl.exe -L -o C:\Imagine\runtime\sdcpp-win-vulkan.zip "https://github.com/leejet/stable-diffusion.cpp/releases/download/master-1203-da1c031/sd-master-da1c031-bin-win-vulkan-x64.zip"
Expand-Archive -Path C:\Imagine\runtime\sdcpp-win-vulkan.zip -DestinationPath C:\Imagine\runtime\sdcpp -Force
Remove-Item C:\Imagine\runtime\sdcpp-win-vulkan.zip -Force
```

*(You can also download any newer `sd-master-*-bin-win-vulkan-x64.zip` from the [stable-diffusion.cpp Releases page](https://github.com/leejet/stable-diffusion.cpp/releases) and extract `sd-server.exe`, `sd-cli.exe`, and the accompanying `.dll` files into `runtime/sdcpp/`.)*

### 4. Build & Run Tests

#### Option A: PowerShell CLI

```powershell
$env:PATH = "C:\Qt\6.12.1\mingw_64\bin;C:\Qt\Tools\mingw1510_64\bin;C:\Qt\Tools\Ninja;$env:PATH"
cd C:\Imagine
cmake --preset qt-mingw-release
cmake --build --preset qt-mingw-release
ctest --test-dir C:\Imagine\build --output-on-failure
```

`CMakeLists.txt` automatically runs `windeployqt` after building so `C:\Imagine\build\ImagineStudio.exe` can be launched directly from File Explorer or terminal:

```powershell
C:\Imagine\build\ImagineStudio.exe
```

#### Option B: VS Code

1. Open `C:\Imagine` in VS Code.
2. Press `Ctrl+Shift+P` → **Tasks: Run Task** → **Run ImagineStudio** (defined in `.vscode/tasks.json`).
3. To debug with `F5`, configure and build the `qt-mingw-debug` preset first so `build-debug/ImagineStudio.exe` exists.

---

## How to Install & Use Models

The `runtime/sdcpp/` engine is ready after installation, and you need **at least one diffusion model file** in `models/` before generating images.

### Method 1: 1-Click In-App Model Manager (Easiest)

1. Launch `ImagineStudio.exe` and click **Models Manager** (top right on the start screen or workspace).
2. Under **1-Click RTX 3050 (4 GB VRAM) Safe Downloads**, click **Download** on a checkpoint:

| Model Pack | Size | Target Folder | Recommended For |
| --- | --- | --- | --- |
| **DreamShaper 8 Pruned (FP16)** | ~2.13 GB | `models/checkpoints/` | Image & Western Comic (fastest & safest on 4 GB VRAM) |
| **Counterfeit V2.5 (FP16)** | ~2.13 GB | `models/checkpoints/` | Manga & Anime (sharp lineart, 4 GB safe) |
| **Comic-Diffusion V2** | ~2.13 GB | `models/checkpoints/` | Classic Western Comic Book Ink & Halftone |
| **Stable Diffusion v1.5 Pruned EMA** | ~4.27 GB | `models/checkpoints/` | General base model (runs with CPU offload on 4 GB) |
| **IP-Adapter Plus SD1.5** *(Optional)* | ~98 MB | `models/ipadapter/` | Constant Character visual face/outfit lock |
| **CLIP Vision ViT-H/14** *(Optional)* | ~2.53 GB | `models/clip_vision/` | Required visual encoder when using IP-Adapter Plus |

3. Wait for the download bar to complete—the model appears automatically in **Installed Local Models** and is selected immediately.

### Method 2: Import an Existing Model from Your PC

If you already have `.safetensors`, `.gguf`, `.ckpt`, `.sft`, `.pt`, `.pth`, or `.bin` weights on disk:

1. Click **Models Manager** → **Import Local Model (.safetensors / .gguf / .ckpt)...**
2. Select your model file and choose the destination category folder (`checkpoints`, `diffusion_models`, `ipadapter`, `clip_vision`, `loras`, `vae`, or `upscalers`).

Or copy files manually into the `models/` subfolders and click **Rescan**:

```text
models/
├── checkpoints/        # Full SD 1.5 / SDXL / SD-Turbo checkpoints (.safetensors, .ckpt, .gguf)
├── diffusion_models/   # Standalone diffusion / GGUF weights
├── ipadapter/          # IP-Adapter weights (e.g. ip-adapter-plus_sd15.safetensors)
├── clip_vision/        # CLIP Vision encoder (clip_vision_h.safetensors)
├── loras/              # Style or character LoRAs
├── vae/                # Optional standalone VAEs
├── upscalers/          # Optional ESRGAN upscaler models
└── controlnet/         # Optional ControlNet models
```

### Method 3: Manual Download via Terminal

```powershell
New-Item -ItemType Directory -Force C:\Imagine\models\checkpoints | Out-Null
curl.exe -L -o C:\Imagine\models\checkpoints\DreamShaper_8_pruned.safetensors `
  "https://huggingface.co/Lykon/DreamShaper/resolve/main/DreamShaper_8_pruned.safetensors"
```

---

## How to Use Imagine Studio

### 1. Start a Project
On launch, choose **New Image Project**, **New Comic Project**, or **New Manga Project** (or double-click a saved `.imagine.json` file under **Saved Comic & Manga Projects**).

### 2. Switch Active Model, Steps, Sampler, or Seed
Click **SETTINGS** (bottom-right) → **Model & Sampler** tab to select which downloaded checkpoint to use, adjust **Steps**, **CFG Scale**, **Sampler** (`euler_a`, `dpm++2m`, `euler`, `lcm`), **Scheduler**, **Seed** (`-1` for auto/character lock), **LoRA**, or an **Img2Img** init image.

### 3. Generate in Each Mode

- **Image Mode:**
  - Pick an aspect preset (`1:1`, `2:3`, `3:2`, `9:16`, `16:9`, `768x768`), set **Batch** to any count (`1` to `999999`), or toggle **`∞ Endless`** to stream continuously until you click **Stop**.
  - Enter your prompt in box 1 + optional lighting/mood in box 2, then click **`GO`**.
- **Comic & Manga Modes:**
  - Choose a style (e.g., `AMERICAN (1950)`, `SHONEN DYNAMIC INK (B&W)`) and page layout (`GRID 1`, `2x2`, `SHONEN SPREAD`, `MANGA 4-KOMA`, etc.).
  - **Story Mode:** Write one story prompt in box 1 + optional mood/setting in box 2, then click **`GO`** to populate and generate all panels on the page. *(Tip: separate beats with `;` or newlines if you want explicit panel-by-panel beats in Story Mode.)*
  - **Panel-by-Panel Mode:** Toggle **Panel-by-Panel**, click any numbered panel on the page, edit its scene prompt, and click **`GO`** (or **`Generate All`** to fill all empty panels).
  - **Speech Bubbles & SFX:** Keep **Bubbles** toggled on to add Speech, Shout, Thought, Caption, or SFX overlays. Drag bubbles directly inside a panel; hold **`Shift` + Drag** to reposition the speech tail.
  - **Manga B&W Ink & RTL:** In Manga projects, **RTL** orders panels right-to-left and **B&W Ink** converts generated panels into crisp monochrome ink + 45° halftone screentones.
  - **Export & Save:** Use **`SAVE`** (`.imagine.json`), **`PNG`** (composed page or image), or **`PDF`** (multi-page comic/manga issue).

### 4. Constant Characters (Same Character Across Panels)
1. Click **Characters** → **`+ New`**.
2. Fill in **Appearance DNA** (exact hair, eye color, outfit, accessories), optional **Negative DNA**, and **Seed Lock** (`Lock Seed` + `Vary Pose per Panel`).
3. *(Optional)* Click **Generate Reference Sheet** or **Upload Reference PNG...** to attach a portrait.
   - If **IP-Adapter Plus SD1.5** + **CLIP Vision ViT-H/14** are installed in `models/`, Imagine Studio runs native DGL IP-Adapter conditioning (`sd-cli.exe -M dgl`) to preserve the character's visual appearance.
   - Without IP-Adapter weights, it preserves consistency via **Prompt DNA injection + Locked Seed** (or Img2Img reference continuity when selected in `Visual Lock`).
4. Toggle your character chip above the prompt bar before clicking **`GO`**.

### 5. RTX 3050 Safety Controls
Click the **RTX 3050 Safe** pill in the top bar (or **SETTINGS** → **RTX 3050 Safety Guard**) to configure:
- **Profile:** `RTX 3050 Strict (4 GB Safe — Recommended)`, `RTX 3050 Balanced`, or `Custom`.
- **Vulkan Backend:** Auto-selects your discrete NVIDIA RTX 3050 device (`vulkan1`).
- **Memory Caps:** `--max-vram 2.70 GiB`, `--max-ram 9.0 GiB`, `--offload-to-cpu`, `--flash-attn on`, and `256x256` VAE spatial tiling.
- **Thermal & VRAM Guards:** Automatically pauses queued jobs if GPU temperature reaches `83°C` or free VRAM drops below `400 MiB`.
