import { useEffect, useMemo, useRef, useState } from 'react';
import { Plus, Search, Trash2, Upload } from 'lucide-react';
import { DesktopStage } from './components/DesktopStage';
import { LiveWallpaperCanvas } from './components/LiveWallpaperCanvas';
import { PlaybackPanel } from './components/PlaybackPanel';
import { WindowsBuildPanel } from './components/WindowsBuildPanel';
import { getLiveSceneThumbnail } from './utils/liveScenes';
import {
  DEFAULT_SETTINGS,
  INITIAL_WALLPAPERS,
  computeEffectivePower,
  filterWallpapers,
  type FilterCategory,
  type PlaybackSettings,
  type WallpaperEntry,
} from './utils/wallpaperRules';

const STORAGE_KEY_SETTINGS = 'dsrwall_settings_v1';
const STORAGE_KEY_ACTIVE = 'dsrwall_active_id_v1';

const CATEGORY_TABS: FilterCategory[] = [
  'All',
  'Base',
  'Nature',
  'Anime',
  'Samurai',
  'Aesthetic',
  'Cyberpunk',
  'Cosmic',
];

type TabKey = 'wallpapers' | 'playback' | 'build';

export default function App() {
  const [activeTab, setActiveTab] = useState<TabKey>('wallpapers');
  const [wallpapers, setWallpapers] = useState<WallpaperEntry[]>(INITIAL_WALLPAPERS);
  const [activeId, setActiveId] = useState<string>(() => {
    return localStorage.getItem(STORAGE_KEY_ACTIVE) || INITIAL_WALLPAPERS[0].id;
  });
  const [settings, setSettings] = useState<PlaybackSettings>(() => {
    try {
      const saved = localStorage.getItem(STORAGE_KEY_SETTINGS);
      if (saved) return { ...DEFAULT_SETTINGS, ...JSON.parse(saved) };
    } catch {
      // Ignore malformed localStorage
    }
    return DEFAULT_SETTINGS;
  });
  const [searchQuery, setSearchQuery] = useState('');
  const [selectedCategory, setSelectedCategory] = useState<FilterCategory>('All');
  const [hoveredCardId, setHoveredCardId] = useState<string | null>(null);
  const [gameRunningPreview, setGameRunningPreview] = useState(false);
  const fileInputRef = useRef<HTMLInputElement | null>(null);

  useEffect(() => {
    localStorage.setItem(STORAGE_KEY_SETTINGS, JSON.stringify(settings));
  }, [settings]);

  useEffect(() => {
    localStorage.setItem(STORAGE_KEY_ACTIVE, activeId);
  }, [activeId]);

  const activeWallpaper = useMemo(() => {
    return wallpapers.find((w) => w.id === activeId) ?? wallpapers[0];
  }, [wallpapers, activeId]);

  const hasCustomUploads = useMemo(
    () => wallpapers.some((w) => w.category === 'Custom'),
    [wallpapers]
  );

  const visibleCategories = useMemo(
    () => (hasCustomUploads ? [...CATEGORY_TABS, 'Custom' as const] : CATEGORY_TABS),
    [hasCustomUploads]
  );

  const filteredWallpapers = useMemo(
    () => filterWallpapers(wallpapers, searchQuery, selectedCategory),
    [wallpapers, searchQuery, selectedCategory]
  );

  const powerEstimate = useMemo(
    () => computeEffectivePower(settings),
    [settings]
  );

  const handleAddFiles = (files: FileList | null) => {
    if (!files || files.length === 0) return;
    const added: WallpaperEntry[] = [];
    Array.from(files).forEach((file) => {
      const url = URL.createObjectURL(file);
      const isVideo =
        file.type.startsWith('video/') ||
        /\.(mp4|webm|mov|mkv)$/i.test(file.name);
      const cleanTitle = file.name.replace(/\.[^.]+$/, '');
      added.push({
        id: `local-${Date.now()}-${Math.random().toString(36).slice(2, 7)}`,
        title: cleanTitle,
        kind: isVideo ? 'mp4' : 'preset',
        category: 'Custom',
        videoUrl: isVideo ? url : undefined,
        previewImage: isVideo ? undefined : url,
        resolutionLabel: isVideo ? 'MP4 Local' : 'Image',
        fps: settings.targetFps,
        durationLabel: 'Continuous',
        loopMode: 'seamless',
      });
    });

    if (added.length > 0) {
      setWallpapers((prev) => [...added, ...prev]);
      setActiveId(added[0].id);
      setSelectedCategory('All');
      setActiveTab('wallpapers');
    }
  };

  const handleRemoveWallpaper = (id: string) => {
    setWallpapers((prev) => {
      const target = prev.find((w) => w.id === id);
      if (target?.videoUrl?.startsWith('blob:')) {
        URL.revokeObjectURL(target.videoUrl);
      }
      const next = prev.filter((w) => w.id !== id);
      if (activeId === id && next.length > 0) {
        setActiveId(next[0].id);
      }
      return next;
    });
  };

  return (
    <div className="relative min-h-screen bg-[#090612] text-[#F5F3FF]">
      {/* Ambient Liquid Violet Backdrop Orbs (compositor-only transforms) */}
      <div
        aria-hidden="true"
        className="pointer-events-none fixed inset-0 overflow-hidden"
      >
        <div className="animate-liquid-a absolute -left-24 -top-24 h-[460px] w-[460px] rounded-full bg-purple-700/20 blur-[110px]" />
        <div className="animate-liquid-b absolute -bottom-32 -right-24 h-[520px] w-[520px] rounded-full bg-indigo-600/15 blur-[130px]" />
      </div>

      {/* Hidden File Picker for Any .MP4 */}
      <input
        ref={fileInputRef}
        type="file"
        accept="video/mp4,video/webm,video/*,image/*"
        multiple
        onChange={(e) => handleAddFiles(e.target.files)}
        className="hidden"
      />

      {/* Top Navigation Bar (Strict 3-Zone Contract on Desktop, Clean Wrap on Mobile) */}
      <header className="sticky top-0 z-30 border-b border-purple-200/10 bg-[#090612]/75 backdrop-blur-xl">
        <div className="mx-auto flex max-w-6xl flex-wrap items-center justify-between gap-x-6 gap-y-2.5 px-4 py-3 sm:px-6 sm:py-4">
          {/* Zone 1: Single-line Wordmark */}
          <a
            href="#top"
            onClick={(e) => {
              e.preventDefault();
              setActiveTab('wallpapers');
            }}
            className="order-1 font-display text-lg font-bold tracking-tight text-purple-50 whitespace-nowrap shrink-0"
          >
            DSRWall
          </a>

          {/* Zone 2: Clean Single-Line Navigation */}
          <nav
            aria-label="Primary navigation"
            className="order-3 flex w-full items-center justify-between gap-4 border-t border-purple-200/10 pt-2.5 text-xs font-medium sm:text-sm md:order-2 md:w-auto md:justify-center md:gap-6 md:border-t-0 md:pt-0"
          >
            <button
              type="button"
              onClick={() => setActiveTab('wallpapers')}
              className={`whitespace-nowrap shrink-0 transition-colors ${
                activeTab === 'wallpapers'
                  ? 'text-purple-50 underline decoration-purple-400 decoration-2 underline-offset-8'
                  : 'text-purple-200/65 hover:text-purple-50'
              }`}
            >
              Wallpapers
            </button>
            <button
              type="button"
              onClick={() => setActiveTab('playback')}
              className={`whitespace-nowrap shrink-0 transition-colors ${
                activeTab === 'playback'
                  ? 'text-purple-50 underline decoration-purple-400 decoration-2 underline-offset-8'
                  : 'text-purple-200/65 hover:text-purple-50'
              }`}
            >
              Playback &amp; Cooling
            </button>
            <button
              type="button"
              onClick={() => setActiveTab('build')}
              className={`whitespace-nowrap shrink-0 transition-colors ${
                activeTab === 'build'
                  ? 'text-purple-50 underline decoration-purple-400 decoration-2 underline-offset-8'
                  : 'text-purple-200/65 hover:text-purple-50'
              }`}
            >
              Windows Build
            </button>
          </nav>

          {/* Zone 3: Single Primary Action */}
          <div className="order-2 shrink-0 md:order-3">
            <button
              type="button"
              onClick={() => fileInputRef.current?.click()}
              className="inline-flex items-center gap-2 rounded-xl bg-purple-600 px-3.5 py-2 text-xs font-medium text-white transition-colors hover:bg-purple-500 whitespace-nowrap shrink-0 sm:px-4"
            >
              <Plus className="h-3.5 w-3.5" aria-hidden="true" />
              <span>Add MP4</span>
            </button>
          </div>
        </div>
      </header>

      {/* Main Content Container */}
      <main className="relative z-10 mx-auto max-w-6xl px-6 py-6">
        {activeTab === 'wallpapers' && (
          <div className="space-y-6">
            {/* Hero / Live Desktop Preview Stage */}
            <DesktopStage
              wallpaper={activeWallpaper}
              settings={settings}
              effectiveFps={powerEstimate.effectiveFps}
              gameRunningPreview={gameRunningPreview}
              onToggleGamePreview={() => setGameRunningPreview((g) => !g)}
              onTogglePause={() =>
                setSettings((s) => ({ ...s, paused: !s.paused }))
              }
              onToggleMute={() =>
                setSettings((s) => ({ ...s, muted: !s.muted }))
              }
              onDropFiles={(files) => handleAddFiles(files)}
            />

            {/* Toolbar: Search + Quick Eco Status + Theme Filter Bar */}
            <div className="space-y-3">
              <div className="flex flex-wrap items-center justify-between gap-4">
                <div className="relative w-full max-w-xs">
                  <Search
                    className="pointer-events-none absolute left-3.5 top-1/2 h-4 w-4 -translate-y-1/2 text-purple-300/60"
                    aria-hidden="true"
                  />
                  <input
                    type="search"
                    value={searchQuery}
                    onChange={(e) => setSearchQuery(e.target.value)}
                    placeholder="Filter 36 wallpapers or themes..."
                    aria-label="Filter wallpapers"
                    className="w-full rounded-xl border border-purple-200/15 bg-[#150F29]/75 py-2 pl-10 pr-4 text-sm text-purple-50 placeholder:text-purple-200/45 focus:border-purple-400/60 focus:outline-none"
                  />
                </div>

                <div className="flex flex-wrap items-center gap-x-2.5 gap-y-1.5 text-xs text-purple-200/75 tabular-nums">
                  <span className="whitespace-nowrap">{filteredWallpapers.length} Wallpapers</span>
                  <span aria-hidden="true">·</span>
                  <span className="whitespace-nowrap">Est. {powerEstimate.estimatedRamMB} MB RAM</span>
                  <span aria-hidden="true">·</span>
                  <span className="whitespace-nowrap">{powerEstimate.thermalProfile}</span>
                  <span aria-hidden="true">·</span>
                  <button
                    type="button"
                    aria-pressed={settings.pauseWhileGaming}
                    onClick={() =>
                      setSettings((s) => ({
                        ...s,
                        pauseWhileGaming: !s.pauseWhileGaming,
                      }))
                    }
                    className={`rounded-lg border px-3 py-1.5 font-medium transition-colors whitespace-nowrap ${
                      settings.pauseWhileGaming
                        ? 'border-purple-400/60 bg-purple-600/35 text-purple-50'
                        : 'border-purple-200/15 bg-[#150F29]/70 text-purple-200/70 hover:text-purple-50'
                    }`}
                  >
                    {settings.pauseWhileGaming ? 'Stop on Game: On' : 'Stop on Game: Off'}
                  </button>
                  <button
                    type="button"
                    aria-pressed={settings.ecoCoolMode}
                    onClick={() =>
                      setSettings((s) => ({ ...s, ecoCoolMode: !s.ecoCoolMode }))
                    }
                    className={`rounded-lg border px-3 py-1.5 font-medium transition-colors whitespace-nowrap ${
                      settings.ecoCoolMode
                        ? 'border-purple-400/50 bg-purple-600/30 text-purple-100'
                        : 'border-purple-200/15 bg-[#150F29]/70 text-purple-200/70 hover:text-purple-50'
                    }`}
                  >
                    {settings.ecoCoolMode ? 'Eco Cool: On' : 'Eco Cool: Off'}
                  </button>
                </div>
              </div>

              {/* Clean Theme Category Filter Bar */}
              <div
                role="tablist"
                aria-label="Wallpaper themes"
                className="flex items-center gap-1.5 overflow-x-auto pb-1"
              >
                {visibleCategories.map((cat) => {
                  const isActive = selectedCategory === cat;
                  return (
                    <button
                      key={cat}
                      type="button"
                      role="tab"
                      aria-selected={isActive}
                      onClick={() => setSelectedCategory(cat)}
                      className={`rounded-lg px-3 py-1.5 text-xs font-medium transition-colors whitespace-nowrap shrink-0 ${
                        isActive
                          ? 'bg-purple-600 text-white'
                          : 'border border-purple-200/10 bg-[#150F29]/60 text-purple-200/70 hover:border-purple-300/30 hover:text-purple-50'
                      }`}
                    >
                      {cat}
                    </button>
                  );
                })}
              </div>
            </div>

            {/* Wallpaper Grid */}
            <div className="grid grid-cols-1 gap-5 sm:grid-cols-2 lg:grid-cols-3">
              {filteredWallpapers.map((item) => {
                const isSelected = item.id === activeWallpaper.id;
                const isHovered = hoveredCardId === item.id;
                const liveThumb =
                  item.kind === 'live' && item.liveSceneId
                    ? getLiveSceneThumbnail(item.liveSceneId)
                    : item.previewImage;

                return (
                  <article
                    key={item.id}
                    onMouseEnter={() => setHoveredCardId(item.id)}
                    onMouseLeave={() =>
                      setHoveredCardId((curr) => (curr === item.id ? null : curr))
                    }
                    className={`group overflow-hidden rounded-2xl border bg-[#150F29]/65 backdrop-blur-xl transition-all duration-200 ${
                      isSelected
                        ? 'border-purple-400/65 shadow-lg shadow-purple-950/50'
                        : 'border-purple-200/15 hover:border-purple-300/35'
                    }`}
                  >
                    <div className="relative aspect-video w-full overflow-hidden bg-[#090612]">
                      {item.kind === 'mp4' && item.videoUrl ? (
                        <video
                          src={item.videoUrl}
                          muted
                          playsInline
                          preload="metadata"
                          className="h-full w-full object-cover"
                        />
                      ) : item.kind === 'live' && item.liveSceneId && isHovered ? (
                        <LiveWallpaperCanvas
                          sceneId={item.liveSceneId}
                          fps={24}
                          paused={false}
                          speed={1}
                          renderWidth={480}
                          renderHeight={270}
                          className="h-full w-full object-cover"
                        />
                      ) : (
                        <img
                          src={liveThumb}
                          alt={item.title}
                          referrerPolicy="no-referrer"
                          className="h-full w-full object-cover"
                        />
                      )}
                    </div>

                    <div className="flex items-center justify-between gap-3 p-4">
                      <div className="min-w-0">
                        <h3 className="truncate font-display text-sm font-semibold text-purple-50">
                          {item.title}
                        </h3>
                        <p className="mt-0.5 text-xs text-purple-200/65 font-mono tabular-nums">
                          {item.category} · {item.resolutionLabel} · {item.durationLabel}
                        </p>
                      </div>

                      <div className="flex items-center gap-2 shrink-0">
                        <button
                          type="button"
                          onClick={() => setActiveId(item.id)}
                          className={`rounded-xl px-3.5 py-1.5 text-xs font-medium transition-colors whitespace-nowrap ${
                            isSelected
                              ? 'bg-purple-600 text-white'
                              : 'border border-purple-200/15 bg-purple-950/50 text-purple-100 hover:bg-purple-900/60'
                          }`}
                        >
                          {isSelected ? 'Active' : 'Apply'}
                        </button>
                        {item.kind === 'mp4' && (
                          <button
                            type="button"
                            onClick={() => handleRemoveWallpaper(item.id)}
                            aria-label={`Remove ${item.title}`}
                            className="rounded-xl border border-purple-200/15 p-1.5 text-purple-200/65 transition-colors hover:border-rose-400/40 hover:text-rose-300"
                          >
                            <Trash2 className="h-3.5 w-3.5" aria-hidden="true" />
                          </button>
                        )}
                      </div>
                    </div>
                  </article>
                );
              })}

              {/* Dropzone Card to Add Any Local .MP4 */}
              <button
                type="button"
                onClick={() => fileInputRef.current?.click()}
                onDragOver={(e) => e.preventDefault()}
                onDrop={(e) => {
                  e.preventDefault();
                  handleAddFiles(e.dataTransfer.files);
                }}
                className="flex min-h-[220px] flex-col items-center justify-center gap-3 rounded-2xl border border-dashed border-purple-300/25 bg-[#150F29]/35 p-6 text-center transition-colors hover:border-purple-400/60 hover:bg-[#1A1233]/55"
              >
                <Upload className="h-6 w-6 text-purple-300" aria-hidden="true" />
                <div>
                  <div className="font-display text-sm font-semibold text-purple-50">
                    Load Any .MP4 Wallpaper
                  </div>
                  <div className="mt-1 text-xs text-purple-200/65">
                    Click to browse or drop an .mp4 file here
                  </div>
                </div>
              </button>
            </div>
          </div>
        )}

        {activeTab === 'playback' && (
          <PlaybackPanel settings={settings} onChange={setSettings} />
        )}

        {activeTab === 'build' && (
          <WindowsBuildPanel
            activeWallpaper={activeWallpaper}
            settings={settings}
          />
        )}
      </main>
    </div>
  );
}
