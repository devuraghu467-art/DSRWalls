import { useState } from 'react';
import { Check, Copy, Download, Terminal } from 'lucide-react';
import {
  buildDaemonConfigJson,
  type PlaybackSettings,
  type WallpaperEntry,
} from '../utils/wallpaperRules';

interface WindowsBuildPanelProps {
  activeWallpaper: WallpaperEntry | undefined;
  settings: PlaybackSettings;
}

export function WindowsBuildPanel({
  activeWallpaper,
  settings,
}: WindowsBuildPanelProps) {
  const [copiedCmd, setCopiedCmd] = useState(false);

  const cliCommand = `DSRWall.exe --set "${
    activeWallpaper?.kind === 'mp4'
      ? `${activeWallpaper.title}.mp4`
      : 'C:\\Wallpapers\\my_wallpaper.mp4'
  }" --fps ${settings.ecoCoolMode ? Math.min(settings.targetFps, 30) : settings.targetFps}${
    settings.ecoCoolMode ? ' --profile boost' : ''
  }`;

  const handleCopy = () => {
    navigator.clipboard?.writeText(`build.bat\n${cliCommand}`).catch(() => {});
    setCopiedCmd(true);
    setTimeout(() => setCopiedCmd(false), 1800);
  };

  const handleDownloadConfig = () => {
    const jsonText = buildDaemonConfigJson(activeWallpaper, settings);
    const blob = new Blob([jsonText], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = 'config.json';
    document.body.appendChild(a);
    a.click();
    a.remove();
    URL.revokeObjectURL(url);
  };

  return (
    <div className="grid grid-cols-1 gap-6 lg:grid-cols-2 items-stretch">
      <div className="rounded-2xl border border-purple-200/15 bg-[#150F29]/70 p-6 backdrop-blur-xl">
        <div className="flex items-center gap-2.5">
          <Terminal className="h-4 w-4 text-purple-300" aria-hidden="true" />
          <h3 className="font-display text-base font-semibold text-purple-50">
            Native Windows 10 / 11 Build
          </h3>
        </div>
        <p className="mt-2 text-sm text-purple-200/75 leading-relaxed">
          The native C++20 / DirectX 11 source code lives in{' '}
          <span className="font-mono text-purple-100">DSRWall/</span> and
          compiles with static CRT and size optimization into a{' '}
          <span className="font-mono text-purple-100">
            single ~1.5 MB DSRWall.exe
          </span>{' '}
          (strictly under 10 MB, with embedded shaders, Stop-on-Game detection,
          and zero daemon process). Because this cloud preview runs on Linux,
          compile it on Windows—either via GitHub Actions (
          <span className="font-mono text-purple-100">
            .github/workflows/build-windows.yml
          </span>
          ) to download{' '}
          <span className="font-mono text-purple-100">DSRWall.exe</span>, or
          locally with Visual Studio Build Tools and CMake.
        </p>

        <div className="mt-4 rounded-xl border border-purple-200/10 bg-[#090612]/90 p-4 font-mono text-xs text-purple-100/90 space-y-2 overflow-x-auto">
          <div>cd DSRWall</div>
          <div>build.bat</div>
          <div className="text-purple-300">{cliCommand}</div>
        </div>

        <div className="mt-4 flex flex-wrap items-center gap-3">
          <button
            type="button"
            onClick={handleCopy}
            className="inline-flex items-center gap-2 rounded-xl border border-purple-200/15 bg-purple-950/60 px-4 py-2 text-xs font-medium text-purple-50 transition-colors hover:bg-purple-900/70"
          >
            {copiedCmd ? (
              <>
                <Check className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
                <span>Copied Commands</span>
              </>
            ) : (
              <>
                <Copy className="h-3.5 w-3.5" aria-hidden="true" />
                <span>Copy Build &amp; CLI</span>
              </>
            )}
          </button>

          <button
            type="button"
            onClick={handleDownloadConfig}
            className="inline-flex items-center gap-2 rounded-xl bg-purple-600 px-4 py-2 text-xs font-medium text-white transition-colors hover:bg-purple-500"
          >
            <Download className="h-3.5 w-3.5" aria-hidden="true" />
            <span>Export config.json</span>
          </button>
        </div>
      </div>

      <div className="rounded-2xl border border-purple-200/15 bg-[#150F29]/70 p-6 backdrop-blur-xl">
        <h3 className="font-display text-base font-semibold text-purple-50">
          Why It Stays Under 20 MB &amp; Ice-Cool
        </h3>
        <ul className="mt-4 space-y-3 text-sm text-purple-200/80">
          <li className="border-b border-purple-200/10 pb-2.5">
            <span className="font-medium text-purple-50">
              Zero-Copy D3D11VA Video Pipeline:
            </span>{' '}
            NV12 frames decode directly on GPU silicon and render via HLSL
            without copying pixels into system RAM.
          </li>
          <li className="border-b border-purple-200/10 pb-2.5">
            <span className="font-medium text-purple-50">
              Single App &amp; Zero-Resident UI:
            </span>{' '}
            Closing{' '}
            <span className="font-mono text-xs text-purple-100">
              DSRWall.exe
            </span>{' '}
            unloads all UI and ImGui surfaces and keeps playing cleanly in the
            system tray under 20 MB RAM.
          </li>
          <li className="border-b border-purple-200/10 pb-2.5">
            <span className="font-medium text-purple-50">
              Zero SSD Churn:
            </span>{' '}
            No disk thumbnail caching or frame-1 BMP dumps during playback;
            only sequential hardware-buffered reads of your `.mp4`.
          </li>
          <li>
            <span className="font-medium text-purple-50">
              Waitable Timer Pacing:
            </span>{' '}
            Synchronizes cleanly to VBlank with zero CPU busy-wait loops for
            minimal laptop battery draw and heat.
          </li>
        </ul>
      </div>
    </div>
  );
}
