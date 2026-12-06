#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform sampler2D bloomTex;
uniform vec2 bloomTexelSize;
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
    vec3 base = texture(texture0, fragTexCoord).rgb;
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

        float bloomStrength = mix(0.46, 0.92, max(nightFactor, loadShedding)) + 0.16 * rainWetness;
        color += b * bloomStrength;
    }

    float exposure = mix(1.06, 1.18, max(nightFactor * 0.7, loadShedding));
    color = ACESFilm(color * exposure);

    // Cinematic Color Grading: crisp daylight -> warm golden dusk -> moody monsoon / teal night
    vec3 dayGrade   = vec3(1.01, 1.01, 1.00);
    vec3 duskGrade  = vec3(1.03, 0.99, 0.94);
    vec3 nightGrade = vec3(0.92, 0.98, 1.08);
    vec3 grade = mix(mix(dayGrade, duskGrade, smoothstep(0.1, 0.5, nightFactor)),
                     nightGrade, smoothstep(0.5, 0.95, max(nightFactor, loadShedding)));
    grade = mix(grade, vec3(0.94, 0.98, 1.05), rainWetness * 0.45);
    color *= grade;

    // Subtle film vignette
    vec2 uv = fragTexCoord - 0.5;
    float vig = 1.0 - dot(uv, uv) * mix(0.28, 0.46, max(nightFactor, loadShedding));
    color *= clamp(vig, 0.68, 1.0);

    // Hurt / impact crimson edge pulse
    if (damageFlash > 0.01)
    {
        float edge = smoothstep(0.18, 0.68, length(uv));
        color = mix(color, vec3(0.85, 0.08, 0.08), edge * damageFlash * 0.55);
    }

    finalColor = vec4(color, 1.0);
}
