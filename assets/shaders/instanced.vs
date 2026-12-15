#version 330

in vec3 vertexPosition;
in vec3 vertexNormal;
in mat4 instanceTransform;

uniform mat4 mvp;

out vec3 fragPos;
out vec3 fragNormal;

void main() {
    vec4 worldPosition = instanceTransform * vec4(vertexPosition, 1.0);
    fragPos = worldPosition.xyz;
    fragNormal = normalize(transpose(inverse(mat3(instanceTransform))) * vertexNormal);
    gl_Position = mvp * worldPosition;
}
