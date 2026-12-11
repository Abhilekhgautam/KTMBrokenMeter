#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform sampler2D bloomTex;
uniform vec2 bloomTexelSize;
uniform vec2 sceneTexelSize;
uniform float bloomEnabled;
uniform float nightFactor;
uniform float loadShedding;
uniform float rainWetness;
uniform float damageFlash;

out vec4 finalColor;

// Fast ACES Filmic Tone Mapping
vec3 ACESFilm(vec3 x)
{
    float a = 2.51;
    float b = 0.03;
    float c = 2.43;
    float d = 0.59;
    float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main()
{
    // Subtle 5-tap Contrast-Adaptive Sharpening (CAS) eliminates FBO softness on brick, pavers & signs!
    vec3 c = texture(texture0, fragTexCoord).rgb;
    vec3 n = texture(texture0, fragTexCoord + vec2(0.0, -sceneTexelSize.y)).rgb;
    vec3 s = texture(texture0, fragTexCoord + vec2(0.0,  sceneTexelSize.y)).rgb;
    vec3 e = texture(texture0, fragTexCoord + vec2( sceneTexelSize.x, 0.0)).rgb;
    vec3 w = texture(texture0, fragTexCoord + vec2(-sceneTexelSize.x, 0.0)).rgb;
    vec3 minRGB = min(c, min(min(n, s), min(e, w)));
    vec3 maxRGB = max(c, max(max(n, s), max(e, w)));
    vec3 sharpMask = clamp(min(minRGB, 2.0 - maxRGB) / max(maxRGB, vec3(0.001)), 0.0, 1.0);
    float sharpWeight = -0.055 * (0.45 + 0.55 * dot(sharpMask, vec3(0.333)));
    vec3 base = clamp((c + (n + s + e + w) * sharpWeight) / (1.0 + 4.0 * sharpWeight), 0.0, 16.0);
    vec3 color = base;

    if (bloomEnabled > 0.5)
    {
        // Smooth 4-tap tent upsample of quarter-res bloom buffer -> wider cinema glow at 1/4 GPU cost!
        vec3 b = vec3(0.0);
        b += texture(bloomTex, fragTexCoord + vec2( 1.0,  1.0) * bloomTexelSize).rgb;
        b += texture(bloomTex, fragTexCoord + vec2(-1.0,  1.0) * bloomTexelSize).rgb;
        b += texture(bloomTex, fragTexCoord + vec2( 1.0, -1.0) * bloomTexelSize).rgb;
        b += texture(bloomTex, fragTexCoord + vec2(-1.0, -1.0) * bloomTexelSize).rgb;
        b *= 0.25;

        float bloomStrength = mix(0.42, 0.90, max(nightFactor, loadShedding)) + 0.16 * rainWetness;
        color += b * bloomStrength;
    }

    float exposure = mix(1.08, 1.20, max(nightFactor * 0.7, loadShedding));
    color = ACESFilm(color * exposure);

    // Subtle natural vibrance boost (brings out Kathmandu terracotta brick, yellow taxis, blue bus stands & green foliage!)
    float luma = dot(color, vec3(0.2126, 0.7152, 0.0722));
    color = clamp(mix(vec3(luma), color, 1.13), 0.0, 1.0);

    // Cinematic Color Grading: warm crisp Himalayan daylight -> golden dusk -> moody monsoon / teal night
    vec3 dayGrade   = vec3(1.03, 1.01, 0.97);
    vec3 duskGrade  = vec3(1.05, 0.99, 0.92);
    vec3 nightGrade = vec3(0.92, 0.98, 1.08);
    vec3 grade = mix(mix(dayGrade, duskGrade, smoothstep(0.1, 0.5, nightFactor)),
                     nightGrade, smoothstep(0.5, 0.95, max(nightFactor, loadShedding)));
    grade = mix(grade, vec3(0.94, 0.98, 1.05), rainWetness * 0.45);
    color *= grade;

    // Subtle film vignette
    vec2 uv = fragTexCoord - 0.5;
    float vig = 1.0 - dot(uv, uv) * mix(0.24, 0.46, max(nightFactor, loadShedding));
    color *= clamp(vig, 0.70, 1.0);

    // Hurt / impact crimson edge pulse
    if (damageFlash > 0.01)
    {
        float edge = smoothstep(0.18, 0.68, length(uv));
        color = mix(color, vec3(0.85, 0.08, 0.08), edge * damageFlash * 0.55);
    }

    finalColor = vec4(color, 1.0);
}
