cbuffer WallpaperCB : register(b0) {
    float4 sourceSize;       // xy = w, h; zw = 1/w, 1/h
    float4 outputSize;       // xy = w, h; zw = 1/w, 1/h
    float4 panZoom;          // x = panX, y = panY, z = zoom, w = fitMode (0=Cover,1=Contain,2=Stretch,3=Tile)
    float4 colorParams;      // x = brightness, y = contrast, z = saturation, w = hueShiftRad
    float4 toneParams;       // x = temperature, y = tint, z = vignette, w = nightDim
    float4 fxParams;         // x = casSharpness, y = scaleFilter (0=Bilinear,1=Bicubic,2=Lanczos), z = parallaxX, w = parallaxY
    float4 audioParams;      // x = audioEnergy, y = audioIntensity, z = readabilityStrength, w = inputMode (0=NV12, 1=RGBA, 2=P010, 3=BuiltinLive)
    float4 spanParams;       // x = hdrEnabled, y = bt2020, z = spanOffsetX, w = spanScaleX
    float4 clockParams;      // x = hour24, y = minute, z = batteryPct, w = clockEnabled
    float4 clockLayout;      // x = opacity, y = aspect, z = sceneIndex (0..35), w = timeSec
};

Texture2D<float>  texY          : register(t0);
Texture2D<float2> texUV         : register(t1);
Texture2D<float4> texRGBA       : register(t2);
Texture2D<float>  texClockAtlas : register(t3);

SamplerState sampLinear : register(s0);
SamplerState sampPoint  : register(s1);

static const float PI = 3.14159265359f;

float Hash12(float2 p) {
    float3 p3 = frac(float3(p.xyx) * 0.1031f);
    p3 += dot(p3, p3.yzx + 33.33f);
    return frac((p3.x + p3.y) * p3.z);
}

float Noise2D(float2 p) {
    float2 i = floor(p);
    float2 f = frac(p);
    float2 u = f * f * (3.0f - 2.0f * f);
    float a = Hash12(i);
    float b = Hash12(i + float2(1.0f, 0.0f));
    float c = Hash12(i + float2(0.0f, 1.0f));
    float d = Hash12(i + float2(1.0f, 1.0f));
    return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

float Fbm(float2 p) {
    float v = 0.0f;
    float a = 0.5f;
    for (int i = 0; i < 4; ++i) {
        v += a * Noise2D(p);
        p = p * 2.03f + float2(17.1f, 31.7f);
        a *= 0.5f;
    }
    return v;
}

float3 PaletteBuiltin(int sceneIdx, out float3 cTop, out float3 cBot, out float3 cAccent, out float3 cGlow) {
    // 0..2: Base, 3..8: Nature, 9..14: Anime, 15..19: Samurai, 20..25: Aesthetic, 26..30: Cyberpunk, 31..35: Cosmic
    if (sceneIdx <= 2) {
        if (sceneIdx == 0) { // Obsidian Waves
            cTop = float3(0.04f, 0.02f, 0.09f); cBot = float3(0.11f, 0.05f, 0.24f);
            cAccent = float3(0.58f, 0.20f, 0.92f); cGlow = float3(0.75f, 0.52f, 0.99f);
        } else if (sceneIdx == 1) { // Alpine Twilight
            cTop = float3(0.03f, 0.07f, 0.14f); cBot = float3(0.08f, 0.19f, 0.25f);
            cAccent = float3(0.18f, 0.85f, 0.65f); cGlow = float3(0.45f, 0.72f, 1.00f);
        } else { // Orchid Glass Prisms
            cTop = float3(0.08f, 0.03f, 0.14f); cBot = float3(0.19f, 0.09f, 0.30f);
            cAccent = float3(0.84f, 0.45f, 0.98f); cGlow = float3(0.95f, 0.76f, 1.00f);
        }
    } else if (sceneIdx <= 8) { // Nature
        cTop = float3(0.03f, 0.06f, 0.12f); cBot = float3(0.06f, 0.16f, 0.22f);
        cAccent = (sceneIdx == 3) ? float3(0.98f, 0.55f, 0.75f) :
                  (sceneIdx == 4) ? float3(0.16f, 0.92f, 0.64f) :
                  (sceneIdx == 5) ? float3(0.55f, 0.92f, 0.35f) :
                  (sceneIdx == 6) ? float3(0.98f, 0.72f, 0.22f) :
                  (sceneIdx == 7) ? float3(0.48f, 0.68f, 1.00f) : float3(0.12f, 0.88f, 0.95f);
        cGlow = lerp(cAccent, float3(0.85f, 0.95f, 1.0f), 0.35f);
    } else if (sceneIdx <= 14) { // Anime
        cTop = float3(0.07f, 0.04f, 0.18f); cBot = float3(0.24f, 0.11f, 0.34f);
        cAccent = (sceneIdx == 9) ? float3(0.96f, 0.34f, 0.62f) :
                  (sceneIdx == 10) ? float3(1.00f, 0.64f, 0.22f) :
                  (sceneIdx == 11) ? float3(0.44f, 0.78f, 1.00f) :
                  (sceneIdx == 12) ? float3(0.42f, 0.64f, 0.96f) :
                  (sceneIdx == 13) ? float3(0.98f, 0.45f, 0.32f) : float3(0.76f, 0.48f, 1.00f);
        cGlow = lerp(cAccent, float3(1.0f, 0.88f, 0.95f), 0.35f);
    } else if (sceneIdx <= 19) { // Samurai
        cTop = float3(0.06f, 0.02f, 0.05f); cBot = float3(0.20f, 0.04f, 0.08f);
        cAccent = (sceneIdx == 17) ? float3(0.24f, 0.72f, 0.56f) :
                  (sceneIdx == 18) ? float3(0.72f, 0.84f, 0.98f) : float3(0.95f, 0.18f, 0.26f);
        cGlow = (sceneIdx == 16) ? float3(1.0f, 0.62f, 0.18f) : lerp(cAccent, float3(1.0f, 0.75f, 0.75f), 0.28f);
    } else if (sceneIdx <= 25) { // Aesthetic
        cTop = float3(0.09f, 0.03f, 0.18f); cBot = float3(0.28f, 0.10f, 0.36f);
        cAccent = (sceneIdx == 21) ? float3(0.98f, 0.24f, 0.68f) :
                  (sceneIdx == 25) ? float3(0.98f, 0.68f, 0.28f) : float3(0.68f, 0.42f, 0.98f);
        cGlow = float3(0.45f, 0.88f, 0.98f);
    } else if (sceneIdx <= 30) { // Cyberpunk
        cTop = float3(0.02f, 0.03f, 0.09f); cBot = float3(0.07f, 0.04f, 0.20f);
        cAccent = (sceneIdx == 28) ? float3(0.14f, 0.95f, 0.62f) : float3(0.08f, 0.88f, 0.98f);
        cGlow = float3(0.94f, 0.25f, 0.82f);
    } else { // Cosmic
        cTop = float3(0.015f, 0.015f, 0.05f); cBot = float3(0.07f, 0.03f, 0.16f);
        cAccent = (sceneIdx == 31) ? float3(1.00f, 0.64f, 0.26f) :
                  (sceneIdx == 33) ? float3(0.92f, 0.78f, 0.54f) : float3(0.64f, 0.44f, 1.00f);
        cGlow = float3(0.32f, 0.78f, 1.00f);
    }
    return cAccent;
}

float3 RenderBuiltinScene(float2 uv, int sceneIdx, float t, float aspect) {
    float3 cTop, cBot, cAccent, cGlow;
    PaletteBuiltin(sceneIdx, cTop, cBot, cAccent, cGlow);

    float3 col = lerp(cTop, cBot, smoothstep(0.0f, 0.82f, uv.y));
    float2 centered = (uv - 0.5f) * float2(aspect, 1.0f);

    // Layer 1: Liquid aurora / nebula clouds
    float waveUv = uv.x * 3.6f + t * 0.22f + float(sceneIdx) * 0.73f;
    float f1 = Fbm(float2(waveUv, uv.y * 2.8f - t * 0.11f));
    float f2 = Fbm(float2(waveUv * 1.6f - t * 0.16f, uv.y * 4.2f));
    float ribbon = smoothstep(0.35f, 0.88f, f1 * 0.65f + f2 * 0.45f);
    col += cAccent * ribbon * 0.42f * (1.0f - uv.y * 0.35f);

    // Flowing silk wave folds for signature / aesthetic / nature scenes
    float fold = sin(uv.x * 7.5f + t * 0.85f + f1 * 4.0f + float(sceneIdx)) * 0.5f + 0.5f;
    float band = exp(-abs(uv.y - (0.46f + 0.14f * sin(uv.x * 4.2f + t * 0.55f + float(sceneIdx)))) * 9.0f);
    col += lerp(cAccent, cGlow, fold) * band * 0.55f;

    // Stars / drifting dust particles
    float2 starCell = uv * float2(aspect * 36.0f, 36.0f) + float2(t * 0.15f, -t * 0.08f);
    float starSeed = Hash12(floor(starCell));
    if (starSeed > 0.965f && uv.y < 0.76f) {
        float2 sp = frac(starCell) - 0.5f;
        float twinkle = 0.5f + 0.5f * sin(t * 3.2f + starSeed * 80.0f);
        float glow = exp(-dot(sp, sp) * 26.0f) * twinkle;
        col += cGlow * glow * 0.95f;
    }

    // Hero celestial / focal disk (Blood moon / Eclipse / Black hole / Sun / Prism glow)
    float2 discCenter = (sceneIdx >= 31) ? float2(0.0f, -0.05f) : float2(0.28f, -0.16f);
    float dist = length(centered - discCenter);
    if (sceneIdx >= 15 && sceneIdx <= 19) {
        // Samurai blood moon or crimson eclipse
        float moon = smoothstep(0.165f, 0.155f, dist);
        float halo = exp(-dist * 5.2f) * 0.65f;
        col += cAccent * halo;
        col = lerp(col, lerp(cAccent, cGlow, 0.35f), moon * 0.92f);
        if (sceneIdx == 19) {
            float innerCore = smoothstep(0.125f, 0.118f, dist);
            col = lerp(col, float3(0.02f, 0.01f, 0.02f), innerCore);
        }
    } else if (sceneIdx >= 31) {
        // Cosmic Black Hole / Saturn / Binary Suns
        float ring = exp(-abs(dist - 0.22f) * 22.0f);
        col += cAccent * ring * 1.15f + cGlow * exp(-dist * 3.8f) * 0.38f;
        if (sceneIdx == 31) {
            float hole = smoothstep(0.135f, 0.125f, dist);
            col = lerp(col, float3(0.01f, 0.01f, 0.02f), hole);
        }
    } else if (sceneIdx == 21 || sceneIdx == 26 || sceneIdx == 29) {
        // Synthwave / Cyberpunk perspective neon horizon grid
        if (uv.y > 0.56f) {
            float py = max(uv.y - 0.56f, 0.015f);
            float gx = abs(frac((uv.x - 0.5f) / py * 0.65f) - 0.5f);
            float gy = abs(frac(0.45f / py - t * 0.6f) - 0.5f);
            float lineMask = smoothstep(0.055f, 0.01f, min(gx, gy));
            col += lerp(cAccent, cGlow, py) * lineMask * smoothstep(0.56f, 0.92f, uv.y) * 0.75f;
        }
        float sun = smoothstep(0.16f, 0.15f, length(centered - float2(0.0f, 0.02f)));
        col += lerp(cAccent, cGlow, 0.5f) * sun * 0.7f;
    }

    // Drifting glowing petals / embers / fireflies / matrix rain
    float2 pGrid = uv * float2(aspect * 16.0f, 16.0f);
    float fallDir = (sceneIdx == 16 || sceneIdx == 10 || sceneIdx == 5 || sceneIdx == 30) ? 1.0f : -1.0f;
    pGrid += float2(sin(t * 0.6f + uv.y * 5.0f) * 0.8f, fallDir * t * 0.9f);
    float pSeed = Hash12(floor(pGrid) + float(sceneIdx) * 3.1f);
    if (pSeed > 0.84f) {
        float2 pp = frac(pGrid) - 0.5f;
        float spark = exp(-dot(pp, pp) * 28.0f);
        col += cGlow * spark * 0.72f;
    }

    // Mountain / skyline / water horizon silhouette for landscape depth
    if (sceneIdx < 31) {
        float horizon = 0.74f + 0.08f * sin(uv.x * 7.2f + float(sceneIdx)) + 0.04f * cos(uv.x * 16.5f + float(sceneIdx) * 2.1f);
        if (uv.y > horizon) {
            float waterRipple = sin(uv.y * 120.0f - t * 3.0f + uv.x * 16.0f) * 0.5f + 0.5f;
            float3 groundCol = cTop * 0.55f + cAccent * (0.08f + 0.06f * waterRipple);
            col = lerp(col, groundCol, 0.82f);
        }
    }

    return saturate(col);
}

float3 YUVToRGB(float y, float2 uv, bool bt2020) {
    float yy = (y - 0.0627451f) * 1.16438356f;
    float cb = uv.x - 0.50196078f;
    float cr = uv.y - 0.50196078f;

    float3 rgb;
    if (bt2020) {
        rgb.r = yy + 1.67867f * cr;
        rgb.g = yy - 0.18733f * cb - 0.65042f * cr;
        rgb.b = yy + 2.14177f * cb;
    } else {
        rgb.r = yy + 1.79274f * cr;
        rgb.g = yy - 0.21325f * cb - 0.53291f * cr;
        rgb.b = yy + 2.11240f * cb;
    }
    return saturate(rgb);
}

float3 SampleSourceRaw(float2 uv) {
    if (audioParams.w > 0.5f && audioParams.w < 1.5f) {
        return texRGBA.SampleLevel(sampLinear, uv, 0).rgb;
    }
    float y  = texY.SampleLevel(sampLinear, uv, 0);
    float2 c = texUV.SampleLevel(sampLinear, uv, 0);
    return YUVToRGB(y, c, spanParams.y > 0.5f);
}

float CatmullRomWeight(float x) {
    float ax = abs(x);
    if (ax <= 1.0f) return (1.5f * ax - 2.5f) * ax * ax + 1.0f;
    if (ax < 2.0f)  return ((-0.5f * ax + 2.5f) * ax - 4.0f) * ax + 2.0f;
    return 0.0f;
}

float Lanczos2Weight(float x) {
    float ax = abs(x);
    if (ax < 1e-4f) return 1.0f;
    if (ax >= 2.0f) return 0.0f;
    float px = PI * ax;
    return (sin(px) / px) * (sin(px * 0.5f) / (px * 0.5f));
}

float3 SampleFiltered(float2 uv, int filterMode) {
    if (filterMode == 0) {
        return SampleSourceRaw(uv);
    }

    float2 texelPos = uv * sourceSize.xy - 0.5f;
    float2 basePos = floor(texelPos);
    float2 f = texelPos - basePos;

    float3 accum = float3(0.0f, 0.0f, 0.0f);
    float weightSum = 0.0f;

    [unroll]
    for (int j = -1; j <= 2; ++j) {
        float wy = (filterMode == 2) ? Lanczos2Weight(float(j) - f.y) : CatmullRomWeight(float(j) - f.y);
        [unroll]
        for (int i = -1; i <= 2; ++i) {
            float wx = (filterMode == 2) ? Lanczos2Weight(float(i) - f.x) : CatmullRomWeight(float(i) - f.x);
            float w = wx * wy;
            float2 sampleUv = (basePos + float2(float(i), float(j)) + 0.5f) * sourceSize.zw;
            sampleUv = clamp(sampleUv, sourceSize.zw * 0.5f, 1.0f - sourceSize.zw * 0.5f);
            accum += SampleSourceRaw(sampleUv) * w;
            weightSum += w;
        }
    }
    return saturate(accum / max(weightSum, 1e-5f));
}

float3 ApplyCAS(float3 center, float2 uv, float sharpness) {
    if (sharpness <= 0.001f) return center;
    float2 dx = float2(sourceSize.z, 0.0f);
    float2 dy = float2(0.0f, sourceSize.w);

    float3 n = SampleSourceRaw(saturate(uv - dy));
    float3 s = SampleSourceRaw(saturate(uv + dy));
    float3 w = SampleSourceRaw(saturate(uv - dx));
    float3 e = SampleSourceRaw(saturate(uv + dx));

    float3 minRGB = min(center, min(min(n, s), min(w, e)));
    float3 maxRGB = max(center, max(max(n, s), max(w, e)));

    float3 rcpMax = rcp(max(maxRGB, 1e-4f));
    float3 amp = saturate(min(minRGB, 2.0f - maxRGB) * rcpMax);
    amp = sqrt(amp);

    float peak = -1.0f / lerp(8.0f, 5.0f, sharpness);
    float3 weight = amp * peak;
    float3 rcpWeight = rcp(1.0f + 4.0f * weight);

    return saturate((center + (n + s + w + e) * weight) * rcpWeight);
}

float3 RotateHue(float3 col, float angleRad) {
    if (abs(angleRad) < 1e-4f) return col;
    float3 k = float3(0.577350269f, 0.577350269f, 0.577350269f);
    float cosA = cos(angleRad);
    float sinA = sin(angleRad);
    return col * cosA + cross(k, col) * sinA + k * dot(k, col) * (1.0f - cosA);
}

float SampleClockDigit(int glyphIndex, float2 cellUv) {
    float u = (float(glyphIndex) + saturate(cellUv.x)) / 14.0f;
    float v = saturate(cellUv.y);
    return texClockAtlas.SampleLevel(sampLinear, float2(u, v), 0);
}

float4 main(float4 pos : SV_POSITION, float2 screenUv : TEXCOORD0) : SV_TARGET {
    float2 uv = screenUv;
    uv.x = spanParams.z + uv.x * spanParams.w;

    float3 col;
    if (audioParams.w >= 2.5f) {
        int sceneIdx = clamp(int(clockLayout.z + 0.5f), 0, 35);
        col = RenderBuiltinScene(uv, sceneIdx, clockLayout.w, max(clockLayout.y, 1.0f));
    } else {
        float srcAspect = sourceSize.x / max(sourceSize.y, 1.0f);
        float outAspect = (outputSize.x / max(spanParams.w, 1e-4f)) / max(outputSize.y, 1.0f);

        float2 framedUv = uv - 0.5f;
        int fit = int(panZoom.w + 0.5f);
        if (fit == 0) {
            if (outAspect > srcAspect) framedUv.y *= srcAspect / outAspect;
            else framedUv.x *= outAspect / srcAspect;
        } else if (fit == 1) {
            if (outAspect > srcAspect) framedUv.x *= outAspect / srcAspect;
            else framedUv.y *= srcAspect / outAspect;
        } else if (fit == 3) {
            framedUv = frac(uv * max(panZoom.z, 0.25f)) - 0.5f;
        }

        if (fit != 3) {
            framedUv /= max(panZoom.z, 0.1f);
            framedUv -= float2(panZoom.x, panZoom.y) * 0.5f;
            framedUv += float2(fxParams.z, fxParams.w);
        }
        framedUv += 0.5f;

        if (fit == 1 && (framedUv.x < 0.0f || framedUv.x > 1.0f || framedUv.y < 0.0f || framedUv.y > 1.0f)) {
            return float4(0.02f, 0.01f, 0.04f, 1.0f);
        }

        float2 sampleUv = (fit == 3) ? frac(framedUv) : saturate(framedUv);
        int filterMode = int(fxParams.y + 0.5f);
        col = SampleFiltered(sampleUv, filterMode);
        col = ApplyCAS(col, sampleUv, fxParams.x);
    }

    col = (col - 0.5f) * colorParams.y + 0.5f + colorParams.x;
    col.r += toneParams.x * 0.08f + toneParams.y * 0.04f;
    col.g -= toneParams.y * 0.04f;
    col.b -= toneParams.x * 0.08f;
    col = saturate(col);

    float luma = dot(col, float3(0.2126f, 0.7152f, 0.0722f));
    float satBoost = colorParams.z + audioParams.x * audioParams.y * 0.45f;
    col = lerp(float3(luma, luma, luma), col, satBoost);
    col = RotateHue(col, colorParams.w);
    col = saturate(col);

    col *= (1.0f - saturate(toneParams.w));

    float2 centered = screenUv - 0.5f;
    float distSq = dot(centered, centered) * 2.4f;
    float vig = 1.0f - saturate(distSq * toneParams.z);
    col *= vig;

    if (audioParams.y > 0.001f && audioParams.x > 0.001f) {
        float edgeMask = smoothstep(0.18f, 0.75f, length(centered));
        float3 purpleGlow = float3(0.66f, 0.33f, 0.97f);
        col = saturate(col + purpleGlow * edgeMask * audioParams.x * audioParams.y * 0.55f);
    }

    if (audioParams.z > 0.001f) {
        float bottomZone = smoothstep(0.82f, 1.0f, screenUv.y);
        float leftZone = (1.0f - smoothstep(0.0f, 0.16f, screenUv.x)) * 0.55f;
        float dimZone = saturate(max(bottomZone, leftZone)) * audioParams.z;
        col *= (1.0f - dimZone * 0.72f);
    }

    if (clockParams.w > 0.5f) {
        float2 boxOrigin = float2(0.835f, 0.045f);
        float2 boxSize = float2(0.135f, 0.055f);
        if (screenUv.x >= boxOrigin.x && screenUv.x <= boxOrigin.x + boxSize.x &&
            screenUv.y >= boxOrigin.y && screenUv.y <= boxOrigin.y + boxSize.y) {
            float2 local = (screenUv - boxOrigin) / boxSize;
            int hr = int(clockParams.x);
            int mn = int(clockParams.y);
            int bat = int(clockParams.z);

            int glyphs[9];
            glyphs[0] = hr / 10;
            glyphs[1] = hr % 10;
            glyphs[2] = 10;
            glyphs[3] = mn / 10;
            glyphs[4] = mn % 10;
            glyphs[5] = 12;
            glyphs[6] = (bat >= 100) ? 1 : (bat / 10);
            glyphs[7] = (bat >= 100) ? 0 : (bat % 10);
            glyphs[8] = 11;

            int slot = clamp(int(local.x * 9.0f), 0, 8);
            float2 cellUv = float2(frac(local.x * 9.0f), local.y);
            float alpha = SampleClockDigit(glyphs[slot], cellUv) * clockLayout.x;
            col = lerp(col, float3(0.95f, 0.91f, 1.0f), alpha);
        }
    }

    return float4(col, 1.0f);
}
