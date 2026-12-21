import { useEffect, useRef } from 'react';
import { renderLiveScene, type LiveSceneId } from '../utils/liveScenes';

interface LiveWallpaperCanvasProps {
  sceneId: LiveSceneId;
  fps: number;
  paused: boolean;
  speed: number;
  className?: string;
  renderWidth?: number;
  renderHeight?: number;
}

export function LiveWallpaperCanvas({
  sceneId,
  fps,
  paused,
  speed,
  className = 'h-full w-full',
  renderWidth = 960,
  renderHeight = 540,
}: LiveWallpaperCanvasProps) {
  const canvasRef = useRef<HTMLCanvasElement | null>(null);
  const simTimeRef = useRef<number>(2.4);

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    const ctx = canvas.getContext('2d', { alpha: false });
    if (!ctx) return;

    renderLiveScene(ctx, sceneId, renderWidth, renderHeight, simTimeRef.current);

    if (paused) return;

    let rafId = 0;
    const frameIntervalMs = 1000 / Math.max(12, Math.min(120, fps));
    let lastRenderTs = performance.now();
    let prevTs = lastRenderTs;

    const tick = (now: number) => {
      rafId = requestAnimationFrame(tick);
      const sinceRender = now - lastRenderTs;
      if (sinceRender < frameIntervalMs) return;

      const dtSec = Math.min(0.1, (now - prevTs) / 1000);
      prevTs = now;
      lastRenderTs = now - (sinceRender % frameIntervalMs);
      simTimeRef.current += dtSec * speed;

      renderLiveScene(ctx, sceneId, renderWidth, renderHeight, simTimeRef.current);
    };

    rafId = requestAnimationFrame(tick);
    return () => cancelAnimationFrame(rafId);
  }, [sceneId, fps, paused, speed, renderWidth, renderHeight]);

  return (
    <canvas
      ref={canvasRef}
      width={renderWidth}
      height={renderHeight}
      aria-label={`Live animated wallpaper ${sceneId}`}
      className={className}
    />
  );
}
