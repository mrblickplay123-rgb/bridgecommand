#version 130

/* Bridge Command terrain fragment shader (OpenGL)
   Adds world-space detail texturing, macro colour variation, micro-relief,
   slope/lowland tinting and a tide-dependent wet shoreline band on top of the
   world's base texture. Lighting and fog match the scene state. */

uniform sampler2D baseMap;
uniform sampler2D detailMap0;
uniform sampler2D detailMap1;
uniform sampler2D detailMap2;
uniform sampler2D detailMap3;
uniform vec3 ambientColor;
uniform vec3 sunColor;
uniform vec3 sunDirection;
uniform float tideHeight;

varying vec3 vWorldPos;
varying vec3 vWorldNormal;
varying vec2 vBaseTexCoord;
varying float vViewDistance;

const vec3 LUMA = vec3(0.299, 0.587, 0.114);

float terrainHash(vec2 p, float seed)
{
    return fract(sin(dot(p, vec2(127.1, 311.7)) + seed * 74.7) * 43758.5453);
}

float terrainValueNoise(vec2 p, float seed)
{
    vec2 cell = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);

    float a = terrainHash(cell, seed);
    float b = terrainHash(cell + vec2(1.0, 0.0), seed);
    float c = terrainHash(cell + vec2(0.0, 1.0), seed);
    float d = terrainHash(cell + vec2(1.0, 1.0), seed);
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

void main()
{
    vec3 base = texture2D(baseMap, vBaseTexCoord).rgb;
    vec3 geometricNormal = normalize(vWorldNormal);

    // Pick a stable, smoothly blended mix of four different terrain materials.
    // The broad world-space masks avoid visible per-tile switching and flicker.
    vec2 materialCell = vWorldPos.xz / 220.0;
    vec4 materialWeights = vec4(
        terrainValueNoise(materialCell, 1.0),
        terrainValueNoise(materialCell, 2.0),
        terrainValueNoise(materialCell, 3.0),
        terrainValueNoise(materialCell, 4.0)
    );
    materialWeights = pow(max(materialWeights, vec4(0.02)), vec4(7.0));
    materialWeights /= max(dot(materialWeights, vec4(1.0)), 0.0001);

    // Each seamless material has a different rotation, scale and phase to hide repeats.
    vec2 detailUV = vWorldPos.xz / 24.0;
    vec3 sample0 = texture2D(detailMap0, detailUV).rgb;
    vec3 sample1 = texture2D(detailMap1, detailUV * vec2(-0.91, 1.07) + vec2(0.31, 0.67)).rgb;
    vec3 sample2 = texture2D(detailMap2, detailUV.yx * vec2(1.11, -0.93) + vec2(0.58, 0.14)).rgb;
    vec3 sample3 = texture2D(detailMap3, detailUV * vec2(0.87, 0.95) + vec2(0.76, 0.42)).rgb;
    vec3 detailSample = sample0 * materialWeights.x + sample1 * materialWeights.y +
                        sample2 * materialWeights.z + sample3 * materialWeights.w;
    float detailLum = dot(detailSample, LUMA);

    // Fade fine detail gradually to avoid shimmer, but not at normal coastal ranges.
    float detailFade = 1.0 - smoothstep(900.0, 5200.0, vViewDistance);

    // Clearly readable surface variation over the chart's base texture.
    float detailCentered = detailLum - 0.5;
    base *= 1.0 + detailCentered * 0.95 * detailFade;
    base = mix(base, base * detailSample * 2.0, 0.28 * detailFade);

    // Low-frequency colour/brightness variation to break up broad base-map areas.
    float macro = dot(materialWeights, vec4(-0.15, 0.18, 0.02, -0.07));
    base *= 1.0 + macro * 0.52;
    base += vec3(macro * 0.045, macro * 0.020, macro * -0.014);

    // Derivatives of the blended material preserve micro-relief without extra
    // texture fetches for each of the four variants.
    vec2 detailGrad = clamp(vec2(dFdx(detailLum), dFdy(detailLum)), vec2(-0.025), vec2(0.025));
    vec3 normal = normalize(geometricNormal + vec3(-detailGrad.x, 0.0, -detailGrad.y) * (3.2 * detailFade));

    // Steep slopes move gently towards a desaturated, rocky look.
    float slope = 1.0 - clamp(geometricNormal.y, 0.0, 1.0);
    float rockMask = smoothstep(0.22, 0.58, slope);
    float grey = dot(base, LUMA);
    vec3 rockLook = mix(base, vec3(grey) * vec3(1.03, 0.98, 0.90), 0.55) * 0.90;
    base = mix(base, rockLook, rockMask * 0.75);

    float heightAboveWater = vWorldPos.y - tideHeight;

    // Low, flat ground near the coast gets a subtle warm/sandy tint.
    float flatness = 1.0 - smoothstep(0.10, 0.38, slope);
    float lowland = (1.0 - smoothstep(0.8, 4.5, heightAboveWater)) * flatness;
    grey = dot(base, LUMA);
    vec3 sandTint = mix(base, vec3(grey) * vec3(1.10, 1.04, 0.88), 0.35) * 1.05;
    base = mix(base, sandTint, lowland * 0.35);

    // Wet shoreline band follows the current tide height.
    float wet = 1.0 - smoothstep(-0.05, 1.1, heightAboveWater);
    base *= 1.0 - 0.22 * wet;

    // Directional sun + ambient fill, matching the fixed-function pipeline.
    float ndl = max(dot(normal, normalize(sunDirection)), 0.0);
    vec3 color = base * (ambientColor + sunColor * ndl);

    // Linear fog, matching the water shader and scene fog settings.
    float z = gl_FragCoord.z / gl_FragCoord.w;
    float fogFactor = clamp((gl_Fog.end - z) / max(gl_Fog.end - gl_Fog.start, 0.0001), 0.0, 1.0);
    gl_FragColor = mix(gl_Fog.color, vec4(color, 1.0), fogFactor);
}
