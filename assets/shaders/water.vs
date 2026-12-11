#version 330

in vec3 vertexPosition;
in vec2 vertexTexCoord; // Encodes 2D downstream flow vector (0,0 for calm ponds)
in vec3 vertexNormal;
in vec4 vertexColor;    // r = depth (0=shore, 1=deep), g = isRiver (0=pond, 1=river), b = pier wake turbulence

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 lightVP;
uniform float timeSec;
uniform float rainWetness;

out vec3 fragPosition;
out vec2 fragTexCoord;
out vec3 fragNormal;
out vec4 fragColor;
out vec4 fragPosLightSpace;
out float fragWaveHeight;

void main()
{
    vec4 worldPos = matModel * vec4(vertexPosition, 1.0);
    float depth = clamp(vertexColor.r, 0.0, 1.0);
    float isRiver = clamp(vertexColor.g, 0.0, 1.0);
    float wake = clamp(vertexColor.b, 0.0, 1.0);

    vec2 flow = vertexTexCoord;
    float flowLen = length(flow);
    vec2 fDir = (flowLen > 0.05) ? (flow / flowLen) : vec2(0.7071, 0.7071);
    vec2 fPerp = vec2(-fDir.y, fDir.x);

    // Subtle vertex wave swells damped cleanly to 0 at shorelines so stone embankments never clip
    float ampScale = smoothstep(0.06, 0.55, depth) * (0.018 + 0.026 * isRiver + 0.018 * rainWetness + 0.022 * wake);
    float along = dot(worldPos.xz, fDir);
    float across = dot(worldPos.xz, fPerp);

    float w1 = sin(along * 0.36 - timeSec * (1.8 + 1.0 * isRiver) + across * 0.14);
    float w2 = cos(across * 0.52 + along * 0.22 - timeSec * 1.45) * 0.55;
    float w3 = sin((worldPos.x * 0.42 - worldPos.z * 0.39) + timeSec * 2.1) * 0.28;
    float waveH = (w1 + w2 + w3) * ampScale;

    worldPos.y += waveH;

    fragPosition = worldPos.xyz;
    fragTexCoord = vertexTexCoord;
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    fragColor = vertexColor;
    fragPosLightSpace = lightVP * worldPos;
    fragWaveHeight = waveH;

    vec3 displacedLocal = vertexPosition + vec3(0.0, waveH, 0.0);
    gl_Position = mvp * vec4(displacedLocal, 1.0);
}
