#version 300 es
precision highp float;
precision highp sampler2D;

// Volumetric fog + ambient-occlusion composite pass.
// Applies SSAO to the HDR scene colour, then ray-marches an exponential
// height fog between the camera and the depth-buffer surface, adding
// in-scattering from a key light direction (volumetric shafts / haze).

in vec2 vUv;

uniform sampler2D uScene;  // unit 0 (HDR colour)
uniform sampler2D uDepth;  // unit 1 (scene depth)
uniform sampler2D uAO;     // unit 2 (blurred SSAO)
uniform mat4 uInvProj;
uniform mat4 uInvView;
uniform vec3 uCamPos;
uniform float uFogDensity;
uniform float uFogHeight;
uniform float uFogGroundY;
uniform vec3 uFogColor;
uniform vec3 uFogLightColor;
uniform vec3 uFogLightDir;
uniform float uFogScatterPower;
uniform float uAoStrength;
uniform int uFogSteps;
uniform int uFogEnabled;

out vec4 fragColor;

void main() {
    vec3 scene = texture(uScene, vUv).rgb;
    float ao = mix(1.0, texture(uAO, vUv).r, uAoStrength);
    vec3 color = scene * ao;

    float depth = texture(uDepth, vUv).r;
    if (uFogEnabled == 0) {
        fragColor = vec4(color, 1.0);
        return;
    }
    if (depth >= 0.99999) {
        // Open sky: continue the distant fog colour upward so outdoor scenes read as overcast.
        vec4 skyClip = vec4(vUv * 2.0 - 1.0, 1.0, 1.0);
        vec4 skyView = uInvProj * skyClip;
        skyView /= skyView.w;
        vec3 skyWorld = (uInvView * vec4(skyView.xyz, 1.0)).xyz;
        vec3 skyDir = normalize(skyWorld - uCamPos);
        float skyPhase = pow(max(dot(skyDir, normalize(uFogLightDir)), 0.0), uFogScatterPower) * 0.7 + 0.10;
        vec3 skyRadiance = uFogColor + uFogLightColor * skyPhase;
        fragColor = vec4(skyRadiance * mix(0.93, 1.22, smoothstep(-0.05, 0.60, skyDir.y)), 1.0);
        return;
    }

    vec4 clip = vec4(vUv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 viewPos = uInvProj * clip;
    viewPos /= viewPos.w;
    vec3 worldPos = (uInvView * vec4(viewPos.xyz, 1.0)).xyz;

    vec3 ray = worldPos - uCamPos;
    float dist = length(ray);
    vec3 rayDir = ray / max(dist, 1e-4);
    float marchDist = min(dist, 30.0);
    int steps = max(uFogSteps, 1);
    float stepLen = marchDist / float(steps);
    float phase = pow(max(dot(rayDir, normalize(uFogLightDir)), 0.0), uFogScatterPower) * 0.7 + 0.10;
    vec3 fogRadiance = uFogColor + uFogLightColor * phase;

    float transmittance = 1.0;
    vec3 scattered = vec3(0.0);
    float t = 0.0;
    for (int i = 0; i < 32; ++i) {
        if (i >= steps) break;
        t += stepLen * 0.5;
        vec3 p = uCamPos + rayDir * t;
        float heightTerm = exp(-max(p.y - uFogGroundY, 0.0) * uFogHeight);
        float density = uFogDensity * heightTerm;
        float a = 1.0 - exp(-density * stepLen);
        scattered += transmittance * a * fogRadiance;
        transmittance *= 1.0 - a;
        t += stepLen * 0.5;
    }

    color = color * transmittance + scattered;
    fragColor = vec4(color, 1.0);
}
