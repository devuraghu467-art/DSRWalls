import { useEffect, useRef } from 'react';
import { Monitor, Pause, Play, Volume2, VolumeX } from 'lucide-react';
import { LiveWallpaperCanvas } from './LiveWallpaperCanvas';
import type { PlaybackSettings, WallpaperEntry } from '../utils/wallpaperRules';

interface DesktopStageProps {
  wallpaper: WallpaperEntry;
  settings: PlaybackSettings;
  effectiveFps: number;
  onTogglePause: () => void;
  onToggleMute: () => void;
  onDropFiles: (files: FileList) => void;
}

export function DesktopStage({
  wallpaper,
  settings,
  effectiveFps,
  onTogglePause,
  onToggleMute,
  onDropFiles,
}: DesktopStageProps) {
  const videoRef = useRef<HTMLVideoElement | null>(null);

  useEffect(() => {
    const vid = videoRef.current;
    if (!vid) return;
    vid.playbackRate = settings.playbackSpeed;
    vid.muted = settings.muted;
    if (settings.paused) {
      vid.pause();
    } else {
      vid.play().catch(() => {});
    }
  }, [
    wallpaper.id,
    wallpaper.videoUrl,
    settings.paused,
    settings.muted,
    settings.playbackSpeed,
  ]);

  const handleDragOver = (e: React.DragEvent) => {
    e.preventDefault();
  };

  const handleDrop = (e: React.DragEvent) => {
    e.preventDefault();
    if (e.dataTransfer.files && e.dataTransfer.files.length > 0) {
      onDropFiles(e.dataTransfer.files);
    }
  };

  return (
    <section
      aria-label="Live desktop wallpaper preview"
      onDragOver={handleDragOver}
      onDrop={handleDrop}
      className="overflow-hidden rounded-2xl border border-purple-200/15 bg-[#120C22]/80 backdrop-blur-xl shadow-2xl"
    >
      <div className="grid grid-cols-1 lg:grid-cols-[1.55fr_1fr]">
        {/* 16:9 Live Desktop Canvas */}
        <div className="relative aspect-video w-full overflow-hidden bg-[#090612]">
          {wallpaper.kind === 'mp4' && wallpaper.videoUrl ? (
            <video
              ref={videoRef}
              key={wallpaper.videoUrl}
              src={wallpaper.videoUrl}
              autoPlay={!settings.paused}
              loop
              muted={settings.muted}
              playsInline
              className="h-full w-full object-cover"
            />
          ) : wallpaper.kind === 'live' && wallpaper.liveSceneId ? (
            <LiveWallpaperCanvas
              sceneId={wallpaper.liveSceneId}
              fps={effectiveFps}
              paused={settings.paused}
              speed={settings.playbackSpeed}
              className="h-full w-full object-cover"
            />
          ) : (
            <img
              src={wallpaper.previewImage}
              alt={wallpaper.title}
              referrerPolicy="no-referrer"
              className={`h-full w-full object-cover transition-transform duration-700 ${
                settings.paused ? '' : 'animate-wallpaper-drift'
              }`}
            />
          )}

          {/* Measured contrast scrim for crisp foreground legibility */}
          <div className="pointer-events-none absolute inset-0 bg-gradient-to-t from-[#090612]/90 via-transparent to-[#090612]/30" />

          {/* Subtle Windows Desktop Taskbar Simulation */}
          <div className="pointer-events-none absolute inset-x-0 bottom-0 flex h-9 items-center justify-between border-t border-white/10 bg-[#090612]/70 px-4 backdrop-blur-md">
            <div className="flex items-center gap-2 text-xs text-purple-100/80">
              <Monitor className="h-3.5 w-3.5 text-purple-300" aria-hidden="true" />
              <span>Windows Desktop</span>
            </div>
            <div className="h-1 w-12 bg-purple-200/30" />
            <div className="text-xs font-mono tabular-nums text-purple-200/75">
              {effectiveFps} FPS · {settings.resolution}
            </div>
          </div>
        </div>

        {/* Side Control & Active Wallpaper Summary */}
        <div className="flex flex-col justify-between gap-5 border-t border-purple-200/10 p-6 lg:border-l lg:border-t-0">
          <div>
            <div className="text-xs font-medium uppercase tracking-wider text-purple-300/80">
              Active Wallpaper · {wallpaper.category}
            </div>
            <h2 className="mt-1.5 truncate font-display text-xl font-semibold text-purple-50">
              {wallpaper.title}
            </h2>
            <p className="mt-1 text-xs text-purple-200/70 font-mono tabular-nums">
              {wallpaper.resolutionLabel} · {effectiveFps} FPS ·{' '}
              {settings.continuousAlwaysOn ? 'Always-On' : 'Pause on Focus'}
            </p>

            <div className="mt-5 space-y-2.5 border-t border-purple-200/10 pt-4 text-xs text-purple-200/75">
              <div className="flex items-center justify-between">
                <span>Playback Engine</span>
                <span className="font-mono text-purple-100">Zero-Copy GPU</span>
              </div>
              <div className="flex items-center justify-between">
                <span>Background SSD Writes</span>
                <span className="font-mono text-emerald-400">0 / min</span>
              </div>
              <div className="flex items-center justify-between">
                <span>MP4 Drag &amp; Drop</span>
                <span className="text-purple-100">Drop onto preview</span>
              </div>
            </div>
          </div>

          <div className="flex flex-wrap items-center gap-2.5">
            <button
              type="button"
              onClick={onTogglePause}
              aria-label={settings.paused ? 'Resume playback' : 'Pause playback'}
              className="inline-flex flex-1 items-center justify-center gap-2 rounded-xl border border-purple-200/15 bg-purple-950/60 px-4 py-2 text-xs font-medium text-purple-50 transition-colors hover:bg-purple-900/70 whitespace-nowrap"
            >
              {settings.paused ? (
                <>
                  <Play className="h-3.5 w-3.5" aria-hidden="true" />
                  <span>Resume</span>
                </>
              ) : (
                <>
                  <Pause className="h-3.5 w-3.5" aria-hidden="true" />
                  <span>Pause</span>
                </>
              )}
            </button>

            <button
              type="button"
              onClick={onToggleMute}
              aria-label={settings.muted ? 'Unmute audio' : 'Mute audio'}
              className="inline-flex flex-1 items-center justify-center gap-2 rounded-xl border border-purple-200/15 bg-purple-950/60 px-4 py-2 text-xs font-medium text-purple-50 transition-colors hover:bg-purple-900/70 whitespace-nowrap"
            >
              {settings.muted ? (
                <>
                  <VolumeX className="h-3.5 w-3.5" aria-hidden="true" />
                  <span>Muted</span>
                </>
              ) : (
                <>
                  <Volume2 className="h-3.5 w-3.5" aria-hidden="true" />
                  <span>Audio On</span>
                </>
              )}
            </button>
          </div>
        </div>
      </div>
    </section>
  );
}
