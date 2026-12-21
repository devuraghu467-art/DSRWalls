import { useEffect, useRef } from 'react';
import { Gamepad2, Monitor, Pause, Play, Volume2, VolumeX } from 'lucide-react';
import { LiveWallpaperCanvas } from './LiveWallpaperCanvas';
import {
  isWallpaperStopped,
  type PlaybackSettings,
  type WallpaperEntry,
} from '../utils/wallpaperRules';

interface DesktopStageProps {
  wallpaper: WallpaperEntry;
  settings: PlaybackSettings;
  effectiveFps: number;
  gameRunningPreview: boolean;
  onToggleGamePreview: () => void;
  onTogglePause: () => void;
  onToggleMute: () => void;
  onDropFiles: (files: FileList) => void;
}

export function DesktopStage({
  wallpaper,
  settings,
  effectiveFps,
  gameRunningPreview,
  onToggleGamePreview,
  onTogglePause,
  onToggleMute,
  onDropFiles,
}: DesktopStageProps) {
  const videoRef = useRef<HTMLVideoElement | null>(null);
  const stoppedForGame = settings.pauseWhileGaming && gameRunningPreview;
  const effectivePaused = isWallpaperStopped(settings, gameRunningPreview);

  useEffect(() => {
    const vid = videoRef.current;
    if (!vid) return;
    vid.playbackRate = settings.playbackSpeed;
    vid.muted = settings.muted;
    if (effectivePaused) {
      vid.pause();
    } else {
      vid.play().catch(() => {});
    }
  }, [
    wallpaper.id,
    wallpaper.videoUrl,
    effectivePaused,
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
              autoPlay={!effectivePaused}
              loop
              muted={settings.muted}
              playsInline
              className="h-full w-full object-cover"
            />
          ) : wallpaper.kind === 'live' && wallpaper.liveSceneId ? (
            <LiveWallpaperCanvas
              sceneId={wallpaper.liveSceneId}
              fps={effectiveFps}
              paused={effectivePaused}
              speed={settings.playbackSpeed}
              className="h-full w-full object-cover"
            />
          ) : (
            <img
              src={wallpaper.previewImage}
              alt={wallpaper.title}
              referrerPolicy="no-referrer"
              className={`h-full w-full object-cover transition-transform duration-700 ${
                effectivePaused ? '' : 'animate-wallpaper-drift'
              }`}
            />
          )}

          {/* Measured contrast scrim for crisp foreground legibility */}
          <div className="pointer-events-none absolute inset-0 bg-gradient-to-t from-[#090612]/90 via-transparent to-[#090612]/30" />

          {/* Subtle Windows Desktop Taskbar Simulation */}
          <div className="pointer-events-none absolute inset-x-0 bottom-0 flex h-9 items-center justify-between border-t border-white/10 bg-[#090612]/70 px-4 backdrop-blur-md">
            <div className="flex items-center gap-2 text-xs text-purple-100/80">
              <Monitor className="h-3.5 w-3.5 text-purple-300" aria-hidden="true" />
              <span>
                {stoppedForGame ? 'Stopped (Game Running)' : 'Windows Desktop'}
              </span>
            </div>
            <div className="h-1 w-12 bg-purple-200/30" />
            <div className="text-xs font-mono tabular-nums text-purple-200/75">
              {stoppedForGame ? '0 FPS · Idle' : `${effectiveFps} FPS · ${settings.resolution}`}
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
              {wallpaper.resolutionLabel} · {stoppedForGame ? 'Stopped for Game' : `${effectiveFps} FPS`} ·{' '}
              {settings.continuousAlwaysOn ? 'Always-On' : 'Pause on Focus'}
            </p>

            <div className="mt-5 space-y-2.5 border-t border-purple-200/10 pt-4 text-xs text-purple-200/75">
              <div className="flex items-center justify-between">
                <span>Playback Engine</span>
                <span className="font-mono text-purple-100">
                  {stoppedForGame ? 'Stopped (Game Active)' : 'Zero-Copy GPU'}
                </span>
              </div>
              <div className="flex items-center justify-between">
                <span>Background SSD Writes</span>
                <span className="font-mono text-emerald-400">0 / min</span>
              </div>
              <div className="flex items-center justify-between gap-2">
                <span>Stop on Game</span>
                {settings.pauseWhileGaming ? (
                  <button
                    type="button"
                    onClick={onToggleGamePreview}
                    className={`inline-flex items-center gap-1.5 rounded-lg border px-2 py-0.5 text-[11px] font-medium transition-colors ${
                      gameRunningPreview
                        ? 'border-amber-400/50 bg-amber-500/20 text-amber-200'
                        : 'border-purple-300/25 bg-purple-950/60 text-purple-100 hover:bg-purple-900/70'
                    }`}
                  >
                    <Gamepad2 className="h-3 w-3" aria-hidden="true" />
                    <span>{gameRunningPreview ? 'Exit Game Sim' : 'Simulate Game'}</span>
                  </button>
                ) : (
                  <span className="text-purple-200/60">Off</span>
                )}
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
