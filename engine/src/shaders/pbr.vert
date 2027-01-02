#version 300 es
precision highp float;

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec3 aColor;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
uniform vec2 uUVScale;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
out vec3 vColor;

void main() {
    vec4 world = uModel * vec4(aPosition, 1.0);
    mat3 normalMat = transpose(inverse(mat3(uModel)));
    vWorldPos = world.xyz;
    vNormal = normalize(normalMat * aNormal);
    vUV = aUV * uUVScale;
    vColor = aColor;
    gl_Position = uProj * (uView * world);
}
