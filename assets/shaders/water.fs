#version 330

in vec3 fragPosition;
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec4 fragColor;
in vec4 fragPosLightSpace;
in float fragWaveHeight;

uniform sampler2D shadowMap;
uniform int shadowMapResolution;
uniform int shadowQuality;

uniform vec3 viewPos;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 skyAmbient;
uniform vec3 groundAmbient;
uniform vec3 skyHorizonColor;
uniform vec3 fogColor;
uniform vec3 fogHorizonSunColor;
uniform float fogDensity;
uniform float timeSec;
uniform float dayFactor;
uniform float sunsetFactor;
uniform float nightFactor;
uniform float loadShedding;
uniform float rainWetness;

#define MAX_LIGHTS 8
uniform int numLights;
uniform vec4 lightPosRange[MAX_LIGHTS];
uniform vec4 lightColorInt[MAX_LIGHTS];

out vec4 finalColor;

float hash21(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0); // Quintic C2 interpolation (zero blocky ridges!)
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
    mat2 rot = mat2(0.80, -0.60, 0.60, 0.80);
    for (int i = 0; i < 4; ++i)
    {
        v += amp * valueNoise(p);
        p = rot * (p * 2.02) + vec2(17.3, 29.1);
        amp *= 0.5;
    }
    return v;
}

// Smooth C2 multi-directional analytical wave height + exact analytic gradient (no grid artifacts or zebra glare!)
// Returns vec3(gradX, gradZ, height01)
vec3 ComputeWaveGrad(vec2 wp, vec2 fDir, float t, float isRiver, float microWeight)
{
    vec2 fPerp = vec2(-fDir.y, fDir.x);
    float flowSpd = mix(0.28, 1.55, isRiver);

    // Subtle organic domain warp so sine trains never look periodic
    float warp = (valueNoise(wp * 0.09 - fDir * (t * 0.25)) - 0.5) * 2.6;

    vec2 g = vec2(0.0);
    float h = 0.0;

    // 6 well-spread wave trains: omnidirectional on calm ponds (zero horizontal banding!), flowing downstream on rivers
    vec2 dirs[6];
    dirs[0] = normalize(mix(vec2( 0.94,  0.34), fDir * 0.92 + fPerp * 0.38, isRiver));
    dirs[1] = normalize(mix(vec2(-0.52,  0.85), fDir * 0.80 - fPerp * 0.60, isRiver));
    dirs[2] = normalize(mix(vec2( 0.28, -0.96), fDir * 0.35 + fPerp * 0.94, isRiver));
    dirs[3] = normalize(mix(vec2(-0.88, -0.47), -fDir * 0.42 + fPerp * 0.91, isRiver));
    dirs[4] = normalize(mix(vec2( 0.71,  0.70), fDir * 0.97 - fPerp * 0.24, isRiver));
    dirs[5] = normalize(mix(vec2(-0.22,  0.97), fDir * 0.58 + fPerp * 0.81, isRiver));

    float freqs[6];
    freqs[0] = 0.28;
    freqs[1] = 0.49;
    freqs[2] = 0.82;
    freqs[3] = 1.32;
    freqs[4] = 2.15;
    freqs[5] = 3.40;

    float amps[6];
    amps[0] = mix(0.14, 0.26, isRiver);
    amps[1] = mix(0.12, 0.20, isRiver);
    amps[2] = mix(0.09, 0.13, isRiver);
    amps[3] = mix(0.06, 0.085, isRiver) * (0.45 + 0.55 * microWeight);
    amps[4] = 0.040 * microWeight;
    amps[5] = 0.022 * microWeight;

    float speeds[6];
    speeds[0] = 1.05 * flowSpd;
    speeds[1] = 1.38 * flowSpd;
    speeds[2] = 1.18 + 0.62 * isRiver;
    speeds[3] = 1.65 + 0.82 * isRiver;
    speeds[4] = 2.15 + 1.05 * isRiver;
    speeds[5] = 2.75 + 1.20 * isRiver;

    for (int i = 0; i < 6; ++i)
    {
        float phase = dot(wp, dirs[i]) * freqs[i] - t * speeds[i] + warp * (0.55 + 0.16 * float(i));
        float s = sin(phase);
        float c = cos(phase);
        float a = amps[i];
        h += s * a;
        // Analytical derivative of a * sin(dot(wp, d) * f + ...)
        g += dirs[i] * (c * a * freqs[i]);
    }

    return vec3(g.x, g.y, clamp(h * 0.55 + 0.5, 0.0, 1.0));
}

float ComputeShadow(vec4 posLightSpace, vec3 normal, vec3 lightDir)
{
    if (shadowQuality <= 0) return 0.0;

    vec3 projCoords = posLightSpace.xyz / posLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;

    if (projCoords.z > 1.0 || projCoords.x < 0.01 || projCoords.x > 0.99 ||
        projCoords.y < 0.01 || projCoords.y > 0.99)
    {
        return 0.0;
    }

    float ndotl = max(dot(normal, lightDir), 0.0);
    float bias = max(0.0018 * (1.0 - ndotl), 0.00045);
    float currentDepth = projCoords.z - bias;

    float shadow = 0.0;
    if (shadowQuality == 1)
    {
        shadow = (currentDepth > texture(shadowMap, projCoords.xy).r) ? 1.0 : 0.0;
    }
    else
    {
        vec2 texelSize = 1.0 / vec2(float(shadowMapResolution));
        float ang = fract(sin(dot(floor(gl_FragCoord.xy), vec2(12.9898, 78.233))) * 43758.5453) * 6.2831853;
        float ca = cos(ang);
        float sa = sin(ang);
        mat2 rot = mat2(ca, -sa, sa, ca);
        const vec2 poisson4[4] = vec2[4](
            vec2(-0.65, -0.35),
            vec2( 0.72, -0.28),
            vec2(-0.28,  0.74),
            vec2( 0.42,  0.64)
        );
        for (int i = 0; i < 4; ++i)
        {
            vec2 off = (rot * poisson4[i]) * texelSize * 1.35;
            shadow += (currentDepth > texture(shadowMap, projCoords.xy + off).r) ? 1.0 : 0.0;
        }
        shadow *= 0.25;
    }

    vec2 edge = abs(projCoords.xy - 0.5) * 2.0;
    float edgeFade = 1.0 - smoothstep(0.84, 0.99, max(edge.x, edge.y));
    return shadow * edgeFade;
}

// Smooth, luminous Himalayan sky & cloud reflection (no harsh dark horizon cliff or grey stripes!)
vec3 SampleSkyReflection(vec3 R, vec3 L)
{
    // Gently bias grazing R.y upward so low eye-level views reflect smooth sky & clouds seamlessly
    float h = clamp(R.y * 1.18 + 0.08, 0.0, 1.0);

    vec3 dayZenith  = vec3(0.16, 0.44, 0.80);
    vec3 dayMid     = vec3(0.36, 0.64, 0.88);
    vec3 dayHorizon = vec3(0.62, 0.80, 0.90);

    vec3 duskZenith  = vec3(0.14, 0.28, 0.52);
    vec3 duskMid     = vec3(0.38, 0.46, 0.64);
    vec3 duskHorizon = vec3(0.76, 0.56, 0.42);

    vec3 nightZenith  = vec3(0.025, 0.045, 0.095);
    vec3 nightMid     = vec3(0.048, 0.078, 0.150);
    vec3 nightHorizon = vec3(0.095, 0.130, 0.210);

    vec3 zenith  = dayZenith * dayFactor + duskZenith * sunsetFactor + nightZenith * nightFactor;
    vec3 midCol  = dayMid * dayFactor + duskMid * sunsetFactor + nightMid * nightFactor;
    vec3 horizon = dayHorizon * dayFactor + duskHorizon * sunsetFactor + nightHorizon * nightFactor;

    vec3 stormZenith  = mix(vec3(0.22, 0.29, 0.38), vec3(0.035, 0.055, 0.095), nightFactor);
    vec3 stormHorizon = mix(vec3(0.46, 0.52, 0.58), vec3(0.09, 0.12, 0.18), nightFactor);
    zenith  = mix(zenith, stormZenith, rainWetness * 0.72);
    midCol  = mix(midCol, mix(stormHorizon, stormZenith, 0.5), rainWetness * 0.70);
    horizon = mix(horizon, stormHorizon, rainWetness * 0.70);

    vec3 sky = mix(horizon, midCol, smoothstep(0.0, 0.34, h));
    sky = mix(sky, zenith, smoothstep(0.24, 0.82, h));

    // Soft drifting Himalayan clouds reflected on the water
    vec2 cloudUV = R.xz / (h + 0.32) * 0.85 + vec2(timeSec * 0.010, timeSec * 0.004);
    float c = valueNoise(cloudUV) * 0.65 + valueNoise(cloudUV * 2.1 + vec2(5.1, 8.3)) * 0.35;
    float cMask = smoothstep(0.52, 0.84, c) * smoothstep(0.08, 0.32, h);
    vec3 cLit = vec3(0.90, 0.93, 0.96) * dayFactor + vec3(0.92, 0.68, 0.48) * sunsetFactor + vec3(0.16, 0.21, 0.32) * nightFactor;
    sky = mix(sky, cLit, cMask * 0.34 * (1.0 - rainWetness * 0.5));

    // Warm sun / moon reflection path
    float sunDot = max(dot(R, L), 0.0);
    float clearSky = 1.0 - rainWetness * 0.78;
    vec3 glowCol = vec3(1.18, 1.08, 0.90) * dayFactor + vec3(1.22, 0.74, 0.38) * sunsetFactor + vec3(0.55, 0.72, 1.0) * nightFactor;
    sky += glowCol * (pow(sunDot, 14.0) * 0.24 + pow(sunDot, 84.0) * 0.58) * clearSky;

    return sky;
}

void main()
{
    vec3 viewVec = viewPos - fragPosition;
    float viewDist = length(viewVec);
    vec3 V = viewVec / max(viewDist, 0.0001);
    vec3 L = normalize(sunDir);

    float depth = clamp(fragColor.r, 0.0, 1.0);
    float isRiver = clamp(fragColor.g, 0.0, 1.0);
    float pierWake = clamp(fragColor.b, 0.0, 1.0);

    float flowLen = length(fragTexCoord);
    vec2 fDir = (flowLen > 0.05) ? (fragTexCoord / flowLen) : vec2(0.7071, 0.7071);

    // 1. Smooth Analytic Wave Normals (silky natural ripples — zero horizontal stripes!)
    float detailFade = 1.0 - smoothstep(35.0, 210.0, viewDist);
    float microFade = 1.0 - smoothstep(16.0, 110.0, viewDist);
    vec2 wp = fragPosition.xz;

    vec3 wg = ComputeWaveGrad(wp, fDir, timeSec, isRiver, microFade);
    float waveH01 = wg.z;

    float chopStrength = mix(0.11, 0.21, isRiver) * (0.45 + 0.55 * detailFade) * (1.0 + 0.30 * rainWetness + 0.65 * pierWake);
    vec3 N = normalize(vec3(-wg.x * chopStrength, 1.0, -wg.y * chopStrength));

    // Expanding concentric raindrop splash rings during monsoon rain
    if (rainWetness > 0.02 && viewDist < 85.0)
    {
        vec2 rGrid = wp * 0.68;
        vec2 cellUV = fract(rGrid) - 0.5;
        vec2 cellID = floor(rGrid);
        float phase = fract(timeSec * 1.65 + hash21(cellID));
        float rDist = length(cellUV);
        float ring = sin((rDist - phase * 0.52) * 36.0) * exp(-rDist * 7.5) * (1.0 - phase);
        float rFade = (1.0 - smoothstep(22.0, 82.0, viewDist)) * rainWetness;
        vec2 rDir = cellUV / max(rDist, 0.001);
        N = normalize(N + vec3(rDir.x, 0.0, rDir.y) * ring * 0.20 * rFade);
    }

    // 2. Crisp 9-tap Bridge, Pier, Building & Embankment Shadows onto the water
    float shadow = ComputeShadow(fragPosLightSpace, vec3(0.0, 1.0, 0.0), L);
    float rainShadowDamp = 1.0 - 0.45 * rainWetness;
    float sunVis = 1.0 - shadow * (1.0 - 0.18 * nightFactor) * rainShadowDamp;

    // 3. Rich, Luminous Kathmandu Water Body Colors:
    //    - Sacred Ponds (Rani Pokhari, Kamalpokhari, Nagpokhari): Vivid temple turquoise-emerald & deep teal
    //    - Kathmandu Rivers (Bagmati, Bishnumati, Dhobi Khola): Clear Himalayan snowmelt jade-teal / slate-aqua
    vec3 shallowDay   = mix(vec3(0.12, 0.50, 0.50), vec3(0.16, 0.42, 0.40), isRiver);
    vec3 deepDay      = mix(vec3(0.04, 0.26, 0.36), vec3(0.055, 0.23, 0.28), isRiver);

    vec3 shallowDusk  = mix(vec3(0.10, 0.40, 0.44), vec3(0.14, 0.34, 0.35), isRiver);
    vec3 deepDusk     = mix(vec3(0.04, 0.21, 0.32), vec3(0.055, 0.19, 0.26), isRiver);

    vec3 shallowNight = vec3(0.025, 0.075, 0.115);
    vec3 deepNight    = vec3(0.012, 0.036, 0.072);

    vec3 shallowCol = shallowDay * dayFactor + shallowDusk * sunsetFactor + shallowNight * nightFactor;
    vec3 deepCol    = deepDay * dayFactor + deepDusk * sunsetFactor + deepNight * nightFactor;

    // Monsoon cools and deepens tone slightly
    shallowCol = mix(shallowCol, shallowCol * vec3(0.84, 0.88, 0.88), rainWetness * 0.45);
    deepCol    = mix(deepCol, deepCol * vec3(0.80, 0.86, 0.90), rainWetness * 0.40);

    // Beer-Lambert exponential depth absorption
    float absorb = 1.0 - exp(-depth * 2.8);
    vec3 waterBody = mix(shallowCol, deepCol, absorb);

    // Subtle sunlit underwater pebble/stone caustics near shallow margins (0..0.48 depth)
    float bedVis = (1.0 - smoothstep(0.0, 0.48, depth)) * (1.0 - nightFactor * 0.85);
    if (bedVis > 0.01 && viewDist < 120.0)
    {
        float siltN = valueNoise(wp * 0.45) * 0.6 + valueNoise(wp * 1.15) * 0.4;
        float caust1 = valueNoise(wp * 0.95 + fDir * (timeSec * 0.55));
        float caust2 = valueNoise(wp * 1.45 - fDir * (timeSec * 0.42) + vec2(4.7, 9.2));
        float caustic = smoothstep(0.42, 0.82, caust1 * caust2 * 1.85) * sunVis * (1.0 - rainWetness * 0.6);
        vec3 pebbleBed = mix(vec3(0.16, 0.26, 0.24), vec3(0.24, 0.34, 0.30), siltN);
        waterBody = mix(waterBody, pebbleBed + vec3(0.16, 0.32, 0.30) * caustic, bedVis * 0.42);
    }

    // Shoreline Embankment Ambient Occlusion: frames water right beside stone walls & brick ghats
    float shoreAO = mix(0.62, 1.0, smoothstep(0.0, 0.22, depth));

    float ndotl = max(dot(N, L), 0.0);
    vec3 ambLit = max(skyAmbient, vec3(0.26, 0.30, 0.36) * (1.0 - nightFactor * 0.82));
    vec3 bodyLit = waterBody * (ambLit * 1.15 + sunColor * ndotl * sunVis * 0.85) * shoreAO;

    // Backlit turquoise-emerald subsurface scatter on wave crests
    float sssAlign = pow(max(dot(V, -L + N * 0.28), 0.0), 3.2);
    vec3 sssGlow = vec3(0.08, 0.44, 0.44) * sunColor * sssAlign * waveH01 * sunVis * (dayFactor + sunsetFactor * 0.7) * 0.36;

    // 4. Balanced Physical Schlick Fresnel (keeps rich water color clearly visible even at grazing eye-level!)
    float ndotv = max(dot(N, V), 0.001);
    float fresnel = 0.04 + 0.96 * pow(1.0 - ndotv, 4.2);
    fresnel = clamp(fresnel * mix(0.50, 0.58, sunsetFactor + nightFactor * 0.35), 0.05, 0.56);
    fresnel *= mix(0.65, 1.0, smoothstep(0.0, 0.18, depth));

    vec3 R = reflect(-V, N);
    R.y = max(R.y, 0.04);
    vec3 skyRefl = SampleSkyReflection(R, L);
    skyRefl *= mix(1.0, 0.55, shadow * 0.70);

    vec3 color = mix(bodyLit + sssGlow, skyRefl, fresnel);

    // 5. Crisp Sun / Moon Specular Glint Path (realistic narrow sparkles!)
    vec3 H = normalize(L + V);
    float ndoth = max(dot(N, H), 0.0);
    float clearSky = 1.0 - rainWetness * 0.78;
    float tightGlint = pow(ndoth, 160.0) * 1.15 + pow(ndoth, 480.0) * 2.40;
    vec3 glitterTint = mix(sunColor, vec3(1.28, 0.84, 0.46), sunsetFactor * 0.60);
    color += glitterTint * tightGlint * sunVis * clearSky * shoreAO * (0.50 + 0.50 * (1.0 - nightFactor * 0.45));

    // 6. Real-Time Dynamic Point Light Shimmer (bridge lamps, headlights, sirens reflecting on ripples!)
    vec3 pointRefl = vec3(0.0);
    for (int i = 0; i < MAX_LIGHTS; ++i)
    {
        if (i >= numLights) break;
        vec3 lPos = lightPosRange[i].xyz;
        float range = lightPosRange[i].w * 1.45;
        vec3 toLight = lPos - fragPosition;
        float distSq = dot(toLight, toLight);
        float rangeSq = range * range;
        if (distSq < rangeSq && distSq > 0.0001)
        {
            float dist = sqrt(distSq);
            vec3 lDir = toLight / dist;
            float atten = 1.0 - (dist / range);
            atten = atten * atten;

            vec3 pH = normalize(lDir + V);
            float pSpecBroad = pow(max(dot(N, pH), 0.0), 48.0) * 0.55;
            float pSpecSharp = pow(max(dot(N, pH), 0.0), 220.0) * 1.95;
            vec3 lCol = lightColorInt[i].rgb * lightColorInt[i].w;
            pointRefl += lCol * (pSpecBroad + pSpecSharp + 0.05 * waterBody) * atten;
        }
    }
    color += pointRefl;

    // 7. Restrained, Crisp Waterline Ripple & Bridge-Pier Whitewater Wakes (NO messy milk-foam carpet!)
    float foamNoise = fbm(wp * 0.75 - fDir * (timeSec * mix(0.22, 1.45, isRiver)));
    // Thin crisp waterline right where water meets stone embankments / brick ghats (depth 0..0.11)
    float edgeZone = 1.0 - smoothstep(0.0, 0.11, depth);
    float lapRipple = smoothstep(0.55, 0.88, sin(depth * 42.0 - timeSec * 2.2 + foamNoise * 4.0) * 0.5 + 0.5);
    float edgeFoam = edgeZone * smoothstep(0.46, 0.82, foamNoise + edgeZone * 0.30) * (0.35 + 0.65 * lapRipple) * 0.42;

    // Localized churning whitewater foam swirling around concrete river bridge piers!
    float wakeFoam = pierWake * smoothstep(0.32, 0.70, foamNoise + pierWake * 0.38) * 0.82;

    float totalFoam = clamp(edgeFoam + wakeFoam, 0.0, 0.82);
    vec3 foamLit = (skyAmbient * 0.80 + sunColor * (0.30 + 0.70 * sunVis) * 0.65);
    vec3 foamCol = vec3(0.86, 0.90, 0.92) * clamp(foamLit, vec3(0.08), vec3(1.15));
    color = mix(color, foamCol, totalFoam);

    // 8. Atmospheric Kathmandu Valley Haze + Sunset Mie In-Scattering (matches world.fs)
    float fogFactor = 1.0 - exp(-pow(viewDist * fogDensity, 1.45));
    fogFactor = clamp(fogFactor, 0.0, 0.96);

    vec3 viewDir = normalize(fragPosition - viewPos);
    float sunAlign = pow(max(dot(viewDir, L), 0.0), 5.0);
    vec3 finalFog = mix(fogColor, fogHorizonSunColor, sunAlign * (1.0 - nightFactor * 0.85) * (1.0 - rainWetness * 0.7));

    color = mix(color, finalFog, fogFactor);
    finalColor = vec4(color, 1.0);
}
