#version 330

in vec3 vDir;

uniform vec3 sunDir;
uniform float timeSec;
uniform float dayFactor;     // 1.0 at bright Himalayan midday
uniform float sunsetFactor;  // 1.0 at golden Kathmandu dusk/dawn
uniform float nightFactor;   // 1.0 at night / Load-Shedding
uniform float rainWetness;   // 1.0 during Monsoon rainstorm

out vec4 finalColor;

float hash21(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise2(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p)
{
    float v = 0.0;
    float amp = 0.5;
    for (int i = 0; i < 4; ++i)
    {
        v += amp * noise2(p);
        p = p * 2.04 + vec2(17.1, 31.7);
        amp *= 0.5;
    }
    return v;
}

void main()
{
    vec3 d = normalize(vDir);
    float h = clamp(d.y, -0.2, 1.0);
    vec3 L = normalize(sunDir);

    // 1. Crisp Himalayan Blue Day Sky
    vec3 dayZenith  = vec3(0.14, 0.42, 0.82);
    vec3 dayMid     = vec3(0.42, 0.68, 0.92);
    vec3 dayHorizon = vec3(0.80, 0.86, 0.90);

    // 2. Fiery Golden Kathmandu Sunset Sky
    vec3 duskZenith  = vec3(0.11, 0.19, 0.36);
    vec3 duskMid     = vec3(0.48, 0.34, 0.42);
    vec3 duskHorizon = vec3(0.96, 0.56, 0.30);

    // 3. Moody Night / Load-Shedding Sky
    vec3 nightZenith  = vec3(0.015, 0.024, 0.055);
    vec3 nightMid     = vec3(0.035, 0.052, 0.105);
    vec3 nightHorizon = vec3(0.09, 0.11, 0.17);

    vec3 zenith  = dayZenith * dayFactor + duskZenith * sunsetFactor + nightZenith * nightFactor;
    vec3 midCol  = dayMid * dayFactor + duskMid * sunsetFactor + nightMid * nightFactor;
    vec3 horizon = dayHorizon * dayFactor + duskHorizon * sunsetFactor + nightHorizon * nightFactor;

    // Monsoon overcast storm sky tint
    vec3 stormZenith  = mix(vec3(0.18, 0.22, 0.28), vec3(0.03, 0.04, 0.07), nightFactor);
    vec3 stormHorizon = mix(vec3(0.44, 0.48, 0.54), vec3(0.09, 0.11, 0.15), nightFactor);
    zenith  = mix(zenith, stormZenith, rainWetness * 0.78);
    midCol  = mix(midCol, mix(stormHorizon, stormZenith, 0.5), rainWetness * 0.75);
    horizon = mix(horizon, stormHorizon, rainWetness * 0.75);

    float t1 = smoothstep(-0.02, 0.22, h);
    float t2 = smoothstep(0.15, 0.72, h);
    vec3 sky = mix(horizon, midCol, t1);
    sky = mix(sky, zenith, t2);

    // Glowing Sun / Moon Disc + Mie Halo (softened behind monsoon clouds)
    float clearSky = 1.0 - rainWetness * 0.78;
    float sunDot = max(dot(d, L), 0.0);
    float sunHalo = pow(sunDot, 7.0) * 0.46 + pow(sunDot, 48.0) * 0.72;
    float sunDisc = smoothstep(0.9985, 0.9995, sunDot);
    vec3 daySunCol  = vec3(1.45, 1.35, 1.15);
    vec3 duskSunCol = vec3(1.55, 0.85, 0.42);
    vec3 moonCol    = vec3(0.65, 0.78, 1.05);
    vec3 sunCol = daySunCol * dayFactor + duskSunCol * sunsetFactor + moonCol * nightFactor;
    sky += sunCol * sunHalo * (1.0 - nightFactor * 0.50) * clearSky;
    sky += sunCol * sunDisc * 2.2 * clearSky;

    // Drifting Valley Clouds (thicker & faster during Monsoon Rain!)
    if (d.y > 0.03)
    {
        float cloudSpeed = mix(0.008, 0.024, rainWetness);
        vec2 cloudUV = d.xz / (d.y + 0.16) * 1.45 + vec2(timeSec * cloudSpeed, timeSec * 0.004);
        float c = fbm(cloudUV);
        float threshLo = mix(0.48, 0.24, rainWetness);
        float threshHi = mix(0.78, 0.62, rainWetness);
        float cloudMask = smoothstep(threshLo, threshHi, c) * smoothstep(0.03, 0.20, d.y);

        vec3 cLitDay  = vec3(0.96, 0.97, 0.99);
        vec3 cLitDusk = vec3(1.05, 0.68, 0.45);
        vec3 cLitNgt  = vec3(0.15, 0.19, 0.28);
        vec3 cloudLit = cLitDay * dayFactor + cLitDusk * sunsetFactor + cLitNgt * nightFactor;
        cloudLit = mix(cloudLit, mix(vec3(0.36, 0.40, 0.46), vec3(0.07, 0.09, 0.13), nightFactor), rainWetness * 0.82);

        vec3 cDrkDay  = vec3(0.64, 0.70, 0.78);
        vec3 cDrkDusk = vec3(0.28, 0.22, 0.30);
        vec3 cDrkNgt  = vec3(0.05, 0.07, 0.12);
        vec3 cloudDark = cDrkDay * dayFactor + cDrkDusk * sunsetFactor + cDrkNgt * nightFactor;
        cloudDark = mix(cloudDark, mix(vec3(0.18, 0.21, 0.26), vec3(0.03, 0.04, 0.07), nightFactor), rainWetness * 0.85);

        vec3 cloudCol = mix(cloudDark, cloudLit, smoothstep(0.40, 0.84, c) * (0.45 + 0.55 * pow(sunDot, 2.0)));
        sky = mix(sky, cloudCol, cloudMask * mix(0.72, 0.90, rainWetness));
    }

    // Crisp Night Stars (hidden when monsoon overcast)
    if (nightFactor > 0.15 && rainWetness < 0.75 && d.y > 0.10)
    {
        vec2 starCell = floor((d.xz / (d.y + 0.25)) * 180.0);
        float s = hash21(starCell);
        if (s > 0.994)
        {
            float twinkle = 0.65 + 0.35 * sin(timeSec * 3.0 + s * 200.0);
            sky += vec3(0.85, 0.92, 1.0) * twinkle * nightFactor * (1.0 - rainWetness) * smoothstep(0.10, 0.35, d.y);
        }
    }

    // 360-degree Kathmandu Valley Rim Hills + Towering Snow-Capped Northern Himalayas (Langtang / Ganesh Himal)!
    float az = atan(d.x, -d.z);
    // Broad northern Himalayan wall spanning WNW -> N -> ENE
    float northFactor = smoothstep(2.25, 0.22, abs(az));
    float peakMask = smoothstep(1.90, 0.08, abs(az));

    // Smooth continuous ridged fractal alpine skyline (zero vertical discontinuity seams!)
    float n1 = 1.0 - abs(noise2(vec2(az * 3.2 + 4.1, 1.7)) * 2.0 - 1.0);
    float n2 = 1.0 - abs(noise2(vec2(az * 7.8 + 9.3, 3.2)) * 2.0 - 1.0);
    float n3 = 1.0 - abs(noise2(vec2(az * 18.5 + 2.4, 6.1)) * 2.0 - 1.0);
    float n4 = 1.0 - abs(noise2(vec2(az * 38.0 + 5.7, 9.4)) * 2.0 - 1.0);
    float ridgeShape = pow(n1, 1.45) * 0.095 + pow(n2, 1.55) * 0.048 + n3 * 0.020 + n4 * 0.008;
    float himalRidge = 0.068 + (0.088 + ridgeShape) * northFactor;

    if (d.y < himalRidge && d.y > -0.05)
    {
        // Smooth finite-difference ridge slope for sunlit rose-gold east/west facets & glacier-blue shadows
        float eps = 0.018;
        float rL = (1.0 - abs(noise2(vec2((az - eps) * 3.2 + 4.1, 1.7)) * 2.0 - 1.0)) * 0.65
                 + (1.0 - abs(noise2(vec2((az - eps) * 7.8 + 9.3, 3.2)) * 2.0 - 1.0)) * 0.35;
        float rR = (1.0 - abs(noise2(vec2((az + eps) * 3.2 + 4.1, 1.7)) * 2.0 - 1.0)) * 0.65
                 + (1.0 - abs(noise2(vec2((az + eps) * 7.8 + 9.3, 3.2)) * 2.0 - 1.0)) * 0.35;
        float slope = clamp((rR - rL) * 10.5, -1.0, 1.0);
        // Subtle alpine rock-rib relief along the mountain face
        float rockRib = fbm(vec2(az * 24.0, d.y * 42.0));
        float sunFace = clamp(0.52 + slope * 0.44 + (rockRib - 0.5) * 0.24, 0.14, 1.0);
        float snowLine = smoothstep(himalRidge - 0.115 - rockRib * 0.025, himalRidge - 0.022, d.y) * (0.40 + 0.60 * peakMask);

        vec3 rockDay  = vec3(0.28, 0.38, 0.54) * (0.72 + 0.36 * sunFace);
        vec3 rockDusk = vec3(0.30, 0.24, 0.40) * (0.72 + 0.36 * sunFace);
        vec3 rockNgt  = vec3(0.045, 0.065, 0.12);
        vec3 rockCol  = rockDay * dayFactor + rockDusk * sunsetFactor + rockNgt * nightFactor;

        vec3 snowLitDay  = vec3(1.00, 1.00, 1.02);
        vec3 snowShdDay  = vec3(0.52, 0.68, 0.92);
        vec3 snowDay     = mix(snowShdDay, snowLitDay, sunFace);

        vec3 snowLitDusk = vec3(1.12, 0.78, 0.58); // Iconic Himalayan rose-gold alpenglow!
        vec3 snowShdDusk = vec3(0.38, 0.36, 0.58);
        vec3 snowDusk    = mix(snowShdDusk, snowLitDusk, sunFace);

        vec3 snowNgt  = vec3(0.26, 0.34, 0.50) * (0.75 + 0.25 * sunFace);
        vec3 snowCol  = snowDay * dayFactor + snowDusk * sunsetFactor + snowNgt * nightFactor;

        vec3 peakCol = mix(rockCol, snowCol, clamp(snowLine * 0.98, 0.0, 1.0));
        // Keep summits crisp while blending foothills gently into golden valley mist
        float baseHaze = smoothstep(himalRidge - 0.025, 0.02, d.y) * 0.28;
        peakCol = mix(peakCol, horizon, clamp(baseHaze + rainWetness * 0.68, 0.0, 0.92));
        sky = mix(sky, peakCol, smoothstep(himalRidge, himalRidge - 0.0035, d.y));
    }

    // Mid-distance forested Kathmandu Valley rim (Shivapuri North, Phulchoki South-East, Chandragiri SW)
    float midRim = 0.074 + 0.020 * sin(az * 3.0 + 0.8) + 0.013 * sin(az * 8.0 - 0.6) + 0.007 * sin(az * 17.0 + 1.4);
    if (d.y < midRim && d.y > -0.05)
    {
        vec3 rimDay  = vec3(0.23, 0.38, 0.38);
        vec3 rimDusk = vec3(0.26, 0.23, 0.34);
        vec3 rimNgt  = vec3(0.04, 0.055, 0.10);
        vec3 rimCol  = rimDay * dayFactor + rimDusk * sunsetFactor + rimNgt * nightFactor;
        vec3 hazeRim = mix(horizon * 0.82, rimCol, smoothstep(0.01, midRim, d.y));
        hazeRim = mix(hazeRim, horizon, rainWetness * 0.55);
        sky = mix(sky, hazeRim, smoothstep(midRim, midRim - 0.005, d.y));
    }

    // Closer lush terraced Kathmandu foothills (Nagarjun / Swayambhu ridge / Chobar / Gokarna)
    float hillRidge = 0.046 + 0.014 * sin(az * 4.0 + 1.3) + 0.009 * sin(az * 11.0 - 0.4);
    if (d.y < hillRidge)
    {
        vec3 hillDay  = vec3(0.21, 0.36, 0.26);
        vec3 hillDusk = vec3(0.22, 0.20, 0.26);
        vec3 hillNgt  = vec3(0.032, 0.046, 0.082);
        vec3 hillCol  = hillDay * dayFactor + hillDusk * sunsetFactor + hillNgt * nightFactor;
        vec3 hazeHill = mix(horizon * 0.72, hillCol, smoothstep(-0.01, hillRidge, d.y));
        sky = mix(sky, hazeHill, smoothstep(hillRidge, hillRidge - 0.004, d.y));
    }

    finalColor = vec4(sky, 1.0);
}
