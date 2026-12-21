# DSRWall — Ultra-Lean Live MP4 Wallpaper

**Native Windows 10/11 live `.mp4` wallpaper engine (`DSRWallDaemon.exe` + `DSRWallStudio.exe`) paired with an interactive Liquid Glass Studio preview featuring 36 built-in wallpapers.**

Designed for **strictly under 20 MB background RAM**, **zero background SSD writes**, **extreme low heating**, **minimal laptop battery drain**, and **continuous Always-On playback**.

---

## Screenshots

### Live Wallpaper Library & Interactive Stage (36 Wallpapers)
![DSRWall Wallpaper Library](docs/screenshots/desktop-library.png)

### Real-Time Animated Samurai Theme (`Ronin Blood Moon`)
![DSRWall Samurai Live Preview](docs/screenshots/samurai-live.png)

### Real-Time Animated Anime Theme (`Shinkansen Neon Dusk`)
![DSRWall Anime Live Preview](docs/screenshots/anime-live.png)

### Playback, Eco Cooling & Zero SSD Hygiene Controls
![DSRWall Playback and Cooling Controls](docs/screenshots/playback-cooling.png)

---

## Key Features

- **36 Built-In Wallpapers (Zero Steady Zoom-Only Clones):**
  - **3 Signature Base Wallpapers:** `Obsidian Waves`, `Alpine Twilight`, `Orchid Glass Prisms`.
  - **33 Exotic Real-Time Animated Scenes:** Spanning **Nature** (6), **Anime** (6), **Samurai** (5), **Aesthetic** (6), **Cyberpunk** (5), and **Cosmic** (5) themes, plus drag-and-drop for any local `.mp4` file.
- **Strictly Under 20 MB Background RAM (`DSRWallDaemon.exe`):**
  - Two-process isolation: the UI (`DSRWallStudio.exe`) completely exits on close (`0 MB` resident), leaving only the zero-copy `D3D11VA` playback daemon running.
- **Extreme Low Heat, Battery & SSD Hygiene:**
  - Fixed-function GPU hardware video decoding (`IMFDXGIDeviceManager`), high-resolution waitable timer pacing (zero CPU spin loops), Eco Cool 30 FPS / Bilinear default profile, and zero background disk thumbnail caching or frame-1 BMP dumps.
- **Continuous Always-On Playback:** Runs continuously across desktop workspaces without pausing when windows open or maximize.

---

## Why There Is No Pre-Built `.exe` Inside the Web Sandbox & How to Get It

This interactive web preview runs in a **Linux** cloud environment, which does not include Microsoft Visual Studio (`MSVC`) or the Windows 10/11 DirectX / Media Foundation SDK required to compile `DSRWallDaemon.exe` and `DSRWallStudio.exe`.

You have **two ways** to generate and download the native Windows `.exe` binaries:

### Option 1: Automatic Download via GitHub Actions (Recommended, Zero Local Setup)
1. Push or sync this repository to GitHub.
2. Open the **Actions** tab and select **Build DSRWall Windows x64 (.exe)** (defined in `.github/workflows/build-windows.yml`).
3. Download the **`DSRWall-Windows-x64`** artifact zip containing:
   - `DSRWallDaemon.exe`
   - `DSRWallStudio.exe`
   - `shaders/wallpaper_vs.hlsl`
   - `shaders/wallpaper_ps.hlsl`

### Option 2: Compile Locally on Windows 10 / 11
**Requirements:** Windows 10/11 x64, Visual Studio 2022 Build Tools (**Desktop development with C++** + Windows 10/11 SDK), and CMake 3.20+.

```bat
cd DSRWall
build.bat
```

Built executables are output into `DSRWall\dist\`. Launch any `.mp4` wallpaper from PowerShell/CMD or via the studio UI:

```bat
DSRWallDaemon.exe --set "C:\Wallpapers\my_wallpaper.mp4" --fps 30 --profile boost
```

---

## Running the Interactive Preview Studio Locally

```bash
npm install
npm run dev
```

Open `http://localhost:3000` in your browser.
