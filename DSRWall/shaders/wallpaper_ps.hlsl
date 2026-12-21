cbuffer WallpaperCB : register(b0) {
    float4 sourceSize;       // xy = w, h; zw = 1/w, 1/h
    float4 outputSize;       // xy = w, h; zw = 1/w, 1/h
    float4 panZoom;          // x = panX, y = panY, z = zoom, w = fitMode (0=Cover,1=Contain,2=Stretch,3=Tile)
    float4 colorParams;      // x = brightness, y = contrast, z = saturation, w = hueShiftRad
    float4 toneParams;       // x = temperature, y = tint, z = vignette, w = nightDim
    float4 fxParams;         // x = casSharpness, y = scaleFilter (0=Bilinear,1=Bicubic,2=Lanczos), z = parallaxX, w = parallaxY
    float4 audioParams;      // x = audioEnergy, y = audioIntensity, z = readabilityStrength, w = inputMode (0=NV12, 1=RGBA, 2=P010)
    float4 spanParams;       // x = hdrEnabled, y = bt2020, z = spanOffsetX, w = spanScaleX
    float4 clockParams;      // x = hour24, y = minute, z = batteryPct, w = clockEnabled
    float4 clockLayout;      // x = opacity, y = aspect, z = unused, w = unused
};

Texture2D<float>  texY          : register(t0);
Texture2D<float2> texUV         : register(t1);
Texture2D<float4> texRGBA       : register(t2);
Texture2D<float>  texClockAtlas : register(t3);

SamplerState sampLinear : register(s0);
SamplerState sampPoint  : register(s1);

static const float PI = 3.14159265359f;

float3 YUVToRGB(float y, float2 uv, bool bt2020) {
    // Studio range Y [16/255..235/255], UV [16/255..240/255]
    float yy = (y - 0.0627451f) * 1.16438356f;
    float cb = uv.x - 0.50196078f;
    float cr = uv.y - 0.50196078f;

    float3 rgb;
    if (bt2020) {
        rgb.r = yy + 1.67867f * cr;
        rgb.g = yy - 0.18733f * cb - 0.65042f * cr;
        rgb.b = yy + 2.14177f * cb;
    } else {
        // BT.709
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
    // 14 glyphs packed horizontally in texClockAtlas (0..9, ':', '%', ' ', '-')
    float u = (float(glyphIndex) + saturate(cellUv.x)) / 14.0f;
    float v = saturate(cellUv.y);
    return texClockAtlas.SampleLevel(sampLinear, float2(u, v), 0);
}

float4 main(float4 pos : SV_POSITION, float2 screenUv : TEXCOORD0) : SV_TARGET {
    // Spanned multi-monitor UV remap
    float2 uv = screenUv;
    uv.x = spanParams.z + uv.x * spanParams.w;

    // Fit mode framing
    float srcAspect = sourceSize.x / max(sourceSize.y, 1.0f);
    float outAspect = (outputSize.x / max(spanParams.w, 1e-4f)) / max(outputSize.y, 1.0f);

    float2 framedUv = uv - 0.5f;
    int fit = int(panZoom.w + 0.5f);
    if (fit == 0) {
        // Cover
        if (outAspect > srcAspect) framedUv.y *= srcAspect / outAspect;
        else framedUv.x *= outAspect / srcAspect;
    } else if (fit == 1) {
        // Contain
        if (outAspect > srcAspect) framedUv.x *= outAspect / srcAspect;
        else framedUv.y *= srcAspect / outAspect;
    } else if (fit == 3) {
        // Tile
        framedUv = frac(uv * max(panZoom.z, 0.25f)) - 0.5f;
    }

    if (fit != 3) {
        framedUv /= max(panZoom.z, 0.1f);
        framedUv -= float2(panZoom.x, panZoom.y) * 0.5f;
        framedUv += float2(fxParams.z, fxParams.w); // Opt-in Parallax shift
    }
    framedUv += 0.5f;

    // Contain letterbox check
    if (fit == 1 && (framedUv.x < 0.0f || framedUv.x > 1.0f || framedUv.y < 0.0f || framedUv.y > 1.0f)) {
        return float4(0.02f, 0.01f, 0.04f, 1.0f);
    }

    float2 sampleUv = (fit == 3) ? frac(framedUv) : saturate(framedUv);

    int filterMode = int(fxParams.y + 0.5f);
    float3 col = SampleFiltered(sampleUv, filterMode);
    col = ApplyCAS(col, sampleUv, fxParams.x);

    // Color grading: Brightness, Contrast, Temperature, Tint, Saturation, Hue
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

    // Night / Dark-theme comfort dim
    col *= (1.0f - saturate(toneParams.w));

    // Edge vignette + audio-reactive liquid purple ambient pulse
    float2 centered = screenUv - 0.5f;
    float distSq = dot(centered, centered) * 2.4f;
    float vig = 1.0f - saturate(distSq * toneParams.z);
    col *= vig;

    if (audioParams.y > 0.001f && audioParams.x > 0.001f) {
        float edgeMask = smoothstep(0.18f, 0.75f, length(centered));
        float3 purpleGlow = float3(0.66f, 0.33f, 0.97f); // #A855F7
        col = saturate(col + purpleGlow * edgeMask * audioParams.x * audioParams.y * 0.55f);
    }

    // Taskbar & desktop icon readability zone (soft bottom & left gradient)
    if (audioParams.z > 0.001f) {
        float bottomZone = smoothstep(0.82f, 1.0f, screenUv.y);
        float leftZone = (1.0f - smoothstep(0.0f, 0.16f, screenUv.x)) * 0.55f;
        float dimZone = saturate(max(bottomZone, leftZone)) * audioParams.z;
        col *= (1.0f - dimZone * 0.72f);
    }

    // Opt-in minimal GPU clock & battery % overlay (top-right safe corner)
    if (clockParams.w > 0.5f) {
        float2 boxOrigin = float2(0.835f, 0.045f);
        float2 boxSize = float2(0.135f, 0.055f);
        if (screenUv.x >= boxOrigin.x && screenUv.x <= boxOrigin.x + boxSize.x &&
            screenUv.y >= boxOrigin.y && screenUv.y <= boxOrigin.y + boxSize.y) {
            float2 local = (screenUv - boxOrigin) / boxSize;
            int hr = int(clockParams.x);
            int mn = int(clockParams.y);
            int bat = int(clockParams.z);

            // 9 slots: H H : M M   B B %
            int glyphs[9];
            glyphs[0] = hr / 10;
            glyphs[1] = hr % 10;
            glyphs[2] = 10; // ':'
            glyphs[3] = mn / 10;
            glyphs[4] = mn % 10;
            glyphs[5] = 12; // ' '
            glyphs[6] = (bat >= 100) ? 1 : (bat / 10);
            glyphs[7] = (bat >= 100) ? 0 : (bat % 10);
            glyphs[8] = 11; // '%'

            int slot = clamp(int(local.x * 9.0f), 0, 8);
            float2 cellUv = float2(frac(local.x * 9.0f), local.y);
            float alpha = SampleClockDigit(glyphs[slot], cellUv) * clockLayout.x;
            col = lerp(col, float3(0.95f, 0.91f, 1.0f), alpha);
        }
    }

    return float4(col, 1.0f);
}
