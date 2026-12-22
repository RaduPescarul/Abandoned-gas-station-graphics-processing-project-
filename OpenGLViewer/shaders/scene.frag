#version 330 core
out vec4 FragColor;

in VS_OUT {
    vec3 WorldPos;
    vec3 Normal;
    vec2 TexCoord;
    vec4 FragPosLightSpace;
} fs_in;

struct DirLight {
    vec3 direction;
    vec3 color;
    float intensity;
};

struct PointLight {
    vec3 position;
    vec3 color;
    float intensity;
    float constant;
    float linear;
    float quadratic;
};

struct SpotLight {
    vec3 position;
    vec3 direction;
    vec3 color;
    float intensity;
    float constant;
    float linear;
    float quadratic;
    float cutOff;
    float outerCutOff;
};

#define MAX_POINT_LIGHTS 12
#define MAX_SPOT_LIGHTS 5

uniform DirLight uDirLight;
uniform PointLight uPointLights[MAX_POINT_LIGHTS];
uniform SpotLight uSpotLights[MAX_SPOT_LIGHTS];
uniform int uNumPointLights;
uniform int uNumSpotLights;

uniform vec3 uCamPos;
uniform int uFlatShading;
uniform int uUseShadows;
uniform int uUseFog;
uniform float uFogDensity;
uniform vec3 uFogColor;
uniform float uEmissionBoost;

// Material uniforms
uniform vec3 uKd;
uniform vec3 uKe;
uniform float uRoughness;
uniform float uMetallic;
uniform float uAlpha;

uniform int uHasAlbedoMap;
uniform int uHasNormalMap;
uniform int uHasRoughnessMap;
uniform int uHasMetallicMap;
uniform int uHasEmissiveMap;

uniform sampler2D uAlbedoMap;
uniform sampler2D uNormalMap;
uniform sampler2D uRoughnessMap;
uniform sampler2D uMetallicMap;
uniform sampler2D uEmissiveMap;
uniform sampler2D uShadowMap;

// Screen-space derivative TBN normal mapping (no precomputed tangents required)
vec3 perturbNormal(vec3 N, vec3 worldPos, vec2 uv) {
    vec3 dp1 = dFdx(worldPos);
    vec3 dp2 = dFdy(worldPos);
    vec2 duv1 = dFdx(uv);
    vec2 duv2 = dFdy(uv);

    vec3 dp2perp = cross(dp2, N);
    vec3 dp1perp = cross(N, dp1);
    vec3 T = dp2perp * duv1.x + dp1perp * duv2.x;
    vec3 B = dp2perp * duv1.y + dp1perp * duv2.y;

    float maxLen = max(dot(T, T), dot(B, B));
    if (maxLen < 1e-6) return N;

    float invmax = inversesqrt(maxLen);
    mat3 TBN = mat3(T * invmax, B * invmax, N);
    vec3 mapN = texture(uNormalMap, uv).rgb * 2.0 - 1.0;
    return normalize(TBN * mapN);
}

float calcShadow(vec4 fragPosLightSpace, vec3 N, vec3 L) {
    if (uUseShadows == 0) return 0.0;

    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 ||
        projCoords.y < 0.0 || projCoords.y > 1.0)
        return 0.0;

    float bias = max(0.0045 * (1.0 - dot(N, L)), 0.0008);
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(uShadowMap, 0);

    // 3x3 PCF soft shadows
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(uShadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
            shadow += (projCoords.z - bias > pcfDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

vec3 calcLightContribution(vec3 L, vec3 radiance, vec3 N, vec3 V, vec3 albedo, float roughness, float metallic) {
    float NdotL = max(dot(N, L), 0.0);
    if (NdotL <= 0.0) return vec3(0.0);

    vec3 H = normalize(L + V);
    float shininess = mix(256.0, 6.0, roughness * roughness);
    float specNorm = (shininess + 8.0) / 25.13274;
    float specFactor = pow(max(dot(N, H), 0.0), shininess) * specNorm;

    vec3 F0 = mix(vec3(0.04), albedo, metallic);
    float cosTheta = max(dot(H, V), 0.0);
    vec3 F = F0 + (1.0 - F0) * pow(1.0 - cosTheta, 5.0);

    vec3 kD = (1.0 - F) * (1.0 - metallic);
    vec3 diffuse = kD * albedo;
    vec3 specular = F * specFactor * mix(0.65, 0.08, roughness);

    return (diffuse + specular) * radiance * NdotL;
}

vec3 acesToneMap(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec4 texSample = (uHasAlbedoMap == 1) ? texture(uAlbedoMap, fs_in.TexCoord) : vec4(uKd, 1.0);
    float alpha = texSample.a * uAlpha;
    if (alpha < 0.02) discard;

    // Convert sRGB albedo to linear space
    vec3 albedo = pow(max(texSample.rgb, vec3(0.0)), vec3(2.2));
    float roughness = (uHasRoughnessMap == 1) ? texture(uRoughnessMap, fs_in.TexCoord).r : uRoughness;
    roughness = clamp(roughness, 0.03, 1.0);
    float metallic = (uHasMetallicMap == 1) ? texture(uMetallicMap, fs_in.TexCoord).r : uMetallic;
    metallic = clamp(metallic, 0.0, 1.0);

    vec3 N;
    if (uFlatShading == 1) {
        N = normalize(cross(dFdx(fs_in.WorldPos), dFdy(fs_in.WorldPos)));
    } else {
        N = normalize(fs_in.Normal);
        if (uHasNormalMap == 1) {
            N = perturbNormal(N, fs_in.WorldPos, fs_in.TexCoord);
        }
    }
    if (!gl_FrontFacing) N = -N;

    vec3 V = normalize(uCamPos - fs_in.WorldPos);

    // Subtle night sky ambient + wet/metallic environment sheen
    vec3 skyAmbient = mix(vec3(0.015, 0.022, 0.040), vec3(0.035, 0.055, 0.095), N.y * 0.5 + 0.5);
    vec3 color = albedo * skyAmbient * (1.0 - metallic * 0.6);

    vec3 R = reflect(-V, N);
    vec3 envRefl = mix(vec3(0.02, 0.035, 0.065), vec3(0.06, 0.09, 0.16), clamp(R.y * 0.5 + 0.5, 0.0, 1.0));
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 4.0);
    color += envRefl * mix(vec3(0.04), albedo, metallic) * (1.0 - roughness) * (0.35 + 0.65 * fresnel);

    // 1. Directional Light (Moonlight + Shadow Mapping)
    if (uDirLight.intensity > 0.0) {
        vec3 L = normalize(-uDirLight.direction);
        float shadow = calcShadow(fs_in.FragPosLightSpace, N, L);
        vec3 radiance = uDirLight.color * uDirLight.intensity;
        color += (1.0 - shadow) * calcLightContribution(L, radiance, N, V, albedo, roughness, metallic);
    }

    // 2. Point Lights (Canopy, Neon, Interior, Wall Lamp, Pump LCDs)
    for (int i = 0; i < uNumPointLights && i < MAX_POINT_LIGHTS; ++i) {
        if (uPointLights[i].intensity <= 0.0) continue;
        vec3 toLight = uPointLights[i].position - fs_in.WorldPos;
        float dist = length(toLight);
        vec3 L = toLight / max(dist, 0.0001);
        float atten = 1.0 / (uPointLights[i].constant + uPointLights[i].linear * dist +
                             uPointLights[i].quadratic * dist * dist);
        vec3 radiance = uPointLights[i].color * uPointLights[i].intensity * atten;
        color += calcLightContribution(L, radiance, N, V, albedo, roughness, metallic);
    }

    // 3. Spotlights (Streetlights, Car Headlights)
    for (int i = 0; i < uNumSpotLights && i < MAX_SPOT_LIGHTS; ++i) {
        if (uSpotLights[i].intensity <= 0.0) continue;
        vec3 toLight = uSpotLights[i].position - fs_in.WorldPos;
        float dist = length(toLight);
        vec3 L = toLight / max(dist, 0.0001);
        float theta = dot(L, normalize(-uSpotLights[i].direction));
        float eps = max(uSpotLights[i].cutOff - uSpotLights[i].outerCutOff, 0.0001);
        float spotFactor = clamp((theta - uSpotLights[i].outerCutOff) / eps, 0.0, 1.0);
        if (spotFactor <= 0.0) continue;
        float atten = 1.0 / (uSpotLights[i].constant + uSpotLights[i].linear * dist +
                             uSpotLights[i].quadratic * dist * dist);
        vec3 radiance = uSpotLights[i].color * uSpotLights[i].intensity * atten * spotFactor;
        color += calcLightContribution(L, radiance, N, V, albedo, roughness, metallic);
    }

    // Emissive (Neon signs, fluorescent tubes, streetlamp lenses)
    vec3 emissive = (uHasEmissiveMap == 1) ? pow(texture(uEmissiveMap, fs_in.TexCoord).rgb, vec3(2.2)) : uKe;
    color += emissive * uEmissionBoost;

    // Exponential night fog
    if (uUseFog == 1) {
        float dist = length(uCamPos - fs_in.WorldPos);
        float fogFactor = exp(-pow(dist * uFogDensity, 2.0));
        fogFactor = clamp(fogFactor, 0.0, 1.0);
        color = mix(uFogColor, color, fogFactor);
    }

    // ACES Tone Mapping + Gamma Correction
    color = acesToneMap(color);
    color = pow(color, vec3(1.0 / 2.2));
    FragColor = vec4(color, alpha);
}