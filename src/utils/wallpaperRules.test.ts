import test from 'node:test';
import assert from 'node:assert/strict';
import {
  DEFAULT_SETTINGS,
  INITIAL_WALLPAPERS,
  buildDaemonConfigJson,
  computeEffectivePower,
  filterWallpapers,
  type WallpaperEntry,
} from './wallpaperRules';

test('computeEffectivePower caps FPS in Eco Cool mode and stays under 20 MB', () => {
  const est = computeEffectivePower({
    ...DEFAULT_SETTINGS,
    ecoCoolMode: true,
    targetFps: 120,
    resolution: '4K',
  });
  assert.equal(est.effectiveFps, 30);
  assert.ok(est.estimatedRamMB < 20.0);
  assert.equal(est.ssdWritesPerMin, 0);
});

test('computeEffectivePower honors 120 FPS when Eco Cool is disabled', () => {
  const est = computeEffectivePower({
    ...DEFAULT_SETTINGS,
    ecoCoolMode: false,
    targetFps: 120,
    resolution: '1080p',
  });
  assert.equal(est.effectiveFps, 120);
  assert.ok(est.estimatedRamMB < 20.0);
});

test('INITIAL_WALLPAPERS includes 3 base presets plus 33 exotic live scenes across all themes', () => {
  assert.ok(INITIAL_WALLPAPERS.length >= 36);
  const base = INITIAL_WALLPAPERS.filter((w) => w.kind === 'preset');
  const live = INITIAL_WALLPAPERS.filter((w) => w.kind === 'live');
  assert.equal(base.length, 3);
  assert.ok(live.length >= 33);

  const uniqueIds = new Set(INITIAL_WALLPAPERS.map((w) => w.id));
  assert.equal(uniqueIds.size, INITIAL_WALLPAPERS.length);

  for (const requiredTheme of [
    'Nature',
    'Anime',
    'Samurai',
    'Aesthetic',
    'Cyberpunk',
    'Cosmic',
  ] as const) {
    assert.ok(
      live.some((w) => w.category === requiredTheme),
      `Missing theme ${requiredTheme}`
    );
  }
});

test('filterWallpapers matches title, kind, and category', () => {
  const items: WallpaperEntry[] = [
    {
      id: '1',
      title: 'Obsidian Waves',
      kind: 'preset',
      category: 'Base',
      resolutionLabel: '3840x2160',
      fps: 60,
      durationLabel: 'Signature',
      loopMode: 'seamless',
    },
    {
      id: '2',
      title: 'Cyber Rain',
      kind: 'mp4',
      category: 'Custom',
      resolutionLabel: '1920x1080',
      fps: 30,
      durationLabel: '0:18',
      loopMode: 'seamless',
    },
  ];
  assert.equal(filterWallpapers(items, 'mp4').length, 1);
  assert.equal(filterWallpapers(items, 'obsidian').length, 1);
  assert.equal(filterWallpapers(items, '', 'Base').length, 1);
  assert.equal(filterWallpapers(INITIAL_WALLPAPERS, '', 'Samurai').length, 5);
  assert.equal(filterWallpapers(INITIAL_WALLPAPERS, 'sakura', 'Nature').length, 1);
});

test('buildDaemonConfigJson sets frame1StaticSync false for zero SSD churn', () => {
  const parsed = JSON.parse(buildDaemonConfigJson(undefined, DEFAULT_SETTINGS));
  assert.equal(parsed.frame1StaticSync, false);
  assert.equal(parsed.power.alwaysOnDefault, true);
  assert.equal(parsed.audio.mutedByDefault, true);
});
