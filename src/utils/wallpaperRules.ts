import { LIVE_SCENES_CATALOG, type LiveSceneId, type LiveThemeCategory } from './liveScenes';

export type ResolutionPreset = 'Native' | '4K' | '1440p' | '1080p' | '720p';

export type WallpaperCategory =
  | 'Base'
  | LiveThemeCategory
  | 'Custom';

export type FilterCategory = 'All' | WallpaperCategory;

export interface WallpaperEntry {
  id: string;
  title: string;
  kind: 'preset' | 'live' | 'mp4';
  category: WallpaperCategory;
  liveSceneId?: LiveSceneId;
  previewImage?: string;
  videoUrl?: string;
  resolutionLabel: string;
  fps: number;
  durationLabel: string;
  loopMode: 'seamless' | 'pingpong';
}

export const BASE_WALLPAPERS: WallpaperEntry[] = [
  {
    id: 'obsidian-waves',
    title: 'Obsidian Waves',
    kind: 'preset',
    category: 'Base',
    previewImage: '/src/assets/images/wallpaper_obsidian_waves_1797847606175.jpg',
    resolutionLabel: '3840x2160',
    fps: 30,
    durationLabel: 'Signature',
    loopMode: 'seamless',
  },
  {
    id: 'alpine-night',
    title: 'Alpine Twilight',
    kind: 'preset',
    category: 'Base',
    previewImage: '/src/assets/images/wallpaper_alpine_night_1797847608275.jpg',
    resolutionLabel: '3840x2160',
    fps: 30,
    durationLabel: 'Signature',
    loopMode: 'seamless',
  },
  {
    id: 'orchid-glass',
    title: 'Orchid Glass Prisms',
    kind: 'preset',
    category: 'Base',
    previewImage: '/src/assets/images/wallpaper_orchid_glass_1797847605354.jpg',
    resolutionLabel: '3840x2160',
    fps: 30,
    durationLabel: 'Signature',
    loopMode: 'seamless',
  },
];

export const INITIAL_WALLPAPERS: WallpaperEntry[] = [
  ...BASE_WALLPAPERS,
  ...LIVE_SCENES_CATALOG.map((scene) => ({
    id: scene.id,
    title: scene.title,
    kind: 'live' as const,
    category: scene.category,
    liveSceneId: scene.id,
    resolutionLabel: '4K Live',
    fps: 60,
    durationLabel: 'Real-Time',
    loopMode: 'seamless' as const,
  })),
];

export interface PlaybackSettings {
  continuousAlwaysOn: boolean;
  pauseWhileGaming: boolean;
  ecoCoolMode: boolean;
  targetFps: number; // 24, 30, 60, 120
  resolution: ResolutionPreset;
  playbackSpeed: number; // 0.5 .. 1.5
  muted: boolean;
  paused: boolean;
  lowBatteryCap: boolean;
  zeroSsdWriteMode: boolean;
}

export interface PowerEstimate {
  estimatedRamMB: number;
  effectiveFps: number;
  thermalProfile: 'Ultra-Cool' | 'Cool' | 'Balanced';
  batteryImpact: 'Minimal' | 'Low' | 'Moderate';
  ssdWritesPerMin: number;
}

export const DEFAULT_SETTINGS: PlaybackSettings = {
  continuousAlwaysOn: true,
  pauseWhileGaming: false,
  ecoCoolMode: true,
  targetFps: 30,
  resolution: 'Native',
  playbackSpeed: 1.0,
  muted: true,
  paused: false,
  lowBatteryCap: true,
  zeroSsdWriteMode: true,
};

export function isWallpaperStopped(
  settings: PlaybackSettings,
  gameRunning: boolean
): boolean {
  return settings.paused || (settings.pauseWhileGaming && gameRunning);
}

export function computeEffectivePower(settings: PlaybackSettings): PowerEstimate {
  const effectiveFps = settings.ecoCoolMode
    ? Math.min(settings.targetFps, 30)
    : settings.targetFps;

  // Zero-copy D3D11VA pipeline stays strictly under 20 MB regardless of resolution
  let estimatedRamMB = 11.4;
  if (settings.resolution === '4K') estimatedRamMB += 2.8;
  else if (settings.resolution === '1440p') estimatedRamMB += 1.6;
  else if (settings.resolution === 'Native') estimatedRamMB += 2.1;
  if (effectiveFps >= 120) estimatedRamMB += 1.4;
  else if (effectiveFps >= 60) estimatedRamMB += 0.6;
  if (!settings.ecoCoolMode) estimatedRamMB += 0.8;

  estimatedRamMB = Math.min(18.9, Number(estimatedRamMB.toFixed(1)));

  let thermalProfile: PowerEstimate['thermalProfile'] = 'Ultra-Cool';
  let batteryImpact: PowerEstimate['batteryImpact'] = 'Minimal';

  if (effectiveFps > 60 || settings.resolution === '4K') {
    thermalProfile = settings.ecoCoolMode ? 'Cool' : 'Balanced';
    batteryImpact = settings.ecoCoolMode ? 'Low' : 'Moderate';
  } else if (effectiveFps > 30) {
    thermalProfile = 'Cool';
    batteryImpact = 'Low';
  }

  return {
    estimatedRamMB,
    effectiveFps,
    thermalProfile,
    batteryImpact,
    ssdWritesPerMin: settings.zeroSsdWriteMode ? 0 : 2,
  };
}

export function buildDaemonConfigJson(
  activeWallpaper: WallpaperEntry | undefined,
  settings: PlaybackSettings
): string {
  const resMap: Record<ResolutionPreset, number> = {
    Native: 0,
    '4K': 1,
    '1440p': 2,
    '1080p': 3,
    '720p': 4,
  };

  const payload = {
    multiMonitorMode: 0,
    activeWallpaperId: activeWallpaper?.id ?? 'default',
    frame1StaticSync: false,
    power: {
      alwaysOnDefault: settings.continuousAlwaysOn,
      pauseWhenGameRunning: settings.pauseWhileGaming,
      performanceBoost: settings.ecoCoolMode,
      boostFpsCap: 30,
      autoBatteryProfile: settings.lowBatteryCap,
      batteryFpsCap: 30,
      batteryRenderScale: settings.ecoCoolMode ? 0.85 : 1.0,
      lowBatteryThreshold: 20,
      lowBatteryFpsCap: 24,
    },
    audio: {
      mutedByDefault: settings.muted,
      masterVolume: 0.0,
    },
    library: activeWallpaper
      ? [
          {
            id: activeWallpaper.id,
            title: activeWallpaper.title,
            path:
              activeWallpaper.kind === 'mp4'
                ? `${activeWallpaper.title}.mp4`
                : `C:\\Wallpapers\\${activeWallpaper.id}.mp4`,
            loopMode: activeWallpaper.loopMode === 'pingpong' ? 1 : 0,
            display: {
              resPreset: resMap[settings.resolution],
              renderScale: settings.ecoCoolMode ? 0.85 : 1.0,
              scaleFilter: settings.ecoCoolMode ? 0 : 1,
              casSharpness: 0.25,
              targetFps: settings.targetFps,
              playbackSpeed: settings.playbackSpeed,
              vsync: true,
            },
          },
        ]
      : [],
  };

  return JSON.stringify(payload, null, 2);
}

export function filterWallpapers(
  items: WallpaperEntry[],
  query: string,
  category: FilterCategory = 'All'
): WallpaperEntry[] {
  const q = query.trim().toLowerCase();
  return items.filter((item) => {
    const matchesCategory = category === 'All' || item.category === category;
    if (!matchesCategory) return false;
    if (!q) return true;
    return (
      item.title.toLowerCase().includes(q) ||
      item.category.toLowerCase().includes(q) ||
      item.resolutionLabel.toLowerCase().includes(q) ||
      item.kind.toLowerCase().includes(q)
    );
  });
}
