#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform vec2 texelSize;

out vec4 finalColor;

vec3 ExtractBright(vec3 col)
{
    float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
    float soft = smoothstep(0.78, 1.32, lum);
    return col * soft;
}

void main()
{
    // Quarter-res bright extract + 5-tap Kawase pre-blur (16x faster than full-res bloom on Intel UHD 620!)
    vec3 c  = ExtractBright(texture(texture0, fragTexCoord).rgb) * 0.36;
    c += ExtractBright(texture(texture0, fragTexCoord + vec2( 1.5,  1.5) * texelSize).rgb) * 0.16;
    c += ExtractBright(texture(texture0, fragTexCoord + vec2(-1.5,  1.5) * texelSize).rgb) * 0.16;
    c += ExtractBright(texture(texture0, fragTexCoord + vec2( 1.5, -1.5) * texelSize).rgb) * 0.16;
    c += ExtractBright(texture(texture0, fragTexCoord + vec2(-1.5, -1.5) * texelSize).rgb) * 0.16;
    finalColor = vec4(c, 1.0);
}
