// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#version 150
// GLSL port of Matthew Paul Reid's CSM receiver and jittered shadow filter.

#ifdef OGRE_VERTEX_SHADER
in vec4 vertex;
in vec3 normal;
in vec2 uv0;

uniform mat4 worldViewProj;
uniform mat4 worldMat;
uniform mat4 texMatrix0;

out vec3 worldNormal;
out vec3 uvDepth;
out vec3 lightSpacePos;

void main()
{
    gl_Position = worldViewProj * vertex;
    uvDepth = vec3(uv0, gl_Position.w);
    worldNormal = transpose(inverse(mat3(worldMat))) * normal;
    // The directional light uses orthographic projections for all four cascades.
    lightSpacePos = (texMatrix0 * worldMat * vertex).xyz;
#ifdef OGRE_REVERSED_Z
    lightSpacePos.z = 1.0 - lightSpacePos.z;
#else
    lightSpacePos.z = (lightSpacePos.z * 0.5) + 0.5;
#endif
}
#else
in vec3 worldNormal;
in vec3 uvDepth;
in vec3 lightSpacePos;
out vec4 fragColour;

uniform sampler2D diffuseTexture;
uniform sampler2D shadowTexture0;
uniform sampler2D shadowTexture1;
uniform sampler2D shadowTexture2;
uniform sampler2D shadowTexture3;
uniform sampler2D jitterMapUnit;

uniform vec4 lightDirection;
uniform vec4 ambientColor;
uniform vec4 shadowMapSize;
uniform vec4 fixedDepthBias;
uniform vec4 gradientScaleBias;
uniform float shadowFadeDist;
uniform float shadowMaxDist;
uniform vec4 texMatrixScaleBias1;
uniform vec4 texMatrixScaleBias2;
uniform vec4 texMatrixScaleBias3;

vec3 cascadePosition(vec4 scaleBias)
{
    // CSMGpuConstants gives z offsets over OpenGL's full [-1, 1] clip range.
    return vec3((lightSpacePos.xy + scaleBias.xy) * scaleBias.w,
                lightSpacePos.z + (0.5 * scaleBias.z));
}

float coverageRadius(vec3 pos)
{
    vec2 offset = abs(pos.xy - vec2(0.5));
    return max(offset.x, offset.y);
}

float sampleCascade(sampler2D shadowMap, vec3 pos, float bias)
{
    const vec2 offsets[8] = vec2[8](
        vec2(-0.3464376, -0.7120676), vec2(0.4692491, -0.7939163),
        vec2(0.1561844, -0.04416115), vec2(-0.9133415, -0.3314315),
        vec2(-0.4210564, 0.4838058), vec2(0.5794852, 0.474482),
        vec2(0.7723071, -0.2627881), vec2(0.07587272, 0.926478));

    vec2 jitter = (textureLod(jitterMapUnit, pos.xy * shadowMapSize.xy, 0.0).rg * 2.0) - 1.0;
    mat2 rotation = mat2(jitter, vec2(-jitter.y, jitter.x));
    float visibility = 0.0;
    for (int i = 0; i < 8; ++i)
    {
        vec2 uv = pos.xy + (3.0 * (rotation * offsets[i]) * shadowMapSize.zw);
        visibility += step(pos.z - bias, textureLod(shadowMap, uv, 0.0).r);
    }
    return visibility * 0.125;
}

float shadowFactor(vec4 bias)
{
    vec3 p0 = lightSpacePos;
    vec3 p1 = cascadePosition(texMatrixScaleBias1);
    vec3 p2 = cascadePosition(texMatrixScaleBias2);
    vec3 p3 = cascadePosition(texMatrixScaleBias3);

    // Blend adjacent cascades near their edges, then fade out the last one.
    if (coverageRadius(p0) < 0.49)
        return mix(sampleCascade(shadowTexture0, p0, bias.x), sampleCascade(shadowTexture1, p1, bias.y),
                   clamp((coverageRadius(p0) - 0.375) * 8.0, 0.0, 1.0));
    if (coverageRadius(p1) < 0.49)
        return mix(sampleCascade(shadowTexture1, p1, bias.y), sampleCascade(shadowTexture2, p2, bias.z),
                   clamp((coverageRadius(p1) - 0.4375) * 16.0, 0.0, 1.0));
    if (coverageRadius(p2) < 0.49)
        return mix(sampleCascade(shadowTexture2, p2, bias.z), sampleCascade(shadowTexture3, p3, bias.w),
                   clamp((coverageRadius(p2) - 0.375) * 8.0, 0.0, 1.0));
    return mix(sampleCascade(shadowTexture3, p3, bias.w), 1.0,
               clamp((coverageRadius(p3) - 0.375) * 8.0, 0.0, 1.0));
}

void main()
{
    float incidence = dot(normalize(worldNormal), -lightDirection.xyz);
    float visibility = shadowFactor(fixedDepthBias + ((1.0 - abs(incidence)) * gradientScaleBias));
    float fade = clamp((shadowMaxDist - uvDepth.z) / shadowFadeDist, 0.0, 1.0);
    vec3 brightness = ambientColor.rgb + (max(incidence, 0.0) * mix(1.0, visibility, fade));
    fragColour = vec4(texture(diffuseTexture, uvDepth.xy).rgb * brightness, 1.0);
}
#endif
