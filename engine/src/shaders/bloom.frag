#version 300 es
precision highp float;
precision highp sampler2D;

// Bloom prefilter (mode 0) and separable Gaussian blur (mode 1).

in vec2 vUv;

uniform sampler2D uSource;
uniform vec2 uTexel;
uniform vec2 uDirection;
uniform float uThreshold;
uniform int uMode;

out vec4 fragColor;

void main() {
    if (uMode == 0) {
        vec3 c = texture(uSource, vUv).rgb;
        float brightness = max(c.r, max(c.g, c.b));
        float soft = clamp(brightness - uThreshold + 0.5, 0.0, 1.0);
        soft = soft * soft * 0.5;
        float contribution = max(soft, brightness - uThreshold) / max(brightness, 1e-4);
        fragColor = vec4(c * max(contribution, 0.0), 1.0);
    } else {
        vec3 sum = texture(uSource, vUv).rgb * 0.227027;
        vec2 off1 = uDirection * uTexel * 1.384615;
        vec2 off2 = uDirection * uTexel * 3.230769;
        sum += (texture(uSource, vUv + off1).rgb + texture(uSource, vUv - off1).rgb) * 0.316216;
        sum += (texture(uSource, vUv + off2).rgb + texture(uSource, vUv - off2).rgb) * 0.070270;
        fragColor = vec4(sum, 1.0);
    }
}
