#version 330

in vec3 fragPos;
in vec3 fragNormal;

out vec4 finalColor;

uniform vec3 viewPos;
uniform vec3 lightDir;
uniform vec3 baseColor;

void main() {
    vec3 norm = normalize(fragNormal);
    vec3 light = normalize(-lightDir);
    vec3 view = normalize(viewPos - fragPos);
    vec3 reflectDir = reflect(-light, norm);

    // Lighting components
    float ambientStrength = 0.15;
    vec3 ambient = ambientStrength * baseColor;

    float diff = max(dot(norm, light), 0.0);
    vec3 diffuse = diff * baseColor;

    float specStrength = 0.5;
    float shininess = 32.0;
    float spec = pow(max(dot(view, reflectDir), 0.0), shininess);
    vec3 specular = specStrength * spec * vec3(1.0);

    vec3 result = ambient + diffuse + specular;
    finalColor = vec4(result, 1.0);
}

