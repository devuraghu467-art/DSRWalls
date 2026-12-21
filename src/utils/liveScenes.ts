export type LiveSceneId =
  // Nature (6)
  | 'sakura-wind-temple'
  | 'aurora-borealis-fjord'
  | 'enchanted-firefly-woods'
  | 'golden-koi-lotus'
  | 'monsoon-lightning-peaks'
  | 'bioluminescent-tide'
  // Anime (6)
  | 'shinkansen-neon-dusk'
  | 'sky-lantern-festival'
  | 'comet-over-fuji'
  | 'rooftop-rain-nostalgia'
  | 'spirited-bathhouse-mist'
  | 'starlight-shrine-steps'
  // Samurai (5)
  | 'ronin-blood-moon'
  | 'katana-forge-embers'
  | 'bamboo-duel-mist'
  | 'ashina-snowfall-shrine'
  | 'crimson-eclipse-bushido'
  // Aesthetic (6)
  | 'liquid-velvet-horizon'
  | 'synthwave-outrun-1984'
  | 'lofi-midnight-window'
  | 'prismatic-glass-caustics'
  | 'floating-torii-mirage'
  | 'golden-hour-dunes'
  // Cyberpunk & Sci-Fi (5)
  | 'neo-tokyo-rain-alley'
  | 'orbital-ring-station'
  | 'quantum-matrix-stream'
  | 'cybernetic-grid-pulse'
  | 'mecha-hangar-sparks'
  // Cosmic & Space (5)
  | 'gargantua-black-hole'
  | 'pillars-of-nebula'
  | 'saturn-rings-drift'
  | 'supernova-shockwave'
  | 'binary-suns-horizon';

export type LiveThemeCategory =
  | 'Nature'
  | 'Anime'
  | 'Samurai'
  | 'Aesthetic'
  | 'Cyberpunk'
  | 'Cosmic';

export interface LiveSceneMeta {
  id: LiveSceneId;
  title: string;
  category: LiveThemeCategory;
}

export const LIVE_SCENES_CATALOG: LiveSceneMeta[] = [
  // Nature (6)
  { id: 'sakura-wind-temple', title: 'Sakura Wind Temple', category: 'Nature' },
  { id: 'aurora-borealis-fjord', title: 'Aurora Borealis Fjord', category: 'Nature' },
  { id: 'enchanted-firefly-woods', title: 'Enchanted Firefly Woods', category: 'Nature' },
  { id: 'golden-koi-lotus', title: 'Golden Koi Lotus Pond', category: 'Nature' },
  { id: 'monsoon-lightning-peaks', title: 'Monsoon Lightning Peaks', category: 'Nature' },
  { id: 'bioluminescent-tide', title: 'Bioluminescent Tide', category: 'Nature' },
  // Anime (6)
  { id: 'shinkansen-neon-dusk', title: 'Shinkansen Neon Dusk', category: 'Anime' },
  { id: 'sky-lantern-festival', title: 'Sky Lantern Festival', category: 'Anime' },
  { id: 'comet-over-fuji', title: 'Comet Over Mt. Fuji', category: 'Anime' },
  { id: 'rooftop-rain-nostalgia', title: 'Rooftop Rain Nostalgia', category: 'Anime' },
  { id: 'spirited-bathhouse-mist', title: 'Spirited Bathhouse Mist', category: 'Anime' },
  { id: 'starlight-shrine-steps', title: 'Starlight Shrine Steps', category: 'Anime' },
  // Samurai (5)
  { id: 'ronin-blood-moon', title: 'Ronin Blood Moon', category: 'Samurai' },
  { id: 'katana-forge-embers', title: 'Katana Forge Embers', category: 'Samurai' },
  { id: 'bamboo-duel-mist', title: 'Bamboo Duel Mist', category: 'Samurai' },
  { id: 'ashina-snowfall-shrine', title: 'Ashina Snowfall Shrine', category: 'Samurai' },
  { id: 'crimson-eclipse-bushido', title: 'Crimson Eclipse Bushido', category: 'Samurai' },
  // Aesthetic (6)
  { id: 'liquid-velvet-horizon', title: 'Liquid Velvet Horizon', category: 'Aesthetic' },
  { id: 'synthwave-outrun-1984', title: 'Synthwave Outrun 1984', category: 'Aesthetic' },
  { id: 'lofi-midnight-window', title: 'Lofi Midnight Window', category: 'Aesthetic' },
  { id: 'prismatic-glass-caustics', title: 'Prismatic Glass Caustics', category: 'Aesthetic' },
  { id: 'floating-torii-mirage', title: 'Floating Torii Mirage', category: 'Aesthetic' },
  { id: 'golden-hour-dunes', title: 'Golden Hour Sand Dunes', category: 'Aesthetic' },
  // Cyberpunk (5)
  { id: 'neo-tokyo-rain-alley', title: 'Neo-Tokyo Rain Alley', category: 'Cyberpunk' },
  { id: 'orbital-ring-station', title: 'Orbital Ring Station', category: 'Cyberpunk' },
  { id: 'quantum-matrix-stream', title: 'Quantum Matrix Stream', category: 'Cyberpunk' },
  { id: 'cybernetic-grid-pulse', title: 'Cybernetic Grid Pulse', category: 'Cyberpunk' },
  { id: 'mecha-hangar-sparks', title: 'Mecha Hangar Sparks', category: 'Cyberpunk' },
  // Cosmic (5)
  { id: 'gargantua-black-hole', title: 'Gargantua Black Hole', category: 'Cosmic' },
  { id: 'pillars-of-nebula', title: 'Pillars of Nebula', category: 'Cosmic' },
  { id: 'saturn-rings-drift', title: 'Saturn Rings Drift', category: 'Cosmic' },
  { id: 'supernova-shockwave', title: 'Supernova Shockwave', category: 'Cosmic' },
  { id: 'binary-suns-horizon', title: 'Binary Suns Horizon', category: 'Cosmic' },
];

function hash01(seed: number): number {
  const s = Math.sin(seed * 12.9898 + 78.233) * 43758.5453;
  return s - Math.floor(s);
}

function drawSkyGradient(
  ctx: CanvasRenderingContext2D,
  w: number,
  h: number,
  stops: Array<[number, string]>
) {
  const grad = ctx.createLinearGradient(0, 0, 0, h);
  for (const [offset, color] of stops) {
    grad.addColorStop(offset, color);
  }
  ctx.fillStyle = grad;
  ctx.fillRect(0, 0, w, h);
}

function drawStars(
  ctx: CanvasRenderingContext2D,
  w: number,
  h: number,
  t: number,
  count: number,
  maxYRatio = 0.72,
  seedOffset = 0,
  tint = 'rgba(245, 240, 255, '
) {
  for (let i = 0; i < count; i++) {
    const x = hash01(i * 1.37 + seedOffset) * w;
    const y = hash01(i * 2.91 + seedOffset) * h * maxYRatio;
    const baseR = 0.6 + hash01(i * 4.13 + seedOffset) * 1.5;
    const twinkle = 0.35 + 0.65 * Math.sin(t * (1.2 + hash01(i + 7) * 2.6) + i * 3.1);
    ctx.fillStyle = `${tint}${(twinkle * 0.85).toFixed(2)})`;
    ctx.beginPath();
    ctx.arc(x, y, baseR, 0, Math.PI * 2);
    ctx.fill();
  }
}

function drawMountains(
  ctx: CanvasRenderingContext2D,
  w: number,
  h: number,
  baseYRatio: number,
  ampRatio: number,
  seed: number,
  fill: string,
  driftX = 0
) {
  ctx.fillStyle = fill;
  ctx.beginPath();
  ctx.moveTo(0, h);
  const steps = 28;
  for (let i = 0; i <= steps; i++) {
    const nx = i / steps;
    const px = nx * w;
    const n1 = Math.sin(nx * 6.5 + seed + driftX) * 0.5;
    const n2 = Math.sin(nx * 14.3 + seed * 1.9 + driftX * 1.3) * 0.3;
    const n3 = Math.cos(nx * 27.0 + seed * 2.7) * 0.2;
    const py = h * baseYRatio - Math.abs(n1 + n2 + n3) * h * ampRatio;
    ctx.lineTo(px, py);
  }
  ctx.lineTo(w, h);
  ctx.closePath();
  ctx.fill();
}

function drawToriiGate(
  ctx: CanvasRenderingContext2D,
  cx: number,
  baseY: number,
  scale: number,
  color: string,
  glowColor?: string
) {
  ctx.save();
  if (glowColor) {
    ctx.shadowColor = glowColor;
    ctx.shadowBlur = 18 * scale;
  }
  ctx.fillStyle = color;
  const pillarW = 7 * scale;
  const pillarH = 74 * scale;
  const span = 54 * scale;

  ctx.fillRect(cx - span * 0.5 - pillarW * 0.5, baseY - pillarH, pillarW, pillarH);
  ctx.fillRect(cx + span * 0.5 - pillarW * 0.5, baseY - pillarH, pillarW, pillarH);
  ctx.fillRect(cx - span * 0.72, baseY - pillarH * 0.74, span * 1.44, 5.5 * scale);
  ctx.fillRect(cx - 4 * scale, baseY - pillarH * 0.94, 8 * scale, 13 * scale);

  ctx.beginPath();
  ctx.moveTo(cx - span * 0.92, baseY - pillarH * 1.03);
  ctx.quadraticCurveTo(cx, baseY - pillarH * 0.9, cx + span * 0.92, baseY - pillarH * 1.03);
  ctx.lineTo(cx + span * 0.84, baseY - pillarH * 0.92);
  ctx.quadraticCurveTo(cx, baseY - pillarH * 0.83, cx - span * 0.84, baseY - pillarH * 0.92);
  ctx.closePath();
  ctx.fill();
  ctx.restore();
}

function drawDriftingMist(
  ctx: CanvasRenderingContext2D,
  w: number,
  h: number,
  t: number,
  yRatio: number,
  color: string,
  bands = 4
) {
  for (let i = 0; i < bands; i++) {
    const speed = 0.04 + i * 0.015;
    const x = ((t * speed * w + i * 0.31 * w) % (w * 1.4)) - w * 0.2;
    const y = h * (yRatio + i * 0.04);
    const rx = w * (0.28 + (i % 2) * 0.12);
    const ry = h * 0.055;
    const g = ctx.createRadialGradient(x, y, 0, x, y, rx);
    g.addColorStop(0, color);
    g.addColorStop(1, 'rgba(0,0,0,0)');
    ctx.fillStyle = g;
    ctx.beginPath();
    ctx.ellipse(x, y, rx, ry, 0, 0, Math.PI * 2);
    ctx.fill();
  }
}

function drawRain(
  ctx: CanvasRenderingContext2D,
  w: number,
  h: number,
  t: number,
  count: number,
  color: string,
  slant = -0.18,
  speed = 1.35
) {
  ctx.strokeStyle = color;
  ctx.lineWidth = 1.1;
  ctx.beginPath();
  for (let i = 0; i < count; i++) {
    const seed = i * 3.71;
    const dropLen = 14 + hash01(seed + 1) * 22;
    const fall = (t * speed * (0.8 + hash01(seed + 2) * 0.5) + hash01(seed + 3)) % 1.15;
    const y = fall * h - 20;
    const x = (hash01(seed) * w + fall * slant * h + w * 2) % w;
    ctx.moveTo(x, y);
    ctx.lineTo(x + slant * dropLen, y + dropLen);
  }
  ctx.stroke();
}

function drawSakuraPetals(
  ctx: CanvasRenderingContext2D,
  w: number,
  h: number,
  t: number,
  count: number,
  colorA = 'rgba(255, 182, 213, 0.85)',
  colorB = 'rgba(244, 114, 182, 0.72)'
) {
  for (let i = 0; i < count; i++) {
    const s = i * 5.17;
    const sp = 0.08 + hash01(s) * 0.11;
    const prog = (t * sp + hash01(s + 1)) % 1.12;
    const x =
      ((hash01(s + 2) * w + t * (28 + hash01(s + 3) * 38) + Math.sin(t * 2.1 + i) * 24) %
        (w + 40)) -
      20;
    const y = prog * (h + 30) - 15;
    const size = 3.2 + hash01(s + 4) * 4.5;
    const rot = t * (1.4 + hash01(s + 5) * 1.8) + i;

    ctx.save();
    ctx.translate(x, y);
    ctx.rotate(rot);
    ctx.fillStyle = i % 2 === 0 ? colorA : colorB;
    ctx.beginPath();
    ctx.ellipse(0, 0, size, size * 0.52, 0, 0, Math.PI * 2);
    ctx.fill();
    ctx.restore();
  }
}

function drawRisingEmbers(
  ctx: CanvasRenderingContext2D,
  w: number,
  h: number,
  t: number,
  count: number,
  colors: string[]
) {
  for (let i = 0; i < count; i++) {
    const s = i * 4.33;
    const prog = (t * (0.14 + hash01(s) * 0.24) + hash01(s + 1)) % 1.05;
    const y = h - prog * h * 1.05;
    const x =
      (hash01(s + 2) * w + Math.sin(t * 2.5 + i * 1.7) * (12 + hash01(s + 3) * 26) + w) % w;
    const r = 1.1 + hash01(s + 4) * 2.4;
    const alpha = Math.sin(prog * Math.PI);
    ctx.save();
    ctx.globalAlpha = Math.max(0, alpha * 0.92);
    ctx.fillStyle = colors[i % colors.length];
    ctx.shadowColor = colors[i % colors.length];
    ctx.shadowBlur = 8;
    ctx.beginPath();
    ctx.arc(x, y, r, 0, Math.PI * 2);
    ctx.fill();
    ctx.restore();
  }
}

function drawWaterReflection(
  ctx: CanvasRenderingContext2D,
  w: number,
  h: number,
  t: number,
  horizonRatio: number,
  baseColor: string,
  shimmerColor: string
) {
  const hy = h * horizonRatio;
  ctx.fillStyle = baseColor;
  ctx.fillRect(0, hy, w, h - hy);

  for (let i = 0; i < 24; i++) {
    const y = hy + ((i + 0.5) / 24) * (h - hy);
    const waveW = w * (0.12 + hash01(i * 7.1) * 0.22);
    const cx =
      w * 0.5 +
      Math.sin(t * (1.2 + (i % 4) * 0.3) + i * 0.9) * w * (0.04 + (i / 24) * 0.16);
    ctx.fillStyle = shimmerColor;
    ctx.fillRect(cx - waveW * 0.5, y, waveW, 1.5);
  }
}

export function renderLiveScene(
  ctx: CanvasRenderingContext2D,
  sceneId: LiveSceneId,
  w: number,
  h: number,
  t: number
): void {
  ctx.save();
  switch (sceneId) {
    case 'sakura-wind-temple': {
      drawSkyGradient(ctx, w, h, [
        [0, '#130926'],
        [0.52, '#2d144b'],
        [1, '#582256'],
      ]);
      drawStars(ctx, w, h, t, 55, 0.55);
      const moonGrad = ctx.createRadialGradient(w * 0.74, h * 0.24, 6, w * 0.74, h * 0.24, h * 0.16);
      moonGrad.addColorStop(0, '#fff5f8');
      moonGrad.addColorStop(0.55, 'rgba(255, 208, 232, 0.85)');
      moonGrad.addColorStop(1, 'rgba(255, 160, 210, 0)');
      ctx.fillStyle = moonGrad;
      ctx.beginPath();
      ctx.arc(w * 0.74, h * 0.24, h * 0.16, 0, Math.PI * 2);
      ctx.fill();

      drawMountains(ctx, w, h, 0.72, 0.2, 2.1, '#1e0e33');
      drawMountains(ctx, w, h, 0.77, 0.12, 4.8, '#130822');
      drawWaterReflection(ctx, w, h, t, 0.75, '#120720', 'rgba(244, 152, 202, 0.22)');
      drawToriiGate(ctx, w * 0.28, h * 0.76, h / 460, '#fb7185', 'rgba(251, 113, 133, 0.45)');
      drawDriftingMist(ctx, w, h, t, 0.68, 'rgba(244, 180, 220, 0.13)');
      drawSakuraPetals(ctx, w, h, t, 54);
      break;
    }

    case 'aurora-borealis-fjord': {
      drawSkyGradient(ctx, w, h, [
        [0, '#030816'],
        [0.5, '#071b2d'],
        [1, '#0c2d3d'],
      ]);
      drawStars(ctx, w, h, t, 85, 0.65);
      for (let band = 0; band < 4; band++) {
        ctx.save();
        ctx.globalCompositeOperation = 'screen';
        const grad = ctx.createLinearGradient(0, h * 0.08, 0, h * 0.58);
        if (band % 2 === 0) {
          grad.addColorStop(0, 'rgba(16, 185, 129, 0)');
          grad.addColorStop(0.5, 'rgba(52, 211, 153, 0.36)');
          grad.addColorStop(1, 'rgba(139, 92, 246, 0)');
        } else {
          grad.addColorStop(0, 'rgba(167, 139, 250, 0)');
          grad.addColorStop(0.5, 'rgba(168, 85, 247, 0.32)');
          grad.addColorStop(1, 'rgba(45, 212, 191, 0)');
        }
        ctx.fillStyle = grad;
        ctx.beginPath();
        ctx.moveTo(0, h * 0.65);
        for (let i = 0; i <= 32; i++) {
          const nx = i / 32;
          const x = nx * w;
          const y =
            h * (0.24 + band * 0.05) +
            Math.sin(nx * 6 + t * (0.6 + band * 0.15) + band) * h * 0.07 +
            Math.cos(nx * 12 - t * 0.45) * h * 0.03;
          ctx.lineTo(x, y);
        }
        ctx.lineTo(w, h * 0.65);
        ctx.closePath();
        ctx.fill();
        ctx.restore();
      }
      drawMountains(ctx, w, h, 0.72, 0.23, 7.2, '#06101f');
      drawWaterReflection(ctx, w, h, t, 0.72, '#040b16', 'rgba(52, 211, 153, 0.22)');
      break;
    }

    case 'enchanted-firefly-woods': {
      drawSkyGradient(ctx, w, h, [
        [0, '#041214'],
        [0.55, '#0b2523'],
        [1, '#071717'],
      ]);
      ctx.save();
      ctx.globalCompositeOperation = 'screen';
      for (let i = 0; i < 4; i++) {
        const bx = w * (0.18 + i * 0.22) + Math.sin(t * 0.4 + i) * 24;
        const beam = ctx.createLinearGradient(bx, 0, bx + w * 0.12, h);
        beam.addColorStop(0, 'rgba(167, 243, 208, 0.13)');
        beam.addColorStop(1, 'rgba(16, 185, 129, 0)');
        ctx.fillStyle = beam;
        ctx.beginPath();
        ctx.moveTo(bx - w * 0.04, 0);
        ctx.lineTo(bx + w * 0.05, 0);
        ctx.lineTo(bx + w * 0.22, h);
        ctx.lineTo(bx + w * 0.02, h);
        ctx.closePath();
        ctx.fill();
      }
      ctx.restore();

      ctx.fillStyle = '#030b0c';
      for (let i = 0; i < 11; i++) {
        const tx = (hash01(i * 6.3) * 0.94 + 0.03) * w;
        const tw = 10 + hash01(i * 2.1) * 22;
        ctx.fillRect(tx, 0, tw, h);
      }
      drawDriftingMist(ctx, w, h, t, 0.8, 'rgba(110, 231, 183, 0.11)');

      for (let i = 0; i < 48; i++) {
        const fx = (hash01(i * 9.1) * w + Math.sin(t * 0.7 + i * 2.3) * 35 + w) % w;
        const fy = (hash01(i * 5.7) * h * 0.88 + Math.cos(t * 0.9 + i * 1.4) * 26 + h) % h;
        const pulse = 0.2 + 0.8 * Math.pow(0.5 + 0.5 * Math.sin(t * (1.8 + hash01(i) * 2) + i), 2);
        const r = 1.6 + hash01(i + 2) * 2.4;
        const glow = ctx.createRadialGradient(fx, fy, 0, fx, fy, r * 6);
        glow.addColorStop(0, `rgba(253, 224, 71, ${pulse.toFixed(2)})`);
        glow.addColorStop(1, 'rgba(250, 204, 21, 0)');
        ctx.fillStyle = glow;
        ctx.beginPath();
        ctx.arc(fx, fy, r * 6, 0, Math.PI * 2);
        ctx.fill();
      }
      break;
    }

    case 'golden-koi-lotus': {
      drawSkyGradient(ctx, w, h, [
        [0, '#071c26'],
        [0.5, '#0a2b36'],
        [1, '#061822'],
      ]);
      ctx.save();
      ctx.globalCompositeOperation = 'screen';
      for (let i = 0; i < 16; i++) {
        const cx = (hash01(i * 4.1) * w + Math.sin(t * 0.5 + i) * 30 + w) % w;
        const cy = (hash01(i * 8.3) * h + Math.cos(t * 0.4 + i) * 24 + h) % h;
        const r = (45 + hash01(i + 5) * 70) * (w / 640);
        const g = ctx.createRadialGradient(cx, cy, 0, cx, cy, r);
        g.addColorStop(0, 'rgba(56, 189, 248, 0.08)');
        g.addColorStop(1, 'rgba(14, 165, 233, 0)');
        ctx.fillStyle = g;
        ctx.beginPath();
        ctx.arc(cx, cy, r, 0, Math.PI * 2);
        ctx.fill();
      }
      ctx.restore();

      for (let i = 0; i < 5; i++) {
        const rp = (t * 0.25 + i * 0.2) % 1;
        const rx = hash01(i * 11.3 + 2) * w;
        const ry = hash01(i * 6.7 + 4) * h;
        ctx.strokeStyle = `rgba(186, 230, 253, ${((1 - rp) * 0.35).toFixed(2)})`;
        ctx.lineWidth = 1.5;
        ctx.beginPath();
        ctx.arc(rx, ry, 8 + rp * 65 * (w / 640), 0, Math.PI * 2);
        ctx.stroke();
      }

      for (let k = 0; k < 6; k++) {
        const orbitR = Math.min(w, h) * (0.16 + (k % 3) * 0.11);
        const ang = t * (0.35 + (k % 2) * 0.18) * (k % 2 === 0 ? 1 : -1) + k * 1.1;
        const cx = w * (0.32 + (k % 3) * 0.18) + Math.cos(ang) * orbitR;
        const cy = h * 0.5 + Math.sin(ang * 1.15) * orbitR * 0.62;
        const heading = ang + (k % 2 === 0 ? Math.PI * 0.5 : -Math.PI * 0.5);
        const sc = (w / 640) * (0.9 + (k % 3) * 0.2);

        ctx.save();
        ctx.translate(cx, cy);
        ctx.rotate(heading);
        ctx.fillStyle = k % 2 === 0 ? '#fb923c' : '#f8fafc';
        ctx.shadowColor = k % 2 === 0 ? 'rgba(251, 146, 60, 0.45)' : 'rgba(248, 250, 252, 0.3)';
        ctx.shadowBlur = 10;
        for (let seg = 0; seg < 6; seg++) {
          const sx = -seg * 7 * sc;
          const sy = Math.sin(t * 7 + k + seg * 0.7) * (seg * 1.1) * sc;
          const sr = (9 - seg * 1.25) * sc;
          ctx.beginPath();
          ctx.ellipse(sx, sy, sr, sr * 0.65, 0, 0, Math.PI * 2);
          ctx.fill();
        }
        ctx.restore();
      }

      for (let i = 0; i < 6; i++) {
        const lx = hash01(i * 13.7) * w + Math.sin(t * 0.4 + i) * 6;
        const ly = hash01(i * 9.3) * h + Math.cos(t * 0.35 + i) * 4;
        const lr = (16 + hash01(i + 8) * 14) * (w / 640);
        ctx.fillStyle = '#14532d';
        ctx.beginPath();
        ctx.moveTo(lx, ly);
        ctx.arc(lx, ly, lr, 0.35 + i, Math.PI * 2 - 0.35 + i);
        ctx.closePath();
        ctx.fill();
      }
      break;
    }

    case 'monsoon-lightning-peaks': {
      const flash = Math.pow(Math.max(0, Math.sin(t * 3.1) * Math.sin(t * 7.7)), 14);
      drawSkyGradient(ctx, w, h, [
        [0, flash > 0.25 ? '#2e1a52' : '#090714'],
        [0.6, flash > 0.25 ? '#4c2882' : '#181030'],
        [1, '#0c0818'],
      ]);
      if (flash > 0.3) {
        ctx.strokeStyle = `rgba(216, 180, 254, ${flash.toFixed(2)})`;
        ctx.lineWidth = 2.2;
        ctx.beginPath();
        let lx = w * (0.25 + (Math.floor(t) % 3) * 0.25);
        let ly = 0;
        ctx.moveTo(lx, ly);
        for (let s = 0; s < 6; s++) {
          lx += (hash01(s + Math.floor(t * 2)) - 0.5) * 46;
          ly += h * 0.11;
          ctx.lineTo(lx, ly);
        }
        ctx.stroke();
      }
      drawMountains(ctx, w, h, 0.78, 0.26, 3.2, '#0b0716');
      drawMountains(ctx, w, h, 0.86, 0.16, 8.1, '#05030b');
      drawDriftingMist(ctx, w, h, t, 0.72, 'rgba(139, 92, 246, 0.14)');
      drawRain(ctx, w, h, t, 120, 'rgba(196, 181, 253, 0.32)', -0.24, 1.75);
      break;
    }

    case 'bioluminescent-tide': {
      drawSkyGradient(ctx, w, h, [
        [0, '#030616'],
        [0.52, '#07152e'],
        [1, '#041221'],
      ]);
      drawStars(ctx, w, h, t, 75, 0.56);
      for (let layer = 0; layer < 5; layer++) {
        const baseY = h * (0.56 + layer * 0.085);
        ctx.beginPath();
        ctx.moveTo(0, h);
        for (let i = 0; i <= 36; i++) {
          const nx = i / 36;
          const x = nx * w;
          const wave =
            Math.sin(nx * 7 + t * (1.1 + layer * 0.22) + layer * 1.4) * h * 0.025 +
            Math.cos(nx * 14 - t * 0.9 + layer) * h * 0.012;
          ctx.lineTo(x, baseY + wave);
        }
        ctx.lineTo(w, h);
        ctx.closePath();
        ctx.fillStyle = `rgba(6, ${26 + layer * 8}, ${48 + layer * 12}, 0.92)`;
        ctx.fill();
        ctx.strokeStyle = `rgba(34, 211, 238, ${(0.25 + layer * 0.12).toFixed(2)})`;
        ctx.lineWidth = 2;
        ctx.stroke();
      }
      break;
    }

    case 'shinkansen-neon-dusk': {
      drawSkyGradient(ctx, w, h, [
        [0, '#130b33'],
        [0.45, '#4c1d68'],
        [0.78, '#be185d'],
        [1, '#1e1036'],
      ]);
      drawStars(ctx, w, h, t, 45, 0.42);
      for (let i = 0; i < 24; i++) {
        const bw = w / 22;
        const bx = i * (w / 23);
        const bh = h * (0.14 + hash01(i * 4.7) * 0.24);
        const by = h * 0.72 - bh;
        ctx.fillStyle = '#120926';
        ctx.fillRect(bx, by, bw * 0.9, bh);
        for (let wy = by + 8; wy < h * 0.7 - 8; wy += 9) {
          for (let wx = bx + 4; wx < bx + bw * 0.8 - 4; wx += 7) {
            if (hash01(wx * 0.3 + wy * 0.7) > 0.55) {
              ctx.fillStyle =
                hash01(wx + wy + Math.floor(t * 0.5)) > 0.75
                  ? 'rgba(253, 224, 71, 0.75)'
                  : 'rgba(196, 181, 253, 0.4)';
              ctx.fillRect(wx, wy, 3, 4);
            }
          }
        }
      }
      ctx.fillStyle = '#090414';
      ctx.fillRect(0, h * 0.72, w, h * 0.04);

      const trainW = w * 0.52;
      const trainX = ((t * w * 0.36) % (w + trainW * 1.4)) - trainW;
      const trainY = h * 0.675;
      ctx.fillStyle = '#1e133b';
      ctx.fillRect(trainX, trainY, trainW, h * 0.045);
      ctx.fillStyle = '#fde68a';
      for (let win = 10; win < trainW - 14; win += 16) {
        ctx.fillRect(trainX + win, trainY + h * 0.012, 10, h * 0.018);
      }
      const headG = ctx.createLinearGradient(trainX + trainW, trainY, trainX + trainW + 90, trainY);
      headG.addColorStop(0, 'rgba(254, 240, 138, 0.75)');
      headG.addColorStop(1, 'rgba(254, 240, 138, 0)');
      ctx.fillStyle = headG;
      ctx.fillRect(trainX + trainW, trainY + 2, 90, h * 0.02);
      drawWaterReflection(ctx, w, h, t, 0.76, '#0d061c', 'rgba(244, 114, 182, 0.25)');
      break;
    }

    case 'sky-lantern-festival': {
      drawSkyGradient(ctx, w, h, [
        [0, '#07061a'],
        [0.65, '#19113b'],
        [1, '#0b081f'],
      ]);
      drawStars(ctx, w, h, t, 75, 0.65);
      drawMountains(ctx, w, h, 0.78, 0.14, 5.5, '#090617');
      drawWaterReflection(ctx, w, h, t, 0.78, '#070514', 'rgba(251, 191, 36, 0.24)');

      for (let i = 0; i < 36; i++) {
        const s = i * 6.31;
        const speed = 0.055 + hash01(s) * 0.08;
        const prog = (t * speed + hash01(s + 1)) % 1.15;
        const y = h * 0.8 - prog * h * 0.86;
        const x = (hash01(s + 2) * w + Math.sin(t * 0.8 + i) * 16 + w) % w;
        const depth = 0.45 + hash01(s + 3) * 0.9;
        const lw = 9 * depth * (w / 640);
        const lh = 13 * depth * (w / 640);

        const glow = ctx.createRadialGradient(x, y, 1, x, y, lw * 2.8);
        glow.addColorStop(0, 'rgba(253, 224, 71, 0.48)');
        glow.addColorStop(1, 'rgba(249, 115, 22, 0)');
        ctx.fillStyle = glow;
        ctx.beginPath();
        ctx.arc(x, y, lw * 2.8, 0, Math.PI * 2);
        ctx.fill();

        ctx.fillStyle = '#fb923c';
        ctx.fillRect(x - lw * 0.5, y - lh * 0.5, lw, lh);
        ctx.fillStyle = '#fef08a';
        ctx.fillRect(x - lw * 0.28, y - lh * 0.1, lw * 0.56, lh * 0.5);
      }
      break;
    }

    case 'comet-over-fuji': {
      drawSkyGradient(ctx, w, h, [
        [0, '#0b1033'],
        [0.45, '#3b1969'],
        [0.72, '#a21caf'],
        [0.82, '#fb7185'],
        [1, '#120826'],
      ]);
      drawStars(ctx, w, h, t, 85, 0.6);

      const cp = (t * 0.12) % 1.3;
      const cx = w * (0.85 - cp * 0.65);
      const cy = h * (0.1 + cp * 0.28);
      ctx.save();
      ctx.globalCompositeOperation = 'screen';
      for (let tail = 0; tail < 2; tail++) {
        const tx = cx + w * (0.28 + tail * 0.06);
        const ty = cy - h * (0.16 + tail * 0.08);
        const cg = ctx.createLinearGradient(cx, cy, tx, ty);
        cg.addColorStop(0, 'rgba(224, 242, 254, 0.95)');
        cg.addColorStop(0.45, tail === 0 ? 'rgba(125, 211, 252, 0.5)' : 'rgba(244, 114, 182, 0.45)');
        cg.addColorStop(1, 'rgba(0,0,0,0)');
        ctx.strokeStyle = cg;
        ctx.lineWidth = tail === 0 ? 5 : 3;
        ctx.beginPath();
        ctx.moveTo(cx, cy);
        ctx.lineTo(tx, ty);
        ctx.stroke();
      }
      ctx.fillStyle = '#ffffff';
      ctx.shadowColor = '#7dd3fc';
      ctx.shadowBlur = 18;
      ctx.beginPath();
      ctx.arc(cx, cy, 4.5, 0, Math.PI * 2);
      ctx.fill();
      ctx.restore();

      ctx.fillStyle = '#120926';
      ctx.beginPath();
      ctx.moveTo(w * 0.14, h * 0.76);
      ctx.quadraticCurveTo(w * 0.42, h * 0.68, w * 0.46, h * 0.45);
      ctx.lineTo(w * 0.54, h * 0.45);
      ctx.quadraticCurveTo(w * 0.58, h * 0.68, w * 0.86, h * 0.76);
      ctx.closePath();
      ctx.fill();
      drawWaterReflection(ctx, w, h, t, 0.76, '#0e0720', 'rgba(244, 114, 182, 0.25)');
      break;
    }

    case 'rooftop-rain-nostalgia': {
      drawSkyGradient(ctx, w, h, [
        [0, '#0f172a'],
        [0.55, '#1e1b4b'],
        [1, '#0c0a1d'],
      ]);
      ctx.strokeStyle = '#312e81';
      ctx.lineWidth = 2;
      ctx.beginPath();
      ctx.moveTo(w * 0.72, h * 0.7);
      ctx.lineTo(w * 0.74, h * 0.26);
      ctx.lineTo(w * 0.76, h * 0.7);
      ctx.stroke();
      const beacon = 0.2 + 0.8 * Math.max(0, Math.sin(t * 2.6));
      ctx.fillStyle = `rgba(244, 63, 94, ${beacon.toFixed(2)})`;
      ctx.beginPath();
      ctx.arc(w * 0.74, h * 0.26, 3.5, 0, Math.PI * 2);
      ctx.fill();

      for (let i = 0; i < 22; i++) {
        const bx = hash01(i * 4.4) * w;
        const by = h * (0.58 + hash01(i * 2.2) * 0.22);
        const br = 6 + hash01(i * 9.1) * 14;
        ctx.fillStyle =
          i % 3 === 0 ? 'rgba(251, 191, 36, 0.18)' : 'rgba(167, 139, 250, 0.18)';
        ctx.beginPath();
        ctx.arc(bx, by, br, 0, Math.PI * 2);
        ctx.fill();
      }
      ctx.fillStyle = '#070512';
      ctx.fillRect(0, h * 0.84, w, h * 0.16);
      ctx.fillRect(0, h * 0.76, w, 4);
      for (let x = 20; x < w; x += 64) {
        ctx.fillRect(x, h * 0.76, 4, h * 0.08);
      }
      drawRain(ctx, w, h, t, 135, 'rgba(165, 180, 252, 0.36)', -0.14, 1.5);
      break;
    }

    case 'spirited-bathhouse-mist': {
      drawSkyGradient(ctx, w, h, [
        [0, '#0c081a'],
        [0.6, '#2a122e'],
        [1, '#12081a'],
      ]);
      drawStars(ctx, w, h, t, 48, 0.5);
      drawWaterReflection(ctx, w, h, t, 0.72, '#0b0614', 'rgba(251, 146, 60, 0.3)');

      ctx.strokeStyle = '#991b1b';
      ctx.lineWidth = 10 * (h / 460);
      ctx.beginPath();
      ctx.moveTo(w * 0.08, h * 0.74);
      ctx.quadraticCurveTo(w * 0.5, h * 0.56, w * 0.92, h * 0.74);
      ctx.stroke();

      for (let i = 0; i < 7; i++) {
        const u = (i + 1) / 8;
        const lx = w * (0.1 + u * 0.8);
        const ly = h * (0.68 - Math.sin(u * Math.PI) * 0.09);
        const sway = Math.sin(t * 2 + i) * 3;
        ctx.fillStyle = '#fbbf24';
        ctx.shadowColor = '#f97316';
        ctx.shadowBlur = 14;
        ctx.beginPath();
        ctx.arc(lx + sway, ly + 8, 4.5, 0, Math.PI * 2);
        ctx.fill();
        ctx.shadowBlur = 0;
      }
      drawDriftingMist(ctx, w, h, t, 0.67, 'rgba(253, 186, 116, 0.14)', 5);
      break;
    }

    case 'starlight-shrine-steps': {
      drawSkyGradient(ctx, w, h, [
        [0, '#040514'],
        [0.55, '#1b1145'],
        [1, '#09061a'],
      ]);
      ctx.save();
      ctx.translate(w * 0.5, h * 0.32);
      ctx.rotate(-0.35);
      const mw = ctx.createLinearGradient(-w, 0, w, 0);
      mw.addColorStop(0, 'rgba(139, 92, 246, 0)');
      mw.addColorStop(0.5, 'rgba(167, 139, 250, 0.22)');
      mw.addColorStop(1, 'rgba(56, 189, 248, 0)');
      ctx.fillStyle = mw;
      ctx.fillRect(-w, -h * 0.12, w * 2, h * 0.24);
      ctx.restore();

      drawStars(ctx, w, h, t, 110, 0.72);
      drawMountains(ctx, w, h, 0.78, 0.22, 6.2, '#0a071d');
      drawToriiGate(ctx, w * 0.5, h * 0.78, h / 380, '#a855f7', 'rgba(168, 85, 247, 0.55)');
      drawRisingEmbers(ctx, w, h, t, 28, ['#c4b5fd', '#67e8f9', '#f0abfc']);
      break;
    }

    case 'ronin-blood-moon': {
      drawSkyGradient(ctx, w, h, [
        [0, '#120309'],
        [0.55, '#3b0714'],
        [1, '#12040a'],
      ]);
      const moonR = Math.min(w, h) * 0.24;
      const mg = ctx.createRadialGradient(w * 0.5, h * 0.42, moonR * 0.2, w * 0.5, h * 0.42, moonR * 1.45);
      mg.addColorStop(0, '#fecdd3');
      mg.addColorStop(0.55, '#e11d48');
      mg.addColorStop(0.7, 'rgba(225, 29, 72, 0.35)');
      mg.addColorStop(1, 'rgba(225, 29, 72, 0)');
      ctx.fillStyle = mg;
      ctx.beginPath();
      ctx.arc(w * 0.5, h * 0.42, moonR * 1.45, 0, Math.PI * 2);
      ctx.fill();

      drawMountains(ctx, w, h, 0.82, 0.16, 1.4, '#0c0307');

      const rx = w * 0.5;
      const ry = h * 0.74;
      const sc = h / 460;
      ctx.fillStyle = '#050103';
      ctx.beginPath();
      ctx.moveTo(rx - 22 * sc, ry - 48 * sc);
      ctx.lineTo(rx, ry - 60 * sc);
      ctx.lineTo(rx + 22 * sc, ry - 48 * sc);
      ctx.closePath();
      ctx.fill();
      ctx.beginPath();
      ctx.moveTo(rx - 14 * sc, ry - 46 * sc);
      ctx.lineTo(rx + 14 * sc, ry - 46 * sc);
      ctx.lineTo(rx + 22 * sc, ry + 12 * sc);
      ctx.lineTo(rx - 20 * sc, ry + 12 * sc);
      ctx.closePath();
      ctx.fill();
      ctx.strokeStyle = '#050103';
      ctx.lineWidth = 3 * sc;
      ctx.beginPath();
      ctx.moveTo(rx - 24 * sc, ry - 22 * sc);
      ctx.lineTo(rx + 30 * sc, ry - 8 * sc);
      ctx.stroke();

      drawDriftingMist(ctx, w, h, t, 0.72, 'rgba(244, 63, 94, 0.14)', 4);
      drawRisingEmbers(ctx, w, h, t, 42, ['#fb7185', '#f43f5e', '#fda4af']);
      break;
    }

    case 'katana-forge-embers': {
      drawSkyGradient(ctx, w, h, [
        [0, '#090407'],
        [0.65, '#260a0d'],
        [1, '#451209'],
      ]);
      const fg = ctx.createRadialGradient(w * 0.5, h * 0.95, 10, w * 0.5, h * 0.95, w * 0.48);
      fg.addColorStop(0, 'rgba(253, 186, 116, 0.65)');
      fg.addColorStop(0.5, 'rgba(234, 88, 12, 0.25)');
      fg.addColorStop(1, 'rgba(0,0,0,0)');
      ctx.fillStyle = fg;
      ctx.fillRect(0, h * 0.4, w, h * 0.6);

      ctx.save();
      ctx.translate(w * 0.5, h * 0.52);
      ctx.rotate(-0.22);
      ctx.fillStyle = '#0d0608';
      ctx.fillRect(-w * 0.32, -5, w * 0.64, 9);
      ctx.strokeStyle = 'rgba(251, 146, 60, 0.85)';
      ctx.lineWidth = 1.6;
      ctx.beginPath();
      ctx.moveTo(-w * 0.32, -5);
      ctx.lineTo(w * 0.32, -5);
      ctx.stroke();
      ctx.restore();
      drawRisingEmbers(ctx, w, h, t, 75, ['#fed7aa', '#fb923c', '#f97316', '#ef4444']);
      break;
    }

    case 'bamboo-duel-mist': {
      drawSkyGradient(ctx, w, h, [
        [0, '#031214'],
        [0.55, '#092b2e'],
        [1, '#041416'],
      ]);
      ctx.save();
      ctx.globalCompositeOperation = 'screen';
      for (let i = 0; i < 3; i++) {
        const bx = w * (0.25 + i * 0.24) + Math.sin(t * 0.3 + i) * 14;
        const g = ctx.createLinearGradient(bx, 0, bx + 90, h);
        g.addColorStop(0, 'rgba(204, 251, 241, 0.16)');
        g.addColorStop(1, 'rgba(20, 184, 166, 0)');
        ctx.fillStyle = g;
        ctx.beginPath();
        ctx.moveTo(bx, 0);
        ctx.lineTo(bx + 70, 0);
        ctx.lineTo(bx + 170, h);
        ctx.lineTo(bx + 40, h);
        ctx.closePath();
        ctx.fill();
      }
      ctx.restore();

      for (let i = 0; i < 16; i++) {
        const bx = (i / 15) * w * 0.96 + w * 0.02;
        const sway = Math.sin(t * 1.1 + i * 0.8) * 12;
        const bw = 5 + (i % 3) * 3;
        ctx.strokeStyle = i % 2 === 0 ? '#051c1f' : '#0a2e30';
        ctx.lineWidth = bw;
        ctx.beginPath();
        ctx.moveTo(bx, h);
        ctx.quadraticCurveTo(bx + sway * 0.4, h * 0.5, bx + sway, 0);
        ctx.stroke();
      }
      drawDriftingMist(ctx, w, h, t, 0.72, 'rgba(94, 234, 212, 0.14)', 5);
      drawSakuraPetals(ctx, w, h, t, 28, 'rgba(94, 234, 212, 0.7)', 'rgba(45, 212, 191, 0.55)');
      break;
    }

    case 'ashina-snowfall-shrine': {
      drawSkyGradient(ctx, w, h, [
        [0, '#090e1c'],
        [0.6, '#162038'],
        [1, '#0b1120'],
      ]);
      drawMountains(ctx, w, h, 0.78, 0.24, 9.1, '#0b1224');
      drawToriiGate(ctx, w * 0.5, h * 0.82, h / 420, '#1e293b');

      const glow = ctx.createRadialGradient(w * 0.34, h * 0.78, 2, w * 0.34, h * 0.78, 52);
      glow.addColorStop(0, `rgba(251, 146, 60, ${(0.55 + Math.sin(t * 6) * 0.12).toFixed(2)})`);
      glow.addColorStop(1, 'rgba(251, 146, 60, 0)');
      ctx.fillStyle = glow;
      ctx.beginPath();
      ctx.arc(w * 0.34, h * 0.78, 52, 0, Math.PI * 2);
      ctx.fill();

      for (let i = 0; i < 90; i++) {
        const s = i * 3.19;
        const p = (t * (0.14 + hash01(s) * 0.16) + hash01(s + 1)) % 1.05;
        const x = (hash01(s + 2) * w + t * 48 + Math.sin(t * 2 + i) * 14) % w;
        const y = p * h;
        const r = 1 + hash01(s + 3) * 2.2;
        ctx.fillStyle = `rgba(226, 232, 240, ${(0.4 + hash01(s + 4) * 0.5).toFixed(2)})`;
        ctx.beginPath();
        ctx.arc(x, y, r, 0, Math.PI * 2);
        ctx.fill();
      }
      break;
    }

    case 'crimson-eclipse-bushido': {
      drawSkyGradient(ctx, w, h, [
        [0, '#09030e'],
        [0.55, '#2b0924'],
        [1, '#09030d'],
      ]);
      const ex = w * 0.5;
      const ey = h * 0.42;
      const er = Math.min(w, h) * 0.17;
      const flare = 1 + Math.sin(t * 2.2) * 0.06;
      const cg = ctx.createRadialGradient(ex, ey, er * 0.9, ex, ey, er * 2.2 * flare);
      cg.addColorStop(0, '#fb7185');
      cg.addColorStop(0.35, 'rgba(192, 38, 211, 0.45)');
      cg.addColorStop(1, 'rgba(0,0,0,0)');
      ctx.fillStyle = cg;
      ctx.beginPath();
      ctx.arc(ex, ey, er * 2.2 * flare, 0, Math.PI * 2);
      ctx.fill();

      ctx.fillStyle = '#050108';
      ctx.beginPath();
      ctx.arc(ex, ey, er, 0, Math.PI * 2);
      ctx.fill();

      drawMountains(ctx, w, h, 0.84, 0.18, 4.1, '#07020a');
      drawSakuraPetals(ctx, w, h, t, 40, 'rgba(244, 63, 94, 0.85)', 'rgba(192, 132, 252, 0.65)');
      break;
    }

    case 'liquid-velvet-horizon': {
      drawSkyGradient(ctx, w, h, [
        [0, '#090514'],
        [0.5, '#190b33'],
        [1, '#0a0517'],
      ]);
      const colors = [
        'rgba(168, 85, 247, 0.45)',
        'rgba(236, 72, 153, 0.35)',
        'rgba(99, 102, 241, 0.42)',
        'rgba(192, 132, 252, 0.32)',
      ];
      for (let r = 0; r < 4; r++) {
        ctx.save();
        ctx.globalCompositeOperation = 'screen';
        ctx.fillStyle = colors[r];
        ctx.beginPath();
        ctx.moveTo(0, h);
        for (let i = 0; i <= 32; i++) {
          const nx = i / 32;
          const x = nx * w;
          const y =
            h * (0.36 + r * 0.1) +
            Math.sin(nx * 5 + t * (0.75 + r * 0.15) + r * 1.3) * h * 0.1 +
            Math.cos(nx * 9 - t * 0.5 + r) * h * 0.04;
          ctx.lineTo(x, y);
        }
        ctx.lineTo(w, h);
        ctx.closePath();
        ctx.fill();
        ctx.restore();
      }
      break;
    }

    case 'synthwave-outrun-1984': {
      drawSkyGradient(ctx, w, h, [
        [0, '#08041c'],
        [0.45, '#2b0b4d'],
        [0.62, '#9d174d'],
        [1, '#070312'],
      ]);
      drawStars(ctx, w, h, t, 55, 0.46);
      const sx = w * 0.5;
      const sy = h * 0.48;
      const sr = Math.min(w, h) * 0.19;
      const sunG = ctx.createLinearGradient(0, sy - sr, 0, sy + sr);
      sunG.addColorStop(0, '#fde047');
      sunG.addColorStop(0.55, '#fb7185');
      sunG.addColorStop(1, '#c026d3');
      ctx.save();
      ctx.beginPath();
      ctx.arc(sx, sy, sr, 0, Math.PI * 2);
      ctx.clip();
      ctx.fillStyle = sunG;
      ctx.fillRect(sx - sr, sy - sr, sr * 2, sr * 2);
      ctx.fillStyle = '#1e0936';
      for (let b = 0; b < 6; b++) {
        const by = sy + (b / 6) * sr;
        ctx.fillRect(sx - sr, by, sr * 2, 2 + b * 1.3);
      }
      ctx.restore();

      const hy = h * 0.62;
      ctx.fillStyle = '#090418';
      ctx.fillRect(0, hy, w, h - hy);
      ctx.strokeStyle = 'rgba(232, 121, 249, 0.65)';
      ctx.lineWidth = 1.4;
      for (let i = -10; i <= 10; i++) {
        ctx.beginPath();
        ctx.moveTo(w * 0.5 + i * w * 0.035, hy);
        ctx.lineTo(w * 0.5 + i * w * 0.24, h);
        ctx.stroke();
      }
      for (let j = 0; j < 10; j++) {
        const p = ((j / 10) + (t * 0.35) % 0.1) % 1;
        const gy = hy + Math.pow(p, 2.2) * (h - hy);
        ctx.beginPath();
        ctx.moveTo(0, gy);
        ctx.lineTo(w, gy);
        ctx.stroke();
      }
      break;
    }

    case 'lofi-midnight-window': {
      drawSkyGradient(ctx, w, h, [
        [0, '#0c0821'],
        [0.6, '#1f1645'],
        [1, '#090617'],
      ]);
      drawStars(ctx, w, h, t, 45, 0.45);
      for (let i = 0; i < 14; i++) {
        const bw = w / 12;
        const bx = i * (w / 13);
        const bh = h * (0.25 + hash01(i * 3.9) * 0.3);
        const by = h - bh;
        ctx.fillStyle = '#120c2b';
        ctx.fillRect(bx, by, bw * 0.92, bh);
        for (let wy = by + 12; wy < h - 18; wy += 16) {
          for (let wx = bx + 8; wx < bx + bw * 0.8 - 8; wx += 14) {
            if (hash01(wx + wy) > 0.45) {
              const flicker = 0.55 + 0.35 * Math.sin(t * 0.7 + wx + wy);
              ctx.fillStyle = `rgba(253, 224, 71, ${(flicker * 0.65).toFixed(2)})`;
              ctx.fillRect(wx, wy, 7, 9);
            }
          }
        }
      }
      drawRain(ctx, w, h, t, 85, 'rgba(196, 181, 253, 0.32)', -0.06, 1.15);
      break;
    }

    case 'prismatic-glass-caustics': {
      drawSkyGradient(ctx, w, h, [
        [0, '#080514'],
        [0.5, '#150c2e'],
        [1, '#070411'],
      ]);
      ctx.save();
      ctx.globalCompositeOperation = 'screen';
      const cols = ['#a855f7', '#38bdf8', '#f472b6', '#818cf8', '#2dd4bf'];
      for (let i = 0; i < 7; i++) {
        const angle = t * (0.18 + i * 0.04) * (i % 2 === 0 ? 1 : -1) + i;
        const cx = w * 0.5 + Math.cos(t * 0.3 + i) * w * 0.16;
        const cy = h * 0.5 + Math.sin(t * 0.35 + i) * h * 0.14;
        ctx.save();
        ctx.translate(cx, cy);
        ctx.rotate(angle);
        const g = ctx.createLinearGradient(-w * 0.25, 0, w * 0.25, 0);
        g.addColorStop(0, 'rgba(0,0,0,0)');
        g.addColorStop(0.5, cols[i % cols.length] + '55');
        g.addColorStop(1, 'rgba(0,0,0,0)');
        ctx.fillStyle = g;
        ctx.fillRect(-w * 0.3, -h * 0.08, w * 0.6, h * 0.16);
        ctx.restore();
      }
      ctx.restore();
      break;
    }

    case 'floating-torii-mirage': {
      drawSkyGradient(ctx, w, h, [
        [0, '#1e1038'],
        [0.45, '#6b21a8'],
        [0.7, '#f472b6'],
        [1, '#1e0e33'],
      ]);
      const hx = w * 0.5;
      const hy = h * 0.36;
      ctx.strokeStyle = 'rgba(253, 230, 138, 0.55)';
      ctx.lineWidth = 2;
      ctx.beginPath();
      ctx.arc(hx, hy + Math.sin(t * 1.1) * 6, h * 0.14, 0, Math.PI * 2);
      ctx.stroke();

      drawWaterReflection(ctx, w, h, t, 0.68, '#281042', 'rgba(251, 207, 232, 0.32)');
      drawToriiGate(ctx, w * 0.5, h * 0.72 + Math.sin(t * 1.3) * 4, h / 430, '#fdf2f8', 'rgba(244, 114, 182, 0.5)');
      break;
    }

    case 'golden-hour-dunes': {
      drawSkyGradient(ctx, w, h, [
        [0, '#1e0b2e'],
        [0.45, '#7c2d12'],
        [0.72, '#f59e0b'],
        [1, '#451a03'],
      ]);
      ctx.fillStyle = 'rgba(254, 243, 199, 0.85)';
      ctx.beginPath();
      ctx.arc(w * 0.7, h * 0.25, h * 0.08, 0, Math.PI * 2);
      ctx.fill();
      ctx.fillStyle = 'rgba(253, 186, 116, 0.6)';
      ctx.beginPath();
      ctx.arc(w * 0.6, h * 0.18, h * 0.035, 0, Math.PI * 2);
      ctx.fill();

      drawMountains(ctx, w, h, 0.74, 0.11, 2.5, '#78350f');
      drawMountains(ctx, w, h, 0.84, 0.09, 6.1, '#451a03');
      for (let i = 0; i < 65; i++) {
        const x = (hash01(i * 4.9) * w + t * (90 + hash01(i) * 70)) % w;
        const y = h * (0.62 + hash01(i * 2.1) * 0.36) + Math.sin(t * 3 + i) * 4;
        ctx.fillStyle = 'rgba(253, 224, 71, 0.42)';
        ctx.fillRect(x, y, 4, 1.3);
      }
      break;
    }

    case 'neo-tokyo-rain-alley': {
      drawSkyGradient(ctx, w, h, [
        [0, '#050412'],
        [0.6, '#130b2e'],
        [1, '#080514'],
      ]);
      const signCols = ['#f43f5e', '#22d3ee', '#a855f7', '#ec4899', '#38bdf8'];
      for (let i = 0; i < 10; i++) {
        const sx = w * (0.06 + i * 0.095);
        const sy = h * (0.12 + (i % 3) * 0.07);
        const sh = h * (0.28 + (i % 2) * 0.12);
        const col = signCols[i % signCols.length];
        const flicker = 0.65 + 0.35 * Math.sin(t * (3 + i) + i * 2);
        ctx.fillStyle = col;
        ctx.globalAlpha = flicker * 0.78;
        ctx.shadowColor = col;
        ctx.shadowBlur = 16;
        ctx.fillRect(sx, sy, 10, sh);
        ctx.shadowBlur = 0;
        ctx.globalAlpha = 1;
      }
      drawWaterReflection(ctx, w, h, t, 0.7, '#060410', 'rgba(34, 211, 238, 0.32)');
      for (let l = 0; l < 4; l++) {
        const lx = ((t * w * (0.7 + l * 0.25) + l * 200) % (w + 180)) - 180;
        const ly = h * (0.62 + l * 0.04);
        ctx.fillStyle = l % 2 === 0 ? 'rgba(244, 63, 94, 0.85)' : 'rgba(34, 211, 238, 0.85)';
        ctx.fillRect(lx, ly, 95, 2.2);
      }
      drawRain(ctx, w, h, t, 140, 'rgba(103, 232, 249, 0.35)', -0.1, 1.8);
      break;
    }

    case 'orbital-ring-station': {
      drawSkyGradient(ctx, w, h, [
        [0, '#02040d'],
        [0.6, '#050b1f'],
        [1, '#081838'],
      ]);
      drawStars(ctx, w, h, t, 95, 0.75);
      const pr = w * 0.85;
      const limbG = ctx.createRadialGradient(w * 0.5, h * 0.92 + pr, pr * 0.92, w * 0.5, h * 0.92 + pr, pr * 1.06);
      limbG.addColorStop(0, '#020617');
      limbG.addColorStop(0.55, '#38bdf8');
      limbG.addColorStop(1, 'rgba(56, 189, 248, 0)');
      ctx.fillStyle = limbG;
      ctx.beginPath();
      ctx.arc(w * 0.5, h * 0.92 + pr, pr * 1.06, 0, Math.PI * 2);
      ctx.fill();

      ctx.save();
      ctx.translate(w * 0.5, h * 0.42);
      ctx.rotate(-0.18 + Math.sin(t * 0.25) * 0.04);
      ctx.strokeStyle = '#cbd5e1';
      ctx.lineWidth = 6 * (h / 460);
      ctx.beginPath();
      ctx.ellipse(0, 0, w * 0.34, h * 0.12, 0, 0, Math.PI * 2);
      ctx.stroke();
      for (let i = 0; i < 12; i++) {
        const a = t * 0.5 + (i / 12) * Math.PI * 2;
        const bx = Math.cos(a) * w * 0.34;
        const by = Math.sin(a) * h * 0.12;
        ctx.fillStyle = i % 2 === 0 ? '#38bdf8' : '#a855f7';
        ctx.beginPath();
        ctx.arc(bx, by, 2.5, 0, Math.PI * 2);
        ctx.fill();
      }
      ctx.restore();
      break;
    }

    case 'quantum-matrix-stream': {
      drawSkyGradient(ctx, w, h, [
        [0, '#04020a'],
        [1, '#0d061c'],
      ]);
      const cols = 38;
      for (let c = 0; c < cols; c++) {
        const x = (c + 0.5) * (w / cols);
        const speed = 0.22 + hash01(c * 4.1) * 0.35;
        const headY = ((t * speed + hash01(c * 2.3)) % 1.3) * h;
        const len = h * (0.2 + hash01(c * 7.7) * 0.25);
        const grad = ctx.createLinearGradient(x, headY - len, x, headY);
        grad.addColorStop(0, 'rgba(168, 85, 247, 0)');
        grad.addColorStop(0.75, c % 3 === 0 ? 'rgba(34, 211, 238, 0.7)' : 'rgba(168, 85, 247, 0.75)');
        grad.addColorStop(1, '#f5f3ff');
        ctx.strokeStyle = grad;
        ctx.lineWidth = 2;
        ctx.beginPath();
        ctx.moveTo(x, headY - len);
        ctx.lineTo(x, headY);
        ctx.stroke();
      }
      break;
    }

    case 'cybernetic-grid-pulse': {
      drawSkyGradient(ctx, w, h, [
        [0, '#060412'],
        [1, '#120829'],
      ]);
      const step = 36 * (w / 640);
      const pulseR = ((t * 140) % (w * 0.9)) + 20;
      for (let y = step * 0.5; y < h; y += step * 0.86) {
        for (let x = step * 0.5; x < w; x += step) {
          const ox = Math.floor(y / (step * 0.86)) % 2 === 0 ? 0 : step * 0.5;
          const px = x + ox;
          const dist = Math.hypot(px - w * 0.5, y - h * 0.5);
          const wave = Math.exp(-Math.pow((dist - pulseR) / 48, 2));
          ctx.strokeStyle = `rgba(${Math.round(139 + wave * 80)}, ${Math.round(92 + wave * 120)}, 246, ${(0.12 + wave * 0.75).toFixed(2)})`;
          ctx.lineWidth = 1.2;
          ctx.beginPath();
          for (let s = 0; s < 6; s++) {
            const a = (s / 6) * Math.PI * 2 + Math.PI / 6;
            const hx = px + Math.cos(a) * step * 0.48;
            const hy = y + Math.sin(a) * step * 0.48;
            if (s === 0) ctx.moveTo(hx, hy);
            else ctx.lineTo(hx, hy);
          }
          ctx.closePath();
          ctx.stroke();
        }
      }
      break;
    }

    case 'mecha-hangar-sparks': {
      drawSkyGradient(ctx, w, h, [
        [0, '#080710'],
        [0.6, '#171226'],
        [1, '#09070f'],
      ]);
      ctx.fillStyle = '#05040a';
      ctx.fillRect(w * 0.14, 0, w * 0.08, h);
      ctx.fillRect(w * 0.78, 0, w * 0.08, h);
      ctx.fillRect(w * 0.14, h * 0.16, w * 0.72, h * 0.06);

      const pulse = 0.6 + 0.4 * Math.sin(t * 2.2);
      ctx.fillStyle = `rgba(34, 211, 238, ${(pulse * 0.85).toFixed(2)})`;
      ctx.shadowColor = '#22d3ee';
      ctx.shadowBlur = 22;
      ctx.fillRect(w * 0.44, h * 0.38, w * 0.12, h * 0.025);
      ctx.shadowBlur = 0;

      for (let i = 0; i < 60; i++) {
        const s = i * 4.7;
        const p = (t * (0.4 + hash01(s) * 0.5) + hash01(s + 1)) % 1;
        const sx = w * 0.5 + (hash01(s + 2) - 0.5) * p * w * 0.42;
        const sy = h * 0.4 + Math.pow(p, 1.4) * h * 0.58;
        ctx.fillStyle = i % 2 === 0 ? '#fde047' : '#fb923c';
        ctx.fillRect(sx, sy, 2.5, 4);
      }
      drawDriftingMist(ctx, w, h, t, 0.84, 'rgba(148, 163, 184, 0.14)', 4);
      break;
    }

    case 'gargantua-black-hole': {
      drawSkyGradient(ctx, w, h, [
        [0, '#030208'],
        [0.5, '#0b0617'],
        [1, '#030208'],
      ]);
      drawStars(ctx, w, h, t, 95, 1.0);
      const cx = w * 0.5;
      const cy = h * 0.5;
      const bhR = Math.min(w, h) * 0.14;

      const halo = ctx.createRadialGradient(cx, cy, bhR, cx, cy, bhR * 2.5);
      halo.addColorStop(0, 'rgba(253, 186, 116, 0.92)');
      halo.addColorStop(0.35, 'rgba(249, 115, 22, 0.42)');
      halo.addColorStop(0.7, 'rgba(168, 85, 247, 0.16)');
      halo.addColorStop(1, 'rgba(0,0,0,0)');
      ctx.fillStyle = halo;
      ctx.beginPath();
      ctx.arc(cx, cy, bhR * 2.5, 0, Math.PI * 2);
      ctx.fill();

      ctx.save();
      ctx.translate(cx, cy);
      ctx.rotate(-0.18);
      for (let i = 0; i < 65; i++) {
        const orbit = bhR * (1.25 + hash01(i * 3.1) * 1.65);
        const speed = 1.6 / (orbit / bhR);
        const a = t * speed + i * 0.45;
        const px = Math.cos(a) * orbit;
        const py = Math.sin(a) * orbit * 0.24;
        ctx.fillStyle = i % 3 === 0 ? '#fef08a' : '#fb923c';
        ctx.beginPath();
        ctx.arc(px, py, 1.4 + hash01(i) * 1.5, 0, Math.PI * 2);
        ctx.fill();
      }
      ctx.restore();

      ctx.fillStyle = '#000000';
      ctx.beginPath();
      ctx.arc(cx, cy, bhR, 0, Math.PI * 2);
      ctx.fill();
      break;
    }

    case 'pillars-of-nebula': {
      drawSkyGradient(ctx, w, h, [
        [0, '#070414'],
        [0.5, '#190b33'],
        [1, '#080a1c'],
      ]);
      drawStars(ctx, w, h, t, 120, 1.0);
      const nebColors = [
        'rgba(168, 85, 247, 0.28)',
        'rgba(236, 72, 153, 0.24)',
        'rgba(45, 212, 191, 0.2)',
        'rgba(99, 102, 241, 0.25)',
      ];
      ctx.save();
      ctx.globalCompositeOperation = 'screen';
      for (let i = 0; i < 8; i++) {
        const nx = w * (0.15 + (i % 4) * 0.22) + Math.sin(t * 0.25 + i) * 24;
        const ny = h * (0.3 + Math.floor(i / 4) * 0.35) + Math.cos(t * 0.2 + i) * 18;
        const nr = Math.min(w, h) * (0.28 + (i % 3) * 0.08);
        const g = ctx.createRadialGradient(nx, ny, 0, nx, ny, nr);
        g.addColorStop(0, nebColors[i % nebColors.length]);
        g.addColorStop(1, 'rgba(0,0,0,0)');
        ctx.fillStyle = g;
        ctx.beginPath();
        ctx.arc(nx, ny, nr, 0, Math.PI * 2);
        ctx.fill();
      }
      ctx.restore();
      break;
    }

    case 'saturn-rings-drift': {
      drawSkyGradient(ctx, w, h, [
        [0, '#04030c'],
        [1, '#0f0b24'],
      ]);
      drawStars(ctx, w, h, t, 90, 1.0);
      const sx = w * 0.52;
      const sy = h * 0.5;
      const sr = Math.min(w, h) * 0.16;

      ctx.save();
      ctx.translate(sx, sy);
      ctx.rotate(-0.28);
      ctx.strokeStyle = 'rgba(216, 180, 254, 0.45)';
      ctx.lineWidth = sr * 0.35;
      ctx.beginPath();
      ctx.ellipse(0, 0, sr * 2.25, sr * 0.55, 0, Math.PI, Math.PI * 2);
      ctx.stroke();

      const pg = ctx.createLinearGradient(-sr, -sr, sr, sr);
      pg.addColorStop(0, '#fde68a');
      pg.addColorStop(0.6, '#c084fc');
      pg.addColorStop(1, '#1e1b4b');
      ctx.fillStyle = pg;
      ctx.beginPath();
      ctx.arc(0, 0, sr, 0, Math.PI * 2);
      ctx.fill();

      ctx.strokeStyle = 'rgba(233, 213, 255, 0.62)';
      ctx.lineWidth = sr * 0.32;
      ctx.beginPath();
      ctx.ellipse(0, 0, sr * 2.25, sr * 0.55, 0, 0, Math.PI);
      ctx.stroke();

      for (let i = 0; i < 40; i++) {
        const a = t * (0.25 + (i % 3) * 0.08) + i * 0.5;
        const rx = sr * (1.7 + hash01(i * 2.3) * 0.85);
        const px = Math.cos(a) * rx;
        const py = Math.sin(a) * rx * 0.25;
        ctx.fillStyle = '#f5f3ff';
        ctx.fillRect(px, py, 2, 2);
      }
      ctx.restore();
      break;
    }

    case 'supernova-shockwave': {
      drawSkyGradient(ctx, w, h, [
        [0, '#05020d'],
        [1, '#110624'],
      ]);
      drawStars(ctx, w, h, t, 85, 1.0);
      const cx = w * 0.5;
      const cy = h * 0.5;
      for (let wave = 0; wave < 3; wave++) {
        const p = (t * 0.24 + wave / 3) % 1;
        const r = p * Math.max(w, h) * 0.55;
        ctx.strokeStyle = `rgba(192, 132, 252, ${((1 - p) * 0.65).toFixed(2)})`;
        ctx.lineWidth = 4 * (1 - p) + 1;
        ctx.beginPath();
        ctx.arc(cx, cy, r, 0, Math.PI * 2);
        ctx.stroke();
      }
      const cg = ctx.createRadialGradient(cx, cy, 2, cx, cy, Math.min(w, h) * 0.16);
      cg.addColorStop(0, '#ffffff');
      cg.addColorStop(0.35, '#38bdf8');
      cg.addColorStop(1, 'rgba(168, 85, 247, 0)');
      ctx.fillStyle = cg;
      ctx.beginPath();
      ctx.arc(cx, cy, Math.min(w, h) * 0.16, 0, Math.PI * 2);
      ctx.fill();
      break;
    }

    case 'binary-suns-horizon': {
      drawSkyGradient(ctx, w, h, [
        [0, '#09041a'],
        [0.45, '#3b0764'],
        [0.72, '#db2777'],
        [1, '#120821'],
      ]);
      drawStars(ctx, w, h, t, 55, 0.58);
      const s1x = w * 0.42 + Math.cos(t * 0.35) * w * 0.06;
      const s1y = h * 0.34 + Math.sin(t * 0.35) * h * 0.04;
      const s2x = w * 0.6 + Math.cos(t * 0.35 + Math.PI) * w * 0.05;
      const s2y = h * 0.28 + Math.sin(t * 0.35 + Math.PI) * h * 0.03;

      ctx.fillStyle = '#fde047';
      ctx.shadowColor = '#f59e0b';
      ctx.shadowBlur = 22;
      ctx.beginPath();
      ctx.arc(s1x, s1y, h * 0.09, 0, Math.PI * 2);
      ctx.fill();

      ctx.fillStyle = '#e0e7ff';
      ctx.shadowColor = '#a855f7';
      ctx.shadowBlur = 22;
      ctx.beginPath();
      ctx.arc(s2x, s2y, h * 0.055, 0, Math.PI * 2);
      ctx.fill();
      ctx.shadowBlur = 0;

      drawMountains(ctx, w, h, 0.78, 0.24, 3.8, '#0c051a');
      drawRisingEmbers(ctx, w, h, t, 28, ['#fde047', '#f0abfc']);
      break;
    }
  }
  ctx.restore();
}

const thumbnailCache = new Map<LiveSceneId, string>();

export function getLiveSceneThumbnail(sceneId: LiveSceneId): string {
  const existing = thumbnailCache.get(sceneId);
  if (existing) return existing;

  if (typeof document === 'undefined') return '';
  const canvas = document.createElement('canvas');
  canvas.width = 480;
  canvas.height = 270;
  const ctx = canvas.getContext('2d');
  if (!ctx) return '';

  renderLiveScene(ctx, sceneId, canvas.width, canvas.height, 2.4);
  const url = canvas.toDataURL('image/jpeg', 0.86);
  thumbnailCache.set(sceneId, url);
  return url;
}
