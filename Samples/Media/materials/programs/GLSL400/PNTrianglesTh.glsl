// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#ifdef OGRE_GLSL
#version 400 core
#endif
#include <OgreUnifiedShader.h>
#include "PNTriangles.h"

#ifdef OGRE_ADAPTIVE
OGRE_UNIFORMS(
uniform vec4 tessellationAmounts;
uniform vec3 cameraPosition;
)

float edgeLevel(vec3 a, vec3 b)
{
    // Adjacent triangles must choose the same factor for their shared edge.
    float edgeDistance = distance(cameraPosition, (a + b) * 0.5);
    float fade = saturate((edgeDistance - tessellationAmounts.z) / tessellationAmounts.w);
    return mix(tessellationAmounts.x, 1.0, fade);
}
#else
OGRE_UNIFORMS(
uniform float g_tessellationAmount;
)
#endif

#ifdef OGRE_PN_TRIANGLES
vec3 controlPoint(vec3 a, vec3 b, vec3 n)
{
    return a + ((b - a) - (dot(b - a, n) * n)) / 3.0;
}

vec3 normalPoint(vec3 edge, vec3 n)
{
    float projection = 2.0 * dot(edge, n) / max(dot(edge, edge), 1e-12);
    return normalize(n - (projection * edge));
}
#endif

#ifdef OGRE_HLSL
PatchConstants patchConstants(InputPatch<ControlPoint, 3> points)
{
    PatchConstants data;
    vec3 a = points[0].position.xyz;
    vec3 b = points[1].position.xyz;
    vec3 c = points[2].position.xyz;
#ifdef OGRE_PN_TRIANGLES
    vec3 na = points[0].normal;
    vec3 nb = points[1].normal;
    vec3 nc = points[2].normal;
#endif
#else
layout(vertices = 3) out;
IN(vec2 vUV[], TEXCOORD0)
OUT(vec2 tcUV[], TEXCOORD0)
#ifdef OGRE_PN_TRIANGLES
IN(vec3 vNormal[], TEXCOORD1)
OUT(vec3 tcNormal[], TEXCOORD1)
patch out PatchConstants data;
#endif

void main()
{
    gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position;
    tcUV[gl_InvocationID] = vUV[gl_InvocationID];
#ifdef OGRE_PN_TRIANGLES
    tcNormal[gl_InvocationID] = vNormal[gl_InvocationID];
#endif

    // Patch outputs depend only on input vertices. Write them once per triangle.
    if (gl_InvocationID != 0)
        return;

    vec3 a = gl_in[0].gl_Position.xyz;
    vec3 b = gl_in[1].gl_Position.xyz;
    vec3 c = gl_in[2].gl_Position.xyz;
#ifdef OGRE_PN_TRIANGLES
    vec3 na = vNormal[0];
    vec3 nb = vNormal[1];
    vec3 nc = vNormal[2];
#endif
#endif

#ifdef OGRE_ADAPTIVE
    vec3 levels = vec3(edgeLevel(b, c), edgeLevel(c, a), edgeLevel(a, b));
#else
    vec3 levels = vec3_splat(g_tessellationAmount);
#endif
    float inside = (levels.x + levels.y + levels.z) / 3.0;

#ifdef OGRE_PN_TRIANGLES
    // Cubic position and quadratic normal control points in object space.
    data.b210 = controlPoint(a, b, na);
    data.b120 = controlPoint(b, a, nb);
    data.b021 = controlPoint(b, c, nb);
    data.b012 = controlPoint(c, b, nc);
    data.b102 = controlPoint(c, a, nc);
    data.b201 = controlPoint(a, c, na);
    vec3 edgeMean = (data.b210 + data.b120 + data.b021 + data.b012 + data.b102 + data.b201) / 6.0;
    data.b111 = edgeMean + (0.5 * (edgeMean - ((a + b + c) / 3.0)));
    data.n110 = normalPoint(b - a, na + nb);
    data.n011 = normalPoint(c - b, nb + nc);
    data.n101 = normalPoint(a - c, nc + na);
#endif

#ifdef OGRE_HLSL
    data.edges[0] = levels.x;
    data.edges[1] = levels.y;
    data.edges[2] = levels.z;
    data.inside = inside;
    return data;
}

[domain("tri")]
[partitioning("integer")]
[outputtopology("triangle_cw")]
[outputcontrolpoints(3)]
[patchconstantfunc("patchConstants")]
ControlPoint main(InputPatch<ControlPoint, 3> points, uint id : SV_OutputControlPointID)
{
    return points[id];
#else
    gl_TessLevelOuter[0] = levels.x;
    gl_TessLevelOuter[1] = levels.y;
    gl_TessLevelOuter[2] = levels.z;
    gl_TessLevelInner[0] = inside;
#endif
}
