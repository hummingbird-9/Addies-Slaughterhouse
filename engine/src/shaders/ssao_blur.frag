#version 300 es
precision highp float;
precision highp sampler2D;

// Depth-aware blur for the SSAO buffer (removes 4x4 noise, keeps edges).

in vec2 vUv;

uniform sampler2D uAO;     // unit 0
uniform sampler2D uDepth;  // unit 1
uniform vec2 uTexel;

out vec4 fragColor;

void main() {
    float centerDepth = texture(uDepth, vUv).r;
    float sum = 0.0;
    float weightSum = 0.0;
    for (int x = -2; x <= 2; ++x) {
        for (int y = -2; y <= 2; ++y) {
            vec2 uv = vUv + vec2(float(x), float(y)) * uTexel;
            float d = texture(uDepth, uv).r;
            float w = (abs(d - centerDepth) < 0.0025) ? 1.0 : 0.3;
            sum += texture(uAO, uv).r * w;
            weightSum += w;
        }
    }
    fragColor = vec4(vec3(sum / max(weightSum, 1e-4)), 1.0);
}
