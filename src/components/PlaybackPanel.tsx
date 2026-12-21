import { BatteryCharging, Flame, Gamepad2, HardDrive, Repeat } from 'lucide-react';
import {
  computeEffectivePower,
  type PlaybackSettings,
  type ResolutionPreset,
} from '../utils/wallpaperRules';

interface PlaybackPanelProps {
  settings: PlaybackSettings;
  onChange: (next: PlaybackSettings) => void;
}

const FPS_OPTIONS = [24, 30, 60, 120] as const;
const RESOLUTION_OPTIONS: ResolutionPreset[] = [
  'Native',
  '4K',
  '1440p',
  '1080p',
  '720p',
];

export function PlaybackPanel({ settings, onChange }: PlaybackPanelProps) {
  const est = computeEffectivePower(settings);

  const toggle = (key: keyof PlaybackSettings) => {
    onChange({ ...settings, [key]: !settings[key] });
  };

  return (
    <div className="space-y-6">
      {/* 4-column summary strip (full-width row, clean tabular numerals, no pill clutter) */}
      <div className="grid grid-cols-2 gap-4 lg:grid-cols-4">
        <div className="rounded-2xl border border-purple-200/15 bg-[#150F29]/70 p-4 backdrop-blur-xl">
          <div className="text-xs text-purple-200/65">Background Footprint</div>
          <div className="mt-1 font-display text-2xl font-semibold text-purple-50 tabular-nums">
            {est.estimatedRamMB} MB
          </div>
          <div className="mt-1 text-xs text-emerald-400">Under 20 MB limit</div>
        </div>

        <div className="rounded-2xl border border-purple-200/15 bg-[#150F29]/70 p-4 backdrop-blur-xl">
          <div className="text-xs text-purple-200/65">Thermal Load</div>
          <div className="mt-1 font-display text-2xl font-semibold text-purple-50">
            {est.thermalProfile}
          </div>
          <div className="mt-1 text-xs text-purple-200/70 tabular-nums">
            {est.effectiveFps} FPS hardware decode
          </div>
        </div>

        <div className="rounded-2xl border border-purple-200/15 bg-[#150F29]/70 p-4 backdrop-blur-xl">
          <div className="text-xs text-purple-200/65">Battery Impact</div>
          <div className="mt-1 font-display text-2xl font-semibold text-purple-50">
            {est.batteryImpact}
          </div>
          <div className="mt-1 text-xs text-purple-200/70">
            Zero busy-wait timer
          </div>
        </div>

        <div className="rounded-2xl border border-purple-200/15 bg-[#150F29]/70 p-4 backdrop-blur-xl">
          <div className="text-xs text-purple-200/65">SSD Write Activity</div>
          <div className="mt-1 font-display text-2xl font-semibold text-purple-50 tabular-nums">
            {est.ssdWritesPerMin} / min
          </div>
          <div className="mt-1 text-xs text-emerald-400">
            Zero background disk churn
          </div>
        </div>
      </div>

      {/* 2-column balanced settings grid */}
      <div className="grid grid-cols-1 gap-6 lg:grid-cols-2 items-stretch">
        {/* Column 1: Playback & Resolution */}
        <div className="flex flex-col justify-between rounded-2xl border border-purple-200/15 bg-[#150F29]/70 p-6 backdrop-blur-xl">
          <div className="space-y-5">
            <div className="flex items-center gap-2.5">
              <Repeat className="h-4 w-4 text-purple-300" aria-hidden="true" />
              <h3 className="font-display text-base font-semibold text-purple-50">
                Continuous Playback & Resolution
              </h3>
            </div>

            <label className="flex cursor-pointer items-center justify-between gap-4 border-b border-purple-200/10 pb-4">
              <div>
                <div className="text-sm font-medium text-purple-50">
                  Continuous Always-On Playback
                </div>
                <div className="text-xs text-purple-200/65">
                  Plays non-stop without pausing when apps open or maximize
                </div>
              </div>
              <input
                type="checkbox"
                checked={settings.continuousAlwaysOn}
                onChange={() => toggle('continuousAlwaysOn')}
                className="h-4 w-4 accent-purple-500"
              />
            </label>

            <div>
              <div className="mb-2 text-sm font-medium text-purple-50">
                FPS Cap
              </div>
              <div className="grid grid-cols-4 gap-2">
                {FPS_OPTIONS.map((fps) => {
                  const active = settings.targetFps === fps;
                  return (
                    <button
                      key={fps}
                      type="button"
                      onClick={() => onChange({ ...settings, targetFps: fps })}
                      className={`rounded-xl border px-3 py-2 text-xs font-medium tabular-nums transition-colors whitespace-nowrap ${
                        active
                          ? 'border-purple-400/60 bg-purple-600 text-white'
                          : 'border-purple-200/15 bg-purple-950/40 text-purple-200/80 hover:bg-purple-900/50'
                      }`}
                    >
                      {fps} FPS
                    </button>
                  );
                })}
              </div>
            </div>

            <div>
              <div className="mb-2 text-sm font-medium text-purple-50">
                Output Resolution
              </div>
              <div className="grid grid-cols-5 gap-2">
                {RESOLUTION_OPTIONS.map((res) => {
                  const active = settings.resolution === res;
                  return (
                    <button
                      key={res}
                      type="button"
                      onClick={() => onChange({ ...settings, resolution: res })}
                      className={`rounded-xl border px-2 py-2 text-xs font-medium transition-colors whitespace-nowrap ${
                        active
                          ? 'border-purple-400/60 bg-purple-600 text-white'
                          : 'border-purple-200/15 bg-purple-950/40 text-purple-200/80 hover:bg-purple-900/50'
                      }`}
                    >
                      {res}
                    </button>
                  );
                })}
              </div>
            </div>

            <div>
              <div className="mb-1.5 flex items-center justify-between text-sm">
                <span className="font-medium text-purple-50">
                  Playback Speed
                </span>
                <span className="font-mono text-xs text-purple-200 tabular-nums">
                  {settings.playbackSpeed.toFixed(2)}x
                </span>
              </div>
              <input
                type="range"
                min={0.5}
                max={1.5}
                step={0.05}
                value={settings.playbackSpeed}
                onChange={(e) =>
                  onChange({
                    ...settings,
                    playbackSpeed: parseFloat(e.target.value),
                  })
                }
                className="w-full accent-purple-500"
              />
            </div>
          </div>
        </div>

        {/* Column 2: Cooling, Battery & SSD */}
        <div className="flex flex-col justify-between rounded-2xl border border-purple-200/15 bg-[#150F29]/70 p-6 backdrop-blur-xl">
          <div className="space-y-5">
            <div className="flex items-center gap-2.5">
              <Flame className="h-4 w-4 text-purple-300" aria-hidden="true" />
              <h3 className="font-display text-base font-semibold text-purple-50">
                Low Heating, Battery & SSD Hygiene
              </h3>
            </div>

            <label className="flex cursor-pointer items-center justify-between gap-4 border-b border-purple-200/10 pb-4">
              <div>
                <div className="text-sm font-medium text-purple-50">
                  Eco Cool Mode (Extreme Low Heat)
                </div>
                <div className="text-xs text-purple-200/65">
                  Uses fixed-function D3D11VA hardware decode + Bilinear shader capped at 30 FPS
                </div>
              </div>
              <input
                type="checkbox"
                checked={settings.ecoCoolMode}
                onChange={() => toggle('ecoCoolMode')}
                className="h-4 w-4 accent-purple-500"
              />
            </label>

            <label className="flex cursor-pointer items-center justify-between gap-4 border-b border-purple-200/10 pb-4">
              <div className="flex items-start gap-2.5">
                <BatteryCharging
                  className="mt-0.5 h-4 w-4 text-purple-300 shrink-0"
                  aria-hidden="true"
                />
                <div>
                  <div className="text-sm font-medium text-purple-50">
                    Auto Battery Saver
                  </div>
                  <div className="text-xs text-purple-200/65">
                    Drops to 24–30 FPS and 0.85x scale automatically when unplugged
                  </div>
                </div>
              </div>
              <input
                type="checkbox"
                checked={settings.lowBatteryCap}
                onChange={() => toggle('lowBatteryCap')}
                className="h-4 w-4 accent-purple-500"
              />
            </label>

            <label className="flex cursor-pointer items-center justify-between gap-4 border-b border-purple-200/10 pb-4">
              <div className="flex items-start gap-2.5">
                <Gamepad2
                  className="mt-0.5 h-4 w-4 text-purple-300 shrink-0"
                  aria-hidden="true"
                />
                <div>
                  <div className="text-sm font-medium text-purple-50">
                    Stop Wallpaper When Game Is Running
                  </div>
                  <div className="text-xs text-purple-200/65">
                    Stops video decode and GPU rendering automatically during fullscreen or borderless games
                  </div>
                </div>
              </div>
              <input
                type="checkbox"
                checked={settings.pauseWhileGaming}
                onChange={() => toggle('pauseWhileGaming')}
                className="h-4 w-4 accent-purple-500"
              />
            </label>

            <label className="flex cursor-pointer items-center justify-between gap-4">
              <div className="flex items-start gap-2.5">
                <HardDrive
                  className="mt-0.5 h-4 w-4 text-purple-300 shrink-0"
                  aria-hidden="true"
                />
                <div>
                  <div className="text-sm font-medium text-purple-50">
                    Zero SSD Background Writes
                  </div>
                  <div className="text-xs text-purple-200/65">
                    Disables frame-1 BMP dumps and disk thumbnail caching; only sequential MP4 reads
                  </div>
                </div>
              </div>
              <input
                type="checkbox"
                checked={settings.zeroSsdWriteMode}
                onChange={() => toggle('zeroSsdWriteMode')}
                className="h-4 w-4 accent-purple-500"
              />
            </label>
          </div>
        </div>
      </div>
    </div>
  );
}
