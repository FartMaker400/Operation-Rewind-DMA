# R6Offline-DMA

External 2-PC DMA overlay & hardware targeting tool for **Operation REWIND — Shadow Legacy (Y5S3) (rwnd.gg)**  Read-only DMA by default (DX11 ImGui + MAKCU), with optional rage/memory features behind a master safety toggle that auto-restore on exit.
If you wanna be a sick cunt and rage it up turn on mem writes silent aim no spread no recoil and go run and gun with an LMG 

## Features

**Visuals (Read-Only DMA)**
- 2D Boxes (Full / Corner + optional fill), Skeleton, Head Circle
- Operator & Player Names, Health Bar, Distance, Snaplines, Look Direction
- Out-of-View Arrows, 2D Radar, Crosshair, Watermark, Rainbow & RGBA Color Pickers
- Team Filter, Hide Eliminated, HDMI Fuser Mode (`F2`), VSync

**Targeting & Hardware Input**
- **MAKCU Hardware (Default):** Zero memory writes, V4 (`4M` baud) / V3 (`115200` baud) auto-detect (`CH343`), hardware button polling, smoothing & sens scale
- **Memory Modes:** Direct Angle & Silent Angle *(requires Memory Writes toggle)*
- **Options:** Head / Neck / Chest / Pelvis / Nearest Bone, FOV Circle, selectable hold keys (`RMB`, `M4`, `M5`, `LShift`, `LAlt`, `LMB`)
- **Hardware Auto-Fire:** Read-only DMA box check + MAKCU left-click with configurable delay

**Memory Utilities *(Master Toggle — Off by Default, Auto-Restores on Exit)***
- Entity Glow (Bright / Dull), Caveira Markers, Spectator Camera, Run & Gun
- Zero Recoil, Zero Spread, Speed Modifier, Extended Melee Range
- Player & Viewmodel FOV Changer, Unlock All

## Hotkeys
- `INSERT` — Menu | `F2` — HDMI Fuser Mode | `END` — Clean Exit

## Required Files

**Runtime (place next to `R6Offline-DMA.exe` in `Bin/`):**
- `vmm.dll`, `leechcore.dll`, `FTD3XX.dll` *(Required — matching **x64** files from [MemProcFS](https://github.com/ufrisk/MemProcFS/releases))*
- `info.db` *(Recommended — MemProcFS metadata db)*
- `DejaVuSans.ttf` *(Optional — falls back to Windows Segoe UI)*

**Build From Source (Visual Studio 2022, `Release | x64`, C++20):**
- `Source/DMALibrary/libs/`: `vmm.lib`, `vmmdll.h`, `leechcore.lib`, `leechcore.h` *(from MemProcFS SDK)*
- `Source/lib/`: `DMALibrary.lib` *(compile `DMALibrary` project first if missing)*
- Windows SDK libs (`d3d11.lib`, `dxgi.lib`, `dwmapi.lib`, `setupapi.lib`, `winmm.lib`) are linked automatically.

## Quick Start
1. Open `R6Offline-DMA.sln` in Visual Studio 2022 and build **Release | x64** (`DMALibrary` → `R6Offline-DMA`).
2. Drop `vmm.dll`, `leechcore.dll`, and `FTD3XX.dll` next to `R6Offline-DMA.exe`.
3. Plug in your FPGA DMA card (and optional MAKCU) on the 2nd PC, launch Shadow Legacy on the target PC, and run `R6Offline-DMA.exe` as Admin.

## Credits
[MemProcFS](https://github.com/ufrisk/MemProcFS) • [DMALibrary](https://github.com/Metick/DMALibrary) • [Dear ImGui](https://github.com/ocornut/imgui)
