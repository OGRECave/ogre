// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT
// Copyright 2010-2012 Matthew Paul Reid

#ifdef OGRE_GLSL
OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
#elif defined(OGRE_CG)
#define VPOS POSITION
#endif
#include <OgreUnifiedShader.h>

SAMPLER2D(diffuseTexture, 0);
SAMPLER2D(shadowTexture0, 1);
SAMPLER2D(shadowTexture1, 2);
SAMPLER2D(shadowTexture2, 3);
SAMPLER2D(shadowTexture3, 4);
SAMPLER2D(jitterMapUnit, 5);

OGRE_UNIFORMS(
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
)

vec3 cascadePosition(vec3 pos, vec4 scaleBias)
{
    // CSMGpuConstants gives offsets in clip space. Shadow depths are in [0, 1].
#ifdef OGRE_GLSL
    scaleBias.z *= 0.5;
#endif
    return vec3((pos.xy + scaleBias.xy) * scaleBias.w, pos.z + scaleBias.z);
}

float coverageRadius(vec3 pos)
{
    vec2 offset = abs(pos.xy - vec2_splat(0.5));
    return max(offset.x, offset.y);
}

vec4 sampleShadowTexture(sampler2D tex, vec2 uv)
{
#ifdef OGRE_CG
    // The arbfp1 profile does not support explicit LOD.
    return texture2D(tex, uv);
#else
    return texture2DLod(tex, uv, 0.0);
#endif
}

float sampleTap(sampler2D shadowMap, vec3 pos, vec2 rotation, vec2 offset)
{
    vec2 delta = offset.x * rotation + offset.y * vec2(-rotation.y, rotation.x);
    return step(pos.z, sampleShadowTexture(shadowMap, pos.xy + delta * shadowMapSize.zw).r);
}

float sampleCascade(sampler2D shadowMap, vec3 pos, float bias)
{
    // Rotate an eight-tap Poisson disk with a radius of three texels.
    vec2 rotation = (sampleShadowTexture(jitterMapUnit, pos.xy * shadowMapSize.xy).rg * 2.0 - 1.0) * 3.0;
    pos.z -= bias;
    float visibility = sampleTap(shadowMap, pos, rotation, vec2(-0.3464376, -0.7120676));
    visibility += sampleTap(shadowMap, pos, rotation, vec2(0.4692491, -0.7939163));
    visibility += sampleTap(shadowMap, pos, rotation, vec2(0.1561844, -0.04416115));
    visibility += sampleTap(shadowMap, pos, rotation, vec2(-0.9133415, -0.3314315));
    visibility += sampleTap(shadowMap, pos, rotation, vec2(-0.4210564, 0.4838058));
    visibility += sampleTap(shadowMap, pos, rotation, vec2(0.5794852, 0.474482));
    visibility += sampleTap(shadowMap, pos, rotation, vec2(0.7723071, -0.2627881));
    visibility += sampleTap(shadowMap, pos, rotation, vec2(0.07587272, 0.926478));
    return visibility * 0.125;
}

float shadowFactor(vec3 p0, vec4 bias)
{
    vec3 p1 = cascadePosition(p0, texMatrixScaleBias1);
    vec3 p2 = cascadePosition(p0, texMatrixScaleBias2);
    vec3 p3 = cascadePosition(p0, texMatrixScaleBias3);

    // Blend adjacent cascades near their edges, then fade out the last one.
    if (coverageRadius(p0) < 0.49)
        return mix(sampleCascade(shadowTexture0, p0, bias.x), sampleCascade(shadowTexture1, p1, bias.y),
                   saturate((coverageRadius(p0) - 0.375) * 8.0));
    if (coverageRadius(p1) < 0.49)
        return mix(sampleCascade(shadowTexture1, p1, bias.y), sampleCascade(shadowTexture2, p2, bias.z),
                   saturate((coverageRadius(p1) - 0.4375) * 16.0));
    if (coverageRadius(p2) < 0.49)
        return mix(sampleCascade(shadowTexture2, p2, bias.z), sampleCascade(shadowTexture3, p3, bias.w),
                   saturate((coverageRadius(p2) - 0.375) * 8.0));
    return mix(sampleCascade(shadowTexture3, p3, bias.w), 1.0, saturate((coverageRadius(p3) - 0.375) * 8.0));
}

MAIN_PARAMETERS
IN(vec3 uvDepth, TEXCOORD0)
IN(vec3 worldNormal, TEXCOORD1)
IN(vec3 lightSpacePos, TEXCOORD2)
MAIN_DECLARATION
{
    float incidence = dot(normalize(worldNormal), -lightDirection.xyz);
    vec4 bias = fixedDepthBias + (1.0 - abs(incidence)) * gradientScaleBias;
    float visibility = shadowFactor(lightSpacePos, bias);
    float fade = saturate((shadowMaxDist - uvDepth.z) / shadowFadeDist);
    vec3 brightness = ambientColor.rgb + max(incidence, 0.0) * mix(1.0, visibility, fade);
    gl_FragColor = vec4(texture2D(diffuseTexture, uvDepth.xy).rgb * brightness, 1.0);
}
