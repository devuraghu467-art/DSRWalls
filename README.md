# DSRWall — Ultra-Lean Live MP4 Wallpaper

**Single-app native Windows 10/11 live `.mp4` wallpaper engine (`DSRWall.exe`) paired with an interactive Liquid Glass Studio preview featuring 36 built-in wallpapers.**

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

- **Single Portable App Under 10 MB (`DSRWall.exe`):**
  - Compiled with static runtime (`/MT`) and size optimization (`/O1 /Os /GL /LTCG`) into **one standalone `DSRWall.exe`** (~1.5 MB uncompressed, strictly under 10 MB download) with embedded HLSL shaders and zero external DLLs or daemon processes.
  - When you close the Studio window (`X`), **DSRWall** completely unloads the UI, ImGui, and UI GPU surfaces and trims its working set, staying in the system tray at **under 20 MB RAM** while playing continuously. Double-click the tray icon anytime to reopen the UI.
- **Stop Wallpaper When Game Is Running:**
  - One-click **Stop on Game** button in the top bar (and tray menu) automatically stops video decoding and rendering whenever an exclusive or borderless fullscreen game runs, and resumes smoothly when you exit the game.
- **36 Built-In Wallpapers (Zero Steady Zoom-Only Clones):**
  - **3 Signature Base Wallpapers:** `Obsidian Waves`, `Alpine Twilight`, `Orchid Glass Prisms`.
  - **33 Exotic Real-Time Animated Scenes:** Spanning **Nature** (6), **Anime** (6), **Samurai** (5), **Aesthetic** (6), **Cyberpunk** (5), and **Cosmic** (5) themes, plus drag-and-drop for any local `.mp4` file.
- **Extreme Low Heat, Battery & SSD Hygiene:**
  - Fixed-function GPU hardware video decoding (`IMFDXGIDeviceManager` / `D3D11VA`), high-resolution waitable timer pacing (zero CPU spin loops), Eco Cool 30 FPS / Bilinear default profile, and zero background disk thumbnail caching or frame-1 BMP dumps.
- **Continuous Always-On Playback:** Runs continuously across desktop workspaces without pausing when regular windows open or maximize.

---

## How to Get & Run `DSRWall.exe` on Windows 10 / 11

This interactive web preview runs in a **Linux** cloud environment, which cannot compile Windows DirectX 11 / Media Foundation `.exe` binaries. Build and download the single **`DSRWall.exe`** in one of two ways:

### Option 1: Automatic Download via GitHub Actions (Recommended, Zero Local Setup)
1. Push or sync this repository to GitHub.
2. Open the **Actions** tab and run **Build DSRWall Windows x64 (.exe)** (defined in `.github/workflows/build-windows.yml`).
3. Download the **`DSRWall-Windows-x64`** artifact and extract **`DSRWall.exe`**.

### Option 2: Compile Locally on Windows 10 / 11
**Requirements:** Windows 10/11 x64, Visual Studio 2022 Build Tools (**Desktop development with C++** + Windows 10/11 SDK), and CMake 3.20+.

```bat
cd DSRWall
build.bat
```

This builds a single standalone executable at `DSRWall\dist\DSRWall.exe`. Double-click `DSRWall.exe` to open the Studio UI, or apply any `.mp4` directly from PowerShell/CMD:

```bat
DSRWall.exe --set "C:\Wallpapers\my_wallpaper.mp4" --fps 30 --profile boost
```

---

## Running the Interactive Preview Studio Locally

```bash
npm install
npm run dev
```

Open `http://localhost:3000` in your browser.
