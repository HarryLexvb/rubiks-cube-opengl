#pragma once

///------------------------Vertex-Shader------------------------///
// Lighting is computed in scene (world) coordinates. Normal, tangent and bitangent are transformed with
// mat3(model): each piece's model only contains rotations and translations (no scaling), so the
// inverse transpose is not needed. The tangent is derived from the normal with the SAME rule Cubie uses for its local
// coordinates (up = Z if the normal is vertical, Y otherwise).
inline constexpr const char* vertexShaderSource = R"GLSL(#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aColor;
layout (location = 2) in vec2 aTexCoord;
layout (location = 3) in vec3 aNormal;
layout (location = 4) in vec2 aUV;
out vec3 Color;
out vec2 TexCoord;
out vec3 FragPos;
out vec3 Normal;
out vec3 Tangent;
out vec3 Bitangent;
out vec2 UV;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
void main()
{
    vec4 world = model * vec4(aPos, 1.0);
    gl_Position = projection * view * world;
    FragPos = vec3(world);
    mat3 m = mat3(model);
    vec3 up = (abs(aNormal.y) > 0.9) ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
    vec3 t = normalize(cross(up, aNormal));
    vec3 b = cross(aNormal, t);
    Normal = m * aNormal;
    Tangent = m * t;
    Bitangent = m * b;
    Color = aColor;
    TexCoord = aTexCoord;
    UV = aUV;
}
)GLSL";

///------------------------Fragment-Shader------------------------///
// Phong model with up to two point lights: ambient + diffuse + specular, with
//   attenuationOn : distance attenuation 1 / (1 + 0.022 d + 0.0035 d^2)
//   shadows  : CUBE shadow map per light (omnidirectional: sampled along the light -> fragment direction; 3x3 PCF,
//              normal offset and slope-based bias)
//   soft   : shadows with a Poisson disk rotated per pixel (otherwise 3x3 PCF)
//   tonemap  : HDR (linear colors, exposure, ACES and gamma 2.2)
//   bevel    : sticker relief (procedural normal mapping: the edge of each sticker is curved)
//   kReflection : procedural sky reflection on the stickers (Schlick's Fresnel approximation)
//   corners : corner radius of the rounded stickers (signed distance mask)
//   skin     : alternative color palette (0 = the original texture)
//   outputHDR: writes the linear color WITHOUT exposure or ACES (the final pass does that, after adding the bloom)
// and the special modes:
//   light = 0 : original flat look (texture * color), no lighting.
//   emissive  = 1 : drawn with emissiveColor, no shading (light markers).
//   ground    = 1 : procedural checkered ground (receives shadows; ignores texture, color and relief).
//   stepShadow = 1 : depth only (the program is reused with the light's view).
inline constexpr const char* fragmentShaderSource = R"GLSL(#version 330 core
in vec3 Color;
in vec2 TexCoord;
in vec3 FragPos;
in vec3 Normal;
in vec3 Tangent;
in vec3 Bitangent;
in vec2 UV;
out vec4 fragColor;
uniform sampler2D texture1;
uniform samplerCube shadowMap0;
uniform samplerCube shadowMap1;
uniform int light;
uniform int emissive;
uniform int ground;
uniform int bevel;
uniform int attenuationOn;
uniform int shadows;
uniform int stepShadow;
uniform int numLights;
uniform vec3 lightPos[2];
uniform vec3 lightColor[2];
uniform vec3 cameraPos;
uniform vec3 emissiveColor;
uniform float kAmbient;
uniform float kDiffuse;
uniform float kSpecular;
uniform float brightness;
uniform float exposure;
uniform int tonemap;
uniform int soft;
uniform float kReflection;
uniform float corners;
uniform int skin;
uniform int skyOn;
uniform int outputHDR;

//@SKY@

// Alternative palettes (sRGB). Order: red, green, blue, white, yellow, orange (the colors SEEN in the texture).
// The colors.jpg atlas does not follow the order of the macro names in cubie.h, so 'appearance' translates the identity
// encoded in Color (RED, GREEN, BLUE, WHITE, YELLOW, ORANGE) to the color the texture samples (green, orange, red, white, yellow, blue).
const int appearance[6] = int[](1, 5, 0, 3, 4, 2);
const vec3 palette[18] = vec3[](
    vec3(0.95, 0.10, 0.10), vec3(0.05, 0.80, 0.20), vec3(0.10, 0.30, 0.95), vec3(1.00, 1.00, 1.00), vec3(1.00, 0.92, 0.05), vec3(1.00, 0.50, 0.00),
    vec3(0.95, 0.55, 0.60), vec3(0.55, 0.85, 0.60), vec3(0.55, 0.65, 0.95), vec3(0.97, 0.97, 0.94), vec3(0.98, 0.93, 0.60), vec3(0.98, 0.72, 0.50),
    vec3(0.55, 0.08, 0.12), vec3(0.08, 0.40, 0.18), vec3(0.08, 0.18, 0.50), vec3(0.72, 0.72, 0.70), vec3(0.72, 0.60, 0.10), vec3(0.65, 0.30, 0.05));

const vec2 poisson[16] = vec2[](
    vec2(-0.94201624, -0.39906216), vec2( 0.94558609, -0.76890725), vec2(-0.09418410, -0.92938870), vec2( 0.34495938,  0.29387760),
    vec2(-0.91588581,  0.45771432), vec2(-0.81544232, -0.87912464), vec2(-0.38277543,  0.27676845), vec2( 0.97484398,  0.75648379),
    vec2( 0.44323325, -0.97511554), vec2( 0.53742981, -0.47373420), vec2(-0.26496911, -0.41893023), vec2( 0.79197514,  0.19090188),
    vec2(-0.24188840,  0.99706507), vec2(-0.81409955,  0.91437590), vec2( 0.19984126,  0.78641367), vec2( 0.14383161, -0.14100790));

float random(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }

// Cube shadow maps: faces of SHADOW_SIZE texels, 90 degree perspective, planes SN..SF. Must match renderer.h.
const float SN = 0.3;
const float SF = 60.0;
const float SHADOW_SIZE = 1024.0;

// Stored depth (non-linear, 0..1) -> distance along the face axis
float depthLinear(float d)
{
    float z = d * 2.0 - 1.0;
    return 2.0 * SN * SF / (SF + SN - z * (SF - SN));
}

float sampleShadow(int i, vec3 dir, float reference, float bias)
{
    float d = (i == 0) ? texture(shadowMap0, dir).r : texture(shadowMap1, dir).r;
    return (reference - bias > depthLinear(d)) ? 1.0 : 0.0;
}

// 0 = lit, 1 = in shadow (averaged with PCF at the edges)
float shadow(int i, vec3 n, vec3 towardLight)
{
    vec3 d = (FragPos + n * 0.04) - lightPos[i];
    float dist0 = length(d);
    float bias = max(0.06 * (1.0 - dot(n, towardLight)), 0.03);
    vec3 dn = d / dist0;
    vec3 t1 = normalize(cross(dn, (abs(dn.y) < 0.9) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
    vec3 t2 = cross(dn, t1);
    float texel = 2.0 * dist0 / SHADOW_SIZE;   // side of a texel at that distance
    float s = 0.0;
    float total = 9.0;
    // Each sample shifts the direction in the perpendicular plane; the reference is the depth (along the axis of the
    // face hit by THAT direction) of a point at the same radial distance, so it is also consistent at the seams.
    if (soft != 0) {
        // 16-sample Poisson disk rotated per pixel: soft penumbra without the bands of a regular filter
        float a = 6.2831853 * random(gl_FragCoord.xy);
        mat2 rot = mat2(cos(a), sin(a), -sin(a), cos(a));
        total = 16.0;
        for (int k = 0; k < 16; ++k) {
            vec2 o = rot * poisson[k] * 2.2 * texel;
            vec3 v = d + t1 * o.x + t2 * o.y;
            vec3 r = v * (dist0 / length(v));
            s += sampleShadow(i, v, max(abs(r.x), max(abs(r.y), abs(r.z))), bias);
        }
    } else {
        for (int x = -1; x <= 1; ++x)
            for (int y = -1; y <= 1; ++y) {
                vec3 v = d + (t1 * float(x) + t2 * float(y)) * texel;
                vec3 r = v * (dist0 / length(v));
                s += sampleShadow(i, v, max(abs(r.x), max(abs(r.y), abs(r.z))), bias);
            }
    }
    return s / total;
}

void main(void)
{
    if (stepShadow != 0) { fragColor = vec4(0.0); return; }
    if (emissive != 0) { fragColor = vec4(emissiveColor * ((outputHDR != 0) ? 4.0 : 1.0), 1.0); return; }

    vec3 ng = normalize(Normal);   // geometric normal (for shadows)
    vec3 n = ng;
    float mask = 1.0;   // 0 = outside the rounded corner (black plastic and flat)
    vec4 base;
    if (ground != 0) {
        float k = mod(floor(FragPos.x / 1.5) + floor(FragPos.z / 1.5), 2.0);
        base = vec4(mix(vec3(0.26), vec3(0.44), k), 1.0);
        n = vec3(0.0, 1.0, 0.0);
        ng = n;
    } else {
        base = texture(texture1, TexCoord) * vec4(Color, 1.0);
        if (dot(Color, Color) > 0.0001) {   // sticker (the black faces between pieces are left untouched)
            if (skin != 0) {
                // Each sticker's color travels in Color as differences of 0.01 relative to 0.8 (see cubie.h)
                vec3 dc = Color - vec3(0.8);
                int id = (dc.x > 0.005) ? 0 : (dc.x < -0.005) ? 1 : (dc.y > 0.005) ? 2 : (dc.y < -0.005) ? 3 : (dc.z > 0.005) ? 4 : 5;
                base = vec4(palette[(skin - 1) * 6 + appearance[id]], 1.0);
            }
            if (corners > 0.0) {
                // Rounded rectangle in the sticker's local coordinates; outside it the black plastic shows
                vec2 q = abs(UV - 0.5) - (0.5 - corners);
                float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - corners;
                float aa = max(fwidth(d), 1e-4);
                mask = clamp(0.5 - d / aa, 0.0, 1.0);
                base.rgb *= mask;
            }
        }
        // The relief only affects the stickers (non-black color); the black border faces between pieces stay flat
        if (bevel != 0 && light != 0 && dot(Color, Color) > 0.0001) {
            float du = min(UV.x, 1.0 - UV.x);
            float dv = min(UV.y, 1.0 - UV.y);
            float d = min(du, dv);
            const float width = 0.12;
            if (d < width) {
                float t = 1.0 - d / width;
                t = 0.9 * t * t;
                vec2 outside = (du < dv) ? vec2(UV.x < 0.5 ? -1.0 : 1.0, 0.0) : vec2(0.0, UV.y < 0.5 ? -1.0 : 1.0);
                vec3 nt = normalize(vec3(outside * t, 1.0));
                n = normalize(normalize(Tangent) * nt.x + normalize(Bitangent) * nt.y + ng * nt.z);
            }
        }
    }
    n = normalize(mix(ng, n, mask));
    if (light == 0) { fragColor = base; return; }
    vec3 towardCamera0 = normalize(cameraPos - FragPos);

    vec3 towardCamera = normalize(cameraPos - FragPos);
    vec3 ambient = vec3(0.0);
    vec3 diff = vec3(0.0);
    vec3 spec = vec3(0.0);
    for (int i = 0; i < numLights; ++i) {
        vec3 towardLight = lightPos[i] - FragPos;
        float dist = length(towardLight);
        towardLight /= dist;
        float att = (attenuationOn != 0) ? 1.0 / (1.0 + 0.022 * dist + 0.0035 * dist * dist) : 1.0;
        float nl = max(dot(n, towardLight), 0.0);
        float light = 1.0;
        if (shadows != 0 && dot(ng, towardLight) > 0.0) light = 1.0 - shadow(i, ng, towardLight);
        else if (shadows != 0) light = 0.0;
        float sp = (nl > 0.0) ? pow(max(dot(towardCamera, reflect(-towardLight, n)), 0.0), brightness) : 0.0;
        ambient += lightColor[i];
        diff += lightColor[i] * nl * att * light;
        spec += lightColor[i] * sp * att * light;
    }
    ambient /= float(max(numLights, 1));
    vec3 albedo = (tonemap != 0) ? pow(base.rgb, vec3(2.2)) : base.rgb;   // with HDR the sRGB texture is converted to linear
    vec3 color = albedo * (kAmbient * ambient + kDiffuse * diff) + kSpecular * spec;
    if (ground != 0) {
        if (skyOn != 0) color = mix(color, skyColor(-towardCamera0), smoothstep(14.0, 40.0, length(FragPos.xz - cameraPos.xz)));
    } else if (kReflection > 0.0 && dot(Color, Color) > 0.0001) {
        // Sky reflection: Schlick with F0 = 0.04 (plastic); stronger at grazing angles
        float cosv = max(dot(n, towardCamera0), 0.0);
        float fres = 0.04 + 0.96 * pow(1.0 - cosv, 5.0);
        color += skyColor(reflect(-towardCamera0, n)) * fres * kReflection * 4.0;
    }
    if (outputHDR != 0) { fragColor = vec4(color, base.a); return; }
    if (tonemap != 0) {
        color *= exposure;
        // ACES (Narkowicz approximation) and gamma encoding
        color = clamp((color * (2.51 * color + 0.03)) / (color * (2.43 * color + 0.59) + 0.14), 0.0, 1.0);
        color = pow(color, vec3(1.0 / 2.2));
    }
    fragColor = vec4(color, base.a);
}
)GLSL";

///------------------------Sky and final pass------------------------///
// Procedural sky function (no textures): horizon-zenith gradient, dark ground and a sun. Vertical axis = +Y (the
// ground's). It is inserted in the main fragment shader (reflections and ground fog) and in the background one,
// replacing "//@SKY@".
inline constexpr const char* skyGLSL = R"GLSL(
vec3 skyColor(vec3 d)
{
    vec3 horizon = vec3(0.62, 0.70, 0.80);
    vec3 zenith = vec3(0.10, 0.24, 0.55);
    vec3 down = vec3(0.07, 0.07, 0.09);
    vec3 c = (d.y > 0.0) ? mix(horizon, zenith, pow(d.y, 0.55)) : mix(horizon, down, pow(-d.y, 0.35));
    vec3 sun = normalize(vec3(0.45, 0.65, 0.35));
    float cs = max(dot(d, sun), 0.0);
    c += vec3(2.4, 2.1, 1.7) * pow(cs, 400.0) + vec3(0.30, 0.24, 0.16) * pow(cs, 10.0);
    return c;
}
)GLSL";

// Triangle covering the screen (no buffers: gl_VertexID). Each pixel's direction comes from undoing the projection.
inline constexpr const char* skyVertexSource = R"GLSL(#version 330 core
out vec3 dir;
uniform mat4 invVP;
uniform vec3 cameraPos;
void main()
{
    vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    gl_Position = vec4(p, 1.0, 1.0);
    vec4 w = invVP * vec4(p, 1.0, 1.0);
    dir = w.xyz / w.w - cameraPos;
}
)GLSL";

inline constexpr const char* skyFragmentSource = R"GLSL(#version 330 core
in vec3 dir;
out vec4 fragColor;
uniform float exposure;
uniform int tonemap;
uniform int outputHDR;
//@SKY@
void main()
{
    vec3 c = skyColor(normalize(dir));
    if (outputHDR == 0) {
        if (tonemap != 0) {
            c *= exposure;
            c = clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);
        }
        c = pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2));
    }
    fragColor = vec4(c, 1.0);
}
)GLSL";

// Final pass with bloom: adds the HDR (linear) scene and the blurred glow, applies exposure, ACES and gamma.
inline constexpr const char* screenVertexSource = R"GLSL(#version 330 core
out vec2 uv;
void main()
{
    vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    gl_Position = vec4(p, 0.0, 1.0);
    uv = p * 0.5 + 0.5;
}
)GLSL";

// mode 0 = extract the bright parts, 1 = horizontal blur, 2 = vertical blur, 3 = composite
inline constexpr const char* screenFragmentSource = R"GLSL(#version 330 core
in vec2 uv;
out vec4 fragColor;
uniform sampler2D image;
uniform sampler2D glow;
uniform int mode;
uniform float exposure;
uniform float bloom;
const float weight[5] = float[](0.2270270270, 0.1945945946, 0.1216216216, 0.0540540541, 0.0162162162);
void main()
{
    vec2 px = 1.0 / vec2(textureSize(image, 0));
    if (mode == 0) {
        vec3 c = texture(image, uv).rgb * exposure;
        float l = max(c.r, max(c.g, c.b));
        fragColor = vec4(c * smoothstep(1.0, 2.0, l), 1.0);   // only what exceeds white
    } else if (mode == 1 || mode == 2) {
        vec2 step = (mode == 1) ? vec2(px.x, 0.0) : vec2(0.0, px.y);
        vec3 c = texture(image, uv).rgb * weight[0];
        for (int i = 1; i < 5; ++i)
            c += (texture(image, uv + step * float(i) * 1.5).rgb + texture(image, uv - step * float(i) * 1.5).rgb) * weight[i];
        fragColor = vec4(c, 1.0);
    } else {
        vec3 c = texture(image, uv).rgb * exposure + texture(glow, uv).rgb * bloom;
        c = clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);
        fragColor = vec4(pow(c, vec3(1.0 / 2.2)), 1.0);
    }
}
)GLSL";
