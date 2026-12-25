#version 330

in vec3 fragPos;
in vec3 fragNormal;
in float fragMappedValue;

out vec4 finalColor;

uniform vec3 viewPos;
uniform vec3 lightDir;
uniform vec3 baseColor;
uniform vec4 colDiffuse;
uniform int lightingMode;
uniform vec4 exportLighting; // Shininess, brightness, contrast, fill light.
uniform vec3 exportDepth; // Near depth, far depth, and fade strength.
uniform vec3 exportForward;
uniform vec3 mappedColorRange; // Low, high, and whether the mapped field is enabled.

vec3 ExportTone(vec3 color) {
    return clamp((color * exportLighting.y - 0.5) * exportLighting.z + 0.5, 0.0, 1.0);
}

vec3 FadeWithDepth(vec3 color) {
    float depth = dot(fragPos - viewPos, exportForward);
    float fade = 0.74 * exportDepth.z * smoothstep(exportDepth.x, exportDepth.y, depth);
    return mix(color, vec3(1.0), fade);
}

void main() {
    vec3 surfaceColor = baseColor;
    if (mappedColorRange.z > 0.5) {
        float t = clamp((fragMappedValue - mappedColorRange.x) / (mappedColorRange.y - mappedColorRange.x), 0.0, 1.0);
        surfaceColor = vec3(max(2.0 * t - 1.0, 0.0), 1.0 - abs(2.0 * t - 1.0), max(1.0 - 2.0 * t, 0.0));
    }
    vec3 norm = normalize(fragNormal);
    vec3 light = normalize(-lightDir);
    vec3 view = normalize(viewPos - fragPos);
    vec3 reflectDir = reflect(-light, norm);
    float specularAngle = max(dot(view, reflectDir), 0.0);

    if (lightingMode == 1) {
        // Use a broad color gradient and a narrow silhouette in place of gloss.
        float diffuse = smoothstep(-0.45, 0.95, dot(norm, light));
        float shadowTone = 0.76 + 0.18 * (exportLighting.w - 1.0);
        vec3 shaded = mix(surfaceColor * shadowTone, mix(surfaceColor, vec3(1.0), 0.16), diffuse);
        float gloss = 0.22 * exportLighting.x * pow(specularAngle, 24.0);
        shaded = ExportTone(mix(shaded, vec3(1.0), gloss));
        float facing = max(dot(norm, view), 0.0);
        float outline = 1.0 - smoothstep(0.24, 0.32, facing);
        vec3 ink = vec3(0.055);
        vec3 color = dot(surfaceColor, surfaceColor) < 0.0001 ? ink : mix(shaded, ink, outline);
        finalColor = vec4(FadeWithDepth(color), colDiffuse.a);
        return;
    }

    if (lightingMode == 2) {
        // A weaker light opposite the key brings out the underside without flattening the shape.
        vec3 fillLight = normalize(view + 0.75 * (view - light));
        float key = max(dot(norm, light), 0.0);
        float fill = max(dot(norm, fillLight), 0.0);
        float highlight = 0.34 * exportLighting.x * pow(specularAngle, 24.0);
        vec3 shaded = surfaceColor * (0.49 + 0.35 * key + 0.12 * exportLighting.w * fill);
        finalColor = vec4(FadeWithDepth(ExportTone(mix(shaded, vec3(1.0), highlight))), colDiffuse.a);
        return;
    }

    // Lighting components
    float ambientStrength = 0.15;
    vec3 ambient = ambientStrength * surfaceColor;

    float diff = max(dot(norm, light), 0.0);
    vec3 diffuse = diff * surfaceColor;

    float specStrength = 0.5;
    float shininess = 32.0;
    float spec = pow(specularAngle, shininess);
    vec3 specular = specStrength * spec * vec3(1.0);

    vec3 result = ambient + diffuse + specular;
    finalColor = vec4(result, colDiffuse.a);
}

