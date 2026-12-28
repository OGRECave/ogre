// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#ifdef OGRE_GLSL
#version 400 core
#endif
#include <OgreUnifiedShader.h>
#include "PNTriangles.h"

OGRE_UNIFORMS(
uniform mat4 worldViewProj;
)

#ifdef OGRE_HLSL
struct PixelInput
{
    vec2 uv : TEXCOORD0;
#ifdef OGRE_PN_TRIANGLES
    vec3 position : TEXCOORD1;
    vec3 normal : TEXCOORD2;
#endif
    vec4 clipPosition : SV_Position;
};

[domain("tri")]
PixelInput main(PatchConstants data, vec3 coords : SV_DomainLocation, const OutputPatch<ControlPoint, 3> points)
{
    vec3 a = points[0].position.xyz;
    vec3 b = points[1].position.xyz;
    vec3 c = points[2].position.xyz;
    vec2 uvA = points[0].uv;
    vec2 uvB = points[1].uv;
    vec2 uvC = points[2].uv;
#ifdef OGRE_PN_TRIANGLES
    vec3 na = points[0].normal;
    vec3 nb = points[1].normal;
    vec3 nc = points[2].normal;
#endif
#else
// Preserve the mesh winding with the OpenGL and D3D tessellator conventions.
layout(triangles, equal_spacing, ccw) in;
IN(vec2 tcUV[], TEXCOORD0)
OUT(vec2 texCoord, TEXCOORD0)
#ifdef OGRE_PN_TRIANGLES
IN(vec3 tcNormal[], TEXCOORD1)
patch in PatchConstants data;
OUT(vec3 objPosition, TEXCOORD1)
OUT(vec3 objNormal, TEXCOORD2)
#endif

void main()
{
    vec3 coords = gl_TessCoord;
    vec3 a = gl_in[0].gl_Position.xyz;
    vec3 b = gl_in[1].gl_Position.xyz;
    vec3 c = gl_in[2].gl_Position.xyz;
    vec2 uvA = tcUV[0];
    vec2 uvB = tcUV[1];
    vec2 uvC = tcUV[2];
#ifdef OGRE_PN_TRIANGLES
    vec3 na = tcNormal[0];
    vec3 nb = tcNormal[1];
    vec3 nc = tcNormal[2];
#endif
#endif

    float u = coords.x;
    float v = coords.y;
    float w = coords.z;
    vec2 uv = (uvA * u) + (uvB * v) + (uvC * w);
#ifdef OGRE_PN_TRIANGLES
    // Cubic triangular Bezier patch in barycentric coordinates.
    vec3 corners = (a * u * u * u) + (b * v * v * v) + (c * w * w * w);
    vec3 edgeAB = u * v * ((data.b210 * u) + (data.b120 * v));
    vec3 edgeBC = v * w * ((data.b021 * v) + (data.b012 * w));
    vec3 edgeCA = w * u * ((data.b102 * w) + (data.b201 * u));
    vec3 position = corners + (3.0 * (edgeAB + edgeBC + edgeCA)) + (6.0 * u * v * w * data.b111);
    vec3 normal = normalize((na * u * u) + (nb * v * v) + (nc * w * w)
                          + (data.n110 * u * v) + (data.n011 * v * w) + (data.n101 * w * u));
#else
    vec3 position = (a * u) + (b * v) + (c * w);
#endif
    vec4 clipPosition = mul(worldViewProj, vec4(position, 1.0));

#ifdef OGRE_HLSL
    PixelInput result;
    result.uv = uv;
    result.clipPosition = clipPosition;
#ifdef OGRE_PN_TRIANGLES
    result.position = position;
    result.normal = normal;
#endif
    return result;
#else
    texCoord = uv;
    gl_Position = clipPosition;
#ifdef OGRE_PN_TRIANGLES
    objPosition = position;
    objNormal = normal;
#endif
#endif
}
