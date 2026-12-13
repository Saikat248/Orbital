#version 330

in vec2 fragTexCoord;
out vec4 finalColor;

uniform sampler2D texture0;
uniform sampler2D sceneDepth;
uniform vec2 clipRange;
uniform vec2 focusRange;
uniform vec2 blurStep;

float BlurAmount(float depth) {
    float nearPlane = clipRange.x;
    float farPlane = clipRange.y;
    float eyeDepth = nearPlane / (1.0 - depth * (1.0 - nearPlane / farPlane));
    return smoothstep(focusRange.x, focusRange.x + focusRange.y, eyeDepth);
}

void main() {
    vec2 uv = fragTexCoord;
    vec4 center = texture(texture0, uv);
    float depth = texture(sceneDepth, uv).r;
    float blur = BlurAmount(depth);
    if (center.a > 0.0 && blur < 0.025) {
        finalColor = center;
        return;
    }

    // Gather in premultiplied color so translucent edges fade cleanly into the page.
    vec4 sum = center;
    float weightSum = 1.0;
    for (int i = 0; i < 16; ++i) {
        float radius = sqrt((float(i) + 0.5) / 16.0);
        float angle = float(i) * 2.399963;
        vec2 tap = uv + vec2(cos(angle), sin(angle)) * radius * blurStep * blur;
        vec4 sampleColor = texture(texture0, tap);
        float sampleDepth = texture(sceneDepth, tap).r;
        float sampleBlur = BlurAmount(sampleDepth);
        if (sampleColor.a == 0.0) {
            weightSum += 1.0;
        } else if (sampleDepth >= depth || sampleBlur >= 0.025) {
            float weight = smoothstep(radius * blur * 0.7, radius * blur, sampleBlur);
            sum += sampleColor * weight;
            weightSum += center.a == 0.0 ? 1.0 : weight;
        } else if (center.a == 0.0) {
            weightSum += 1.0;
        }
    }
    finalColor = sum / weightSum;
}
