#version 130

    /*Shader for Open GL*/

    /*Based on shader for realisticWaterSceneNode:
    Copyright (c) 2007, elvman

    All rights reserved.

    Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:
    Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
    Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
    "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
    LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
    A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
    CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
    EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
    PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
    PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
    LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
    NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
    SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
    */

    //uniform sampler2D	reflectionMap; //Reflection texture

    uniform float lightLevel;
    uniform float seaState;
    uniform float shaderTime;

    varying vec3 Normal;
    varying vec3 ViewDirection;
    varying vec3 WorldPosition;
    varying float WaveHeight;

    vec2 proceduralRippleSlope(vec2 p, float t)
    {
        vec2 warp = 12.0 * vec2(sin(p.y * 0.013 + t * 0.45), cos(p.x * 0.017 - t * 0.40));
        vec2 q = p + warp;

        const vec2 d1 = vec2(0.78, 0.63);
        const vec2 d2 = vec2(-0.62, 0.78);
        const vec2 d3 = vec2(0.94, -0.34);
        const vec2 d4 = vec2(-0.28, -0.96);

        vec2 slope = d1 * cos(dot(q, d1) * 0.085 + t * 1.15) * 0.055;
        slope += d2 * cos(dot(q, d2) * 0.160 - t * 1.50) * 0.035;
        slope += d3 * cos(dot(q, d3) * 0.310 + t * 2.10) * 0.025;
        slope += d4 * cos(dot(q, d4) * 0.630 - t * 2.90) * 0.020;
        return slope;
    }

    void main()
    {
        // Linear fog
        float z = gl_FragCoord.z / gl_FragCoord.w;
        float fogFactor = clamp((gl_Fog.end - z) / (gl_Fog.end - gl_Fog.start), 0.0, 1.0);

        // Keep wave normals and foam readable farther from the vessel.
        // Fade smoothly across roughly 3 km instead of flattening after 600 m.
        float distanceSmoothing = clamp(1.0 - z / 3000.0, 0.0, 1.0);
        float waveNormalFade = 1.0 - smoothstep(1200.0, 2000.0, z);
        vec3 N = normalize(mix(vec3(0.0, 1.0, 0.0), normalize(Normal), (0.35 + 0.65 * distanceSmoothing) * waveNormalFade));

        float farRippleWeight = smoothstep(250.0, 900.0, z);
        vec2 rippleSlope = proceduralRippleSlope(WorldPosition.xz, shaderTime) * farRippleWeight;
        N = normalize(N + vec3(-rippleSlope.x, 0.0, -rippleSlope.y));

        vec3 V = normalize(ViewDirection);

        // Schlick Fresnel approximation
        float ndotv = max(dot(N, V), 0.0);
        float fresnel = 0.02 + 0.98 * pow(1.0 - ndotv, 5.0);
        fresnel = clamp(fresnel * 0.85, 0.04, 0.85);

        vec3 sunDir = normalize(vec3(0.0, 0.5, -0.866));
        float ndotl = max(dot(N, sunDir), 0.0);

        vec3 deepColor = vec3(0.06, 0.17, 0.25) * lightLevel;
        vec3 crestTint = vec3(0.14, 0.34, 0.38) * lightLevel;
        float heightFactor = clamp(WaveHeight * 0.45 + 0.2, 0.0, 1.0);
        vec3 waterBody = mix(deepColor, crestTint, heightFactor * 0.45 + ndotl * 0.25);

        // Synthetic sky reflection tint when planar reflection RTT is disabled
        vec3 skyHorizon = gl_Fog.color.rgb;
        vec3 skyZenith = mix(vec3(0.05, 0.10, 0.20), vec3(0.32, 0.52, 0.78), clamp(lightLevel, 0.0, 1.0));
        vec3 R = reflect(-V, N);
        vec3 fakeSky = mix(skyHorizon, skyZenith, clamp(R.y, 0.0, 1.0));

        // Sun specular glint
        vec3 halfVec = normalize(sunDir + V);
        float spec = pow(max(dot(N, halfVec), 0.0), 120.0);
        float dayMask = smoothstep(0.22, 0.65, lightLevel);
        vec3 sunColor = mix(vec3(1.0, 0.72, 0.45), vec3(1.0, 0.97, 0.90), dayMask);
        vec3 specular = sunColor * spec * dayMask * (0.45 + 0.55 * distanceSmoothing);

        vec3 surfaceColour = mix(waterBody, fakeSky, fresnel) + specular;

        // Subtle whitecap foam on steep high wave crests
        float slope = 1.0 - clamp(N.y, 0.0, 1.0);
        float seaActivity = clamp((seaState - 0.5) / 6.0, 0.0, 1.0);
        float foam = smoothstep(0.18, 0.65, WaveHeight * 0.55 + slope * 1.8) * seaActivity * distanceSmoothing;
        vec3 foamColour = vec3(0.82, 0.88, 0.92) * clamp(lightLevel * 1.15, 0.15, 1.0);
        surfaceColour = mix(surfaceColour, foamColour, foam * 0.55);

        gl_FragColor = mix(gl_Fog.color, vec4(surfaceColour, 1.0), fogFactor);
    }

