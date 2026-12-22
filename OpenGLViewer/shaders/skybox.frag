#version 330 core
out vec4 FragColor;
in vec3 vDir;

uniform vec3 uMoonDir;
uniform float uTime;

float hash31(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

void main() {
    vec3 dir = normalize(vDir);
    float h = clamp(dir.y, 0.0, 1.0);

    // Night sky gradient matching add_night_sky.py
    vec3 horizon = vec3(0.025, 0.045, 0.085);
    vec3 midSky  = vec3(0.006, 0.012, 0.028);
    vec3 zenith  = vec3(0.002, 0.004, 0.012);

    vec3 col = mix(horizon, midSky, smoothstep(0.0, 0.35, h));
    col = mix(col, zenith, smoothstep(0.35, 0.90, h));

    // Procedural twinkling stars above the horizon
    if (dir.y > 0.03) {
        vec3 starCell = floor(dir * 260.0);
        float rnd = hash31(starCell);
        if (rnd > 0.9965) {
            float twinkle = 0.65 + 0.35 * sin(uTime * 2.5 + rnd * 120.0);
            float brightness = smoothstep(0.9965, 1.0, rnd) * smoothstep(0.03, 0.25, dir.y) * twinkle;
            col += vec3(0.75, 0.85, 1.0) * brightness * 0.85;
        }
    }

    // Moon disc + soft halo
    vec3 moonVec = normalize(-uMoonDir);
    float moonDot = max(dot(dir, moonVec), 0.0);
    col += vec3(0.45, 0.55, 0.78) * pow(moonDot, 48.0) * 0.22;
    col += vec3(0.85, 0.90, 1.0) * smoothstep(0.9990, 0.9996, moonDot) * 1.1;

    col = pow(col, vec3(1.0 / 2.2));
    FragColor = vec4(col, 1.0);
}