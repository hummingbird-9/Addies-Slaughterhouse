#version 300 es
precision highp float;
precision highp sampler2D;

// HummingbirdSRC PBR fragment shader.
// Cook-Torrance microfacet BRDF: GGX normal distribution (D_GGX),
// Smith-GGX correlated visibility, Fresnel-Schlick, plus normal mapping
// (cotangent frame) and roughness mapping from PBR material textures.
// Dynamic lights: directional, point and spot. One light may cast a
// 2048x2048 PCF-soft shadow map. Hemisphere ambient fill keeps shadows readable.

#define MAX_LIGHTS 16

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in vec3 vColor;

struct Light {
    int type;           // 0 = directional, 1 = point, 2 = spot
    vec3 color;
    float intensity;
    vec3 position;
    float range;
    vec3 direction;
    float innerCos;
    float outerCos;
};

uniform Light uLights[MAX_LIGHTS];
uniform int uLightCount;
uniform int uShadowLightIndex;

uniform vec3 uCamPos;
uniform vec3 uAmbientSky;
uniform vec3 uAmbientGround;
uniform float uAmbientIntensity;

uniform vec3 uBaseColor;
uniform float uRoughness;
uniform float uMetallic;
uniform vec3 uEmissive;
uniform float uAlpha;
uniform int uUseVertexColors;
uniform int uHasAlbedo;
uniform int uHasNormalMap;
uniform int uHasRoughnessMap;
uniform int uHasEmissiveMap;

uniform sampler2D uShadowMap;    // texture unit 0
uniform sampler2D uAlbedoMap;    // texture unit 1
uniform sampler2D uNormalMap;    // texture unit 2
uniform sampler2D uRoughnessMap; // texture unit 3
uniform sampler2D uEmissiveMap;  // texture unit 4
uniform mat4 uShadowMatrix;
uniform float uShadowBias;
uniform float uShadowTexel;

out vec4 fragColor;

const float PI = 3.14159265359;

float D_GGX(float NoH, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float denom = (NoH * NoH) * (a2 - 1.0) + 1.0;
    return a2 / max(PI * denom * denom, 1e-6);
}

float V_SmithGGXCorrelated(float NoV, float NoL, float roughness) {
    float a2 = roughness * roughness;
    a2 *= a2;
    float ggxV = NoL * sqrt(NoV * NoV * (1.0 - a2) + a2);
    float ggxL = NoV * sqrt(NoL * NoL * (1.0 - a2) + a2);
    return 0.5 / max(ggxV + ggxL, 1e-5);
}

vec3 F_Schlick(float VoH, vec3 f0) {
    return f0 + (1.0 - f0) * pow(clamp(1.0 - VoH, 0.0, 1.0), 5.0);
}

vec3 F_SchlickRoughness(float VoH, vec3 f0, float roughness) {
    return f0 + (max(vec3(1.0 - roughness), f0) - f0) * pow(clamp(1.0 - VoH, 0.0, 1.0), 5.0);
}

// Normal mapping: build a tangent frame from screen-space derivatives of the
// world position and UVs, then transform the sampled normal-map texel.
vec3 PerturbNormal(vec3 N, vec2 uv, sampler2D map) {
    vec3 mapN = texture(map, uv).xyz * 2.0 - 1.0;
    vec3 dp1 = dFdx(vWorldPos);
    vec3 dp2 = dFdy(vWorldPos);
    vec2 duv1 = dFdx(uv);
    vec2 duv2 = dFdy(uv);
    vec3 dp2perp = cross(dp2, N);
    vec3 dp1perp = cross(N, dp1);
    vec3 T = dp2perp * duv1.x + dp1perp * duv2.x;
    vec3 B = dp2perp * duv1.y + dp1perp * duv2.y;
    float invmax = inversesqrt(max(dot(T, T), dot(B, B)) + 1e-8);
    mat3 TBN = mat3(T * invmax, B * invmax, N);
    return normalize(TBN * mapN);
}

// 3x3 PCF shadow lookup against the shadow-casting light's projection.
float ComputeShadow(vec3 worldPos, vec3 N, vec3 L) {
    if (uShadowLightIndex < 0) return 1.0;
    float NoL = clamp(dot(N, L), 0.0, 1.0);
    vec3 offset = worldPos + N * (uShadowBias * 2.0 + (1.0 - NoL) * 0.015);
    vec4 clip = uShadowMatrix * vec4(offset, 1.0);
    vec3 proj = clip.xyz / clip.w;
    proj = proj * 0.5 + 0.5;
    if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z > 1.0) return 1.0;
    float bias = max(uShadowBias, uShadowBias * 2.5 * (1.0 - NoL));
    float sum = 0.0;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float d = texture(uShadowMap, proj.xy + vec2(float(x), float(y)) * uShadowTexel).r;
            sum += (proj.z - bias <= d) ? 1.0 : 0.0;
        }
    }
    return sum / 9.0;
}

void main() {
    vec3 albedo = uBaseColor;
    float texAlpha = 1.0;
    if (uHasAlbedo == 1) {
        vec4 texel = texture(uAlbedoMap, vUV);
        albedo *= texel.rgb;
        texAlpha = texel.a;
    }
    if (uUseVertexColors == 1) albedo *= vColor;

    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCamPos - vWorldPos);
    if (uHasNormalMap == 1) N = PerturbNormal(N, vUV, uNormalMap);

    float roughness = uRoughness;
    if (uHasRoughnessMap == 1) roughness *= texture(uRoughnessMap, vUV).g;
    roughness = clamp(roughness, 0.045, 1.0);
    float metallic = clamp(uMetallic, 0.0, 1.0);
    vec3 f0 = mix(vec3(0.04), albedo, metallic);
    float NoV = max(dot(N, V), 1e-4);

    vec3 Lo = vec3(0.0);
    for (int i = 0; i < MAX_LIGHTS; ++i) {
        if (i >= uLightCount) break;
        Light light = uLights[i];
        vec3 L;
        float attenuation = 1.0;
        if (light.type == 0) {
            L = normalize(-light.direction);
        } else {
            vec3 toLight = light.position - vWorldPos;
            float dist = length(toLight);
            L = toLight / max(dist, 1e-4);
            float ratio = clamp(dist / max(light.range, 0.001), 0.0, 1.0);
            float window = clamp(1.0 - pow(ratio, 4.0), 0.0, 1.0);
            attenuation = (window * window) / (dist * dist + 0.35);
            if (light.type == 2) {
                float cd = dot(-L, normalize(light.direction));
                attenuation *= smoothstep(light.outerCos, light.innerCos, cd);
            }
        }
        float NoL = clamp(dot(N, L), 0.0, 1.0);
        if (NoL <= 0.0 || attenuation <= 0.0) continue;
        float shadow = (i == uShadowLightIndex) ? ComputeShadow(vWorldPos, N, L) : 1.0;
        vec3 radiance = light.color * light.intensity * attenuation * shadow;

        vec3 H = normalize(V + L);
        float NoH = clamp(dot(N, H), 0.0, 1.0);
        float VoH = clamp(dot(V, H), 0.0, 1.0);
        float D = D_GGX(NoH, roughness);
        float Vis = V_SmithGGXCorrelated(NoV, NoL, roughness);
        vec3 F = F_Schlick(VoH, f0);
        vec3 specular = D * Vis * F;
        vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
        vec3 diffuse = kD * albedo / PI;
        Lo += (diffuse + specular) * radiance * NoL;
    }

    // Hemisphere ambient fill light and a cheap environment reflection so
    // shadowed and metallic surfaces never render pure black.
    vec3 ambient = mix(uAmbientGround, uAmbientSky, N.y * 0.5 + 0.5) * uAmbientIntensity;
    vec3 R = reflect(-V, N);
    vec3 env = mix(uAmbientGround, uAmbientSky, R.y * 0.5 + 0.5) * uAmbientIntensity * 1.6;
    vec3 Fenv = F_SchlickRoughness(NoV, f0, roughness);
    vec3 ambientLight = ambient * albedo * (1.0 - metallic) + env * Fenv * mix(0.4, 1.0, metallic);
    vec3 color = Lo + ambientLight;

    vec3 emissive = uEmissive;
    if (uHasEmissiveMap == 1) emissive *= texture(uEmissiveMap, vUV).rgb;
    color += emissive;

    fragColor = vec4(color, uAlpha * texAlpha);
}
