#version 300 es
precision highp float;
precision highp sampler2D;

// Final post-process: bloom add, ACES filmic tone mapping, vignette,
// sRGB encode to the default framebuffer.

in vec2 vUv;

uniform sampler2D uScene;  // unit 0 (fogged HDR colour)
uniform sampler2D uBloom;  // unit 1 (bloom texture)
uniform float uExposure;
uniform float uBloomStrength;
uniform float uVignette;
uniform float uTime;

out vec4 fragColor;

vec3 ACESFilm(vec3 x) {
    const mat3 ACESInput = mat3(vec3(0.59719, 0.07600, 0.02840),
                                vec3(0.35458, 0.90834, 0.13383),
                                vec3(0.04823, 0.01566, 0.83777));
    const mat3 ACESOutput = mat3(vec3(1.60475, -0.10208, -0.00327),
                                 vec3(-0.53108, 1.10813, -0.07276),
                                 vec3(-0.07367, -0.00605, 1.07602));
    vec3 v = ACESInput * x;
    vec3 a = v * (v + 0.0245786) - 0.000090537;
    vec3 b = v * (0.983729 * v + 0.4329510) + 0.238081;
    return clamp(ACESOutput * (a / b), 0.0, 1.0);
}

vec3 LinearToSRGB(vec3 c) {
    vec3 lo = c * 12.92;
    vec3 hi = 1.055 * pow(max(c, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055;
    return mix(lo, hi, step(vec3(0.0031308), c));
}

void main() {
    vec3 hdr = texture(uScene, vUv).rgb * uExposure;
    hdr += texture(uBloom, vUv).rgb * uBloomStrength;
    vec3 mapped = ACESFilm(hdr);

    float d = distance(vUv, vec2(0.5));
    float vig = 1.0 - uVignette * smoothstep(0.32, 0.85, d);
    mapped *= vig;

    // Very light animated grain keeps dark areas from banding.
    float grain = fract(sin(dot(vUv * vec2(1280.0, 720.0) + uTime * 37.0, vec2(12.9898, 78.233))) * 43758.5453);
    mapped += (grain - 0.5) * 0.012;

    fragColor = vec4(LinearToSRGB(clamp(mapped, 0.0, 1.0)), 1.0);
}
