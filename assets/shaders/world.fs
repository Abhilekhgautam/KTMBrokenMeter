#version 330

in vec3 fragPosition;
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec4 fragColor;
in vec4 fragPosLightSpace;

uniform sampler2D texture0;
uniform sampler2D shadowMap;
uniform vec4 colDiffuse;

uniform int shadowPass;
uniform int shadowMapResolution;
uniform int shadowQuality; // 0 = Off (LOW), 1 = 1-tap (MED), 2 = 5-tap PCF (HIGH)

uniform vec3 viewPos;
uniform vec3 sunDir;       // Normalized vector pointing TOWARD the sun/moon
uniform vec3 sunColor;
uniform vec3 skyAmbient;
uniform vec3 groundAmbient;
uniform vec3 skyHorizonColor;
uniform vec3 fogColor;
uniform vec3 fogHorizonSunColor;
uniform float fogDensity;
uniform float timeSec;
uniform float nightFactor;  // 0.0 = bright day, 0.5 = sunset, 1.0 = night
uniform float loadShedding; // 0.0 = power ON, 1.0 = Load-Shedding blackout
uniform float rainWetness;  // 0.0 = dry, 1.0 = soaked Kathmandu monsoon rain

// x = roughness (0.06..1.0), y = specular strength (0.0..1.0),
// z = emissiveMode (0=none, 1=facade windows, 2=backlit billboard),
// w = useVertexColorEmissive (1.0 = fragColor.a < 0.85 is emissive)
uniform vec4 matProps;

// Dynamic real-time point lights (headlights, streetlamps, police sirens, burning Banda fires)
#define MAX_LIGHTS 8
uniform int numLights;
uniform vec4 lightPosRange[MAX_LIGHTS];   // xyz = world pos, w = radius
uniform vec4 lightColorInt[MAX_LIGHTS];   // rgb = color, w = intensity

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
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float ComputeShadow(vec4 posLightSpace, vec3 normal, vec3 lightDir)
{
    if (shadowQuality <= 0) return 0.0;

    float ndotl = dot(normal, lightDir);
    if (ndotl <= 0.005) return 0.0; // Surface faces away from sun — diffuse/specular already zero!

    vec3 projCoords = posLightSpace.xyz / posLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;

    if (projCoords.z > 1.0 || projCoords.x < 0.01 || projCoords.x > 0.99 ||
        projCoords.y < 0.01 || projCoords.y > 0.99)
    {
        return 0.0;
    }

    float bias = max(0.00145 * (1.0 - ndotl), 0.00032);
    float currentDepth = projCoords.z - bias;

    float shadow = 0.0;
    if (shadowQuality == 1)
    {
        shadow = (currentDepth > texture(shadowMap, projCoords.xy).r) ? 1.0 : 0.0;
    }
    else
    {
        // Fast 4-tap rotated Poisson disk PCF (smooth crisp shadows at <45% bandwidth of 9-tap on iGPUs!)
        vec2 texelSize = 1.45 / vec2(float(shadowMapResolution));
        float angle = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) * 6.2831853;
        float ca = cos(angle);
        float sa = sin(angle);
        mat2 rot = mat2(ca, -sa, sa, ca);

        const vec2 poisson[4] = vec2[4](
            vec2(-0.6134,  0.6175),
            vec2( 0.6457,  0.5286),
            vec2(-0.7189, -0.3306),
            vec2( 0.3542, -0.8021)
        );
        for (int i = 0; i < 4; ++i)
        {
            vec2 off = (rot * poisson[i]) * texelSize;
            shadow += (currentDepth > texture(shadowMap, projCoords.xy + off).r) ? 1.0 : 0.0;
        }
        shadow *= 0.25;
    }

    vec2 edge = abs(projCoords.xy - 0.5) * 2.0;
    float edgeFade = 1.0 - smoothstep(0.82, 0.99, max(edge.x, edge.y));
    return shadow * edgeFade;
}

void main()
{
    if (shadowPass == 1)
    {
        finalColor = vec4(1.0);
        return;
    }

    vec4 texel = texture(texture0, fragTexCoord);
    vec3 albedo = texel.rgb * colDiffuse.rgb * fragColor.rgb;

    vec3 N = normalize(fragNormal);
    vec3 viewVec = viewPos - fragPosition;
    float viewDist = length(viewVec);
    vec3 V = viewVec / max(viewDist, 0.0001);
    vec3 L = normalize(sunDir);

    // 1. Model vertices tagged with fragColor.a < 0.85 (headlights, taillights, hospital cross, Banda fires!)
    bool isEmissiveVert = (matProps.w > 0.5) && (fragColor.a < 0.85);
    if (isEmissiveVert)
    {
        vec3 emissiveCol = albedo * (1.75 + 0.65 * max(nightFactor, loadShedding));
        float fogAmt = 1.0 - exp(-pow(viewDist * fogDensity * 0.65, 1.5));
        finalColor = vec4(mix(emissiveCol, fogColor, clamp(fogAmt, 0.0, 0.85)), 1.0);
        return;
    }

    // 2. Backlit Nepali Street Billboards (matProps.z > 1.5)
    if (matProps.z > 1.5)
    {
        float powerOn = 1.0 - loadShedding * 0.88;
        float glowBoost = mix(0.88, 1.45, nightFactor) * powerOn;
        vec3 bbCol = albedo * glowBoost + skyAmbient * albedo * 0.35;
        float fogAmt = 1.0 - exp(-pow(viewDist * fogDensity * 0.85, 1.45));
        finalColor = vec4(mix(bbCol, fogColor, clamp(fogAmt, 0.0, 0.92)), 1.0);
        return;
    }

    // 3. Fast Screen-Space Derivative Micro-Normal Bump Mapping (zero extra texture fetches!)
    // Gives brick facades, interlocking pavers, rolling steel shutters & Kathmandu asphalt crisp tactile relief!
    float bumpFade = 1.0 - smoothstep(26.0, 125.0, viewDist);
    if (bumpFade > 0.01 && matProps.x > 0.26)
    {
        float lum = dot(texel.rgb, vec3(0.299, 0.587, 0.114));
        vec3 dpdx = dFdx(fragPosition);
        vec3 dpdy = dFdy(fragPosition);
        float dhdx = dFdx(lum);
        float dhdy = dFdy(lum);
        vec3 surfGrad = cross(dpdy, N) * dhdx + cross(N, dpdx) * dhdy;
        float invArea = 1.0 / max(length(cross(dpdx, dpdy)), 1e-4);
        float bumpScale = (N.y > 0.75 ? 0.045 : 0.24) * bumpFade;
        N = normalize(N - clamp(surfGrad * invArea * bumpScale, -0.26, 0.26));
    }

    float roughness = clamp(matProps.x, 0.06, 1.0);
    float specStrength = matProps.y;

    // 3B. Subtle World-Space Macro Weathering on Horizontal Surfaces (breaks up tarmac/ground texture repetition!)
    if (fragNormal.y > 0.85)
    {
        float m1 = valueNoise(fragPosition.xz * 0.035);
        float m2 = valueNoise(fragPosition.xz * 0.125 + vec2(7.1, 13.4));
        float macro = (m1 * 0.65 + m2 * 0.35) - 0.5;
        albedo *= (1.0 + macro * 0.18);
        roughness = clamp(roughness - macro * 0.14, 0.12, 0.96);
    }

    // 4. Monsoon Rain Wet Road Puddles, Raindrop Ripples & Mirror Reflections!
    float puddle = 0.0;
    if (rainWetness > 0.01 && fragNormal.y > 0.85)
    {
        float n1 = valueNoise(fragPosition.xz * 0.085);
        float n2 = valueNoise(fragPosition.xz * 0.24 + vec2(11.3, 5.7));
        puddle = smoothstep(0.46, 0.72, n1 * 0.68 + n2 * 0.32) * rainWetness;

        // Wet tarmac darkens realistically & becomes mirror-slick inside puddles
        albedo *= mix(1.0, mix(0.76, 0.58, puddle), rainWetness);
        roughness = mix(roughness, mix(0.26, 0.06, puddle), rainWetness);
        specStrength = mix(specStrength, mix(0.58, 0.96, puddle), rainWetness);

        // Animated expanding concentric raindrop ripples in nearby puddles!
        if (puddle > 0.15 && viewDist < 65.0)
        {
            vec2 cellUV = fract(fragPosition.xz * 0.55) - 0.5;
            vec2 cellID = floor(fragPosition.xz * 0.55);
            float phase = fract(timeSec * 1.45 + hash21(cellID));
            float dist = length(cellUV);
            float ring = sin((dist - phase * 0.52) * 34.0) * exp(-dist * 7.5) * (1.0 - phase);
            float rippleFade = (1.0 - smoothstep(18.0, 62.0, viewDist)) * puddle;
            vec2 rDir = cellUV / max(dist, 0.001);
            N = normalize(N + vec3(rDir.x, 0.0, rDir.y) * ring * 0.16 * rippleFade);
        }
    }

    // 5. Window glow + Real Daytime Architectural Glass Reflections on Kathmandu buildings & shopfronts!
    float windowGlow = 0.0;
    float glassMask = 0.0;
    if (matProps.z > 0.5)
    {
        float warmGlow = smoothstep(0.32, 0.55, texel.r - texel.b) * smoothstep(0.68, 0.92, texel.r);
        float coolGlow = smoothstep(0.16, 0.32, texel.b - texel.r) * smoothstep(0.65, 0.90, texel.b);
        windowGlow = max(warmGlow, coolGlow * 1.15);

        // Detect recessed dark window panes so building windows gleam with Himalayan sky & sun reflections by day!
        float texLum = dot(texel.rgb, vec3(0.299, 0.587, 0.114));
        float darkPane = 1.0 - smoothstep(0.14, 0.30, texLum);
        float coolPane = smoothstep(-0.02, 0.08, texel.b - texel.r);
        glassMask = clamp(darkPane * (0.55 + 0.45 * coolPane), 0.0, 1.0) * (1.0 - windowGlow);
        roughness = mix(roughness, 0.10, glassMask);
        specStrength = mix(specStrength, 0.88, glassMask);
    }

    // Hemisphere ambient + subtle grounded urban bounce
    float hemi = N.y * 0.5 + 0.5;
    vec3 ambient = mix(groundAmbient, skyAmbient, hemi) * albedo;
    float slopeAO = mix(0.84, 1.0, hemi);
    ambient *= slopeAO;

    // Directional Sun/Moon diffuse + 9-tap Poisson PCF Shadows
    float ndotl = max(dot(N, L), 0.0);
    float shadow = ComputeShadow(fragPosLightSpace, N, L);
    float rainShadowDamp = 1.0 - 0.45 * rainWetness;
    float sunVis = 1.0 - shadow * (1.0 - 0.20 * nightFactor) * rainShadowDamp;

    vec3 diffuse = sunColor * ndotl * sunVis * albedo;

    // GGX Microfacet Specular + Schlick Fresnel Clearcoat (makes vehicles, windshields & glass gleam!)
    vec3 H = normalize(L + V);
    float ndoth = max(dot(N, H), 0.0);
    float ndotv = max(dot(N, V), 0.001);
    float a = max(roughness * roughness, 0.015);
    float a2 = a * a;
    float denom = (ndoth * ndoth * (a2 - 1.0) + 1.0);
    float D_ggx = a2 / (3.14159 * denom * denom + 1e-4);
    float fresnel = pow(1.0 - ndotv, 4.0);
    float F_spec = mix(0.04, 1.0, fresnel);

    vec3 specColor = mix(vec3(1.0), albedo, 0.18);
    vec3 specular = sunColor * min(D_ggx * 0.24, 6.5) * specStrength * sunVis * specColor * (0.35 + 0.65 * F_spec) * smoothstep(0.0, 0.18, ndotl);

    // Rich Sky/Horizon/Ground Split Environment Reflection (automotive clearcoat + wet puddles + building glass!)
    vec3 R = reflect(-V, N);
    vec3 skyEnv = mix(skyHorizonColor, skyAmbient * 1.48, smoothstep(0.0, 0.55, max(R.y, 0.0)));
    vec3 gndEnv = groundAmbient * 1.15;
    vec3 envReflCol = mix(gndEnv, skyEnv, smoothstep(-0.12, 0.14, R.y));
    float reflAmt = (0.06 + 0.94 * fresnel) * specStrength * (1.0 - roughness * 0.78) * (0.64 + 0.85 * puddle + 0.42 * glassMask);
    vec3 rimRefl = envReflCol * reflAmt;

    // Real-time Dynamic Point Lights (headlights, streetlamps, police sirens, Banda fires!)
    vec3 pointContrib = vec3(0.0);
    for (int i = 0; i < MAX_LIGHTS; ++i)
    {
        if (i >= numLights) break;
        vec3 lPos = lightPosRange[i].xyz;
        float range = lightPosRange[i].w;
        vec3 toLight = lPos - fragPosition;
        float distSq = dot(toLight, toLight);
        float rangeSq = range * range;
        if (distSq < rangeSq && distSq > 0.0001)
        {
            float dist = sqrt(distSq);
            vec3 lDir = toLight / dist;
            float atten = 1.0 - (dist / range);
            atten = atten * atten;

            float pNdotL = max(dot(N, lDir), 0.0);
            float wrapDiff = max((dot(N, lDir) + 0.25) / 1.25, 0.0);
            vec3 lCol = lightColorInt[i].rgb * lightColorInt[i].w;
            pointContrib += lCol * albedo * wrapDiff * atten;

            // Mirror-like specular streaks from headlights, streetlamps & police sirens on wet tarmac!
            vec3 pH = normalize(lDir + V);
            float pShiny = mix(96.0, 10.0, roughness);
            float pSpec = pow(max(dot(N, pH), 0.0), pShiny);
            float wetBoost = 1.0 + 1.85 * puddle;
            pointContrib += lCol * pSpec * (specStrength * 0.75 + 0.14) * wetBoost * atten * (0.35 + 0.65 * pNdotL);
        }
    }

    // Window radiance scales organically from daytime (off/subtle) -> golden dusk -> glowing night!
    float winIntensity = smoothstep(0.18, 0.82, max(nightFactor, loadShedding)) * (1.28 + 0.62 * loadShedding);
    vec3 windowEmit = texel.rgb * windowGlow * winIntensity;

    vec3 color = ambient + diffuse + specular + rimRefl + pointContrib + windowEmit;

    // Atmospheric Kathmandu Valley Haze + Sunset Mie In-Scattering
    float fogFactor = 1.0 - exp(-pow(viewDist * fogDensity, 1.45));
    fogFactor = clamp(fogFactor, 0.0, 0.96);

    vec3 viewDir = normalize(fragPosition - viewPos);
    float sunAlign = pow(max(dot(viewDir, L), 0.0), 5.0);
    vec3 finalFog = mix(fogColor, fogHorizonSunColor, sunAlign * (1.0 - nightFactor * 0.85) * (1.0 - rainWetness * 0.7));

    color = mix(color, finalFog, fogFactor);
    finalColor = vec4(color, 1.0);
}
