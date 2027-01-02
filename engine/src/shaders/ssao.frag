#version 300 es
precision highp float;
precision highp sampler2D;

// Screen-Space Ambient Occlusion.
// Reconstructs view-space positions from the depth texture, builds a
// tangent frame from the depth-derived normal and a 4x4 rotation noise,
// and samples a 32-point hemisphere kernel around each fragment.

in vec2 vUv;

uniform sampler2D uDepth;   // unit 0
uniform sampler2D uNoise;   // unit 1
uniform mat4 uProj;
uniform mat4 uInvProj;
uniform vec2 uNoiseScale;
uniform float uRadius;
uniform float uBias;
uniform float uIntensity;
uniform int uSamples;
uniform vec3 uKernel[32];

out vec4 fragColor;

vec3 ViewPosition(vec2 uv, float depth) {
    vec4 clip = vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 view = uInvProj * clip;
    return view.xyz / view.w;
}

void main() {
    float depth = texture(uDepth, vUv).r;
    if (depth >= 0.99999) {
        fragColor = vec4(1.0);
        return;
    }

    vec3 viewPos = ViewPosition(vUv, depth);
    vec3 normal = normalize(cross(dFdx(viewPos), dFdy(viewPos)));
    if (dot(normal, -viewPos) < 0.0) normal = -normal;

    vec3 randomVec = texture(uNoise, vUv * uNoiseScale).xyz * 2.0 - 1.0;
    vec3 tangent = normalize(randomVec - normal * dot(randomVec, normal));
    vec3 bitangent = cross(normal, tangent);
    mat3 TBN = mat3(tangent, bitangent, normal);

    float occlusion = 0.0;
    for (int i = 0; i < 32; ++i) {
        if (i >= uSamples) break;
        vec3 samplePos = viewPos + TBN * uKernel[i] * uRadius;
        vec4 offset = uProj * vec4(samplePos, 1.0);
        vec2 suv = (offset.xy / offset.w) * 0.5 + 0.5;
        if (suv.x < 0.0 || suv.x > 1.0 || suv.y < 0.0 || suv.y > 1.0) continue;
        float sceneDepth = texture(uDepth, suv).r;
        vec3 occluder = ViewPosition(suv, sceneDepth);
        float rangeCheck = smoothstep(0.0, 1.0, uRadius / max(abs(viewPos.z - occluder.z), 1e-4));
        float blocked = (occluder.z >= samplePos.z + uBias) ? 1.0 : 0.0;
        occlusion += blocked * rangeCheck;
    }

    float ao = 1.0 - (occlusion / float(max(uSamples, 1))) * uIntensity;
    fragColor = vec4(vec3(clamp(ao, 0.0, 1.0)), 1.0);
}
