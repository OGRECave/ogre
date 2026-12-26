// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#version 400 core

layout(vertices = 3) out;

in vec2 vUV[];
out vec2 tcUV[];

#ifdef OGRE_ADAPTIVE
uniform vec4 tessellationAmounts;
uniform vec3 cameraPosition;

float edgeLevel(vec3 a, vec3 b)
{
    // Adjacent triangles must choose the same factor for their shared edge.
    float edgeDistance = distance(cameraPosition, (a + b) * 0.5);
    float fade = clamp((edgeDistance - tessellationAmounts.z) / tessellationAmounts.w, 0.0, 1.0);
    return mix(tessellationAmounts.x, 1.0, fade);
}
#else
uniform float g_tessellationAmount;
#endif

#ifdef OGRE_PN_TRIANGLES
in vec3 vNormal[];
out vec3 tcNormal[];
patch out vec3 b210, b120, b021, b012, b102, b201;
patch out vec3 b111;
patch out vec3 n110, n011, n101;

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

#ifdef OGRE_ADAPTIVE
    vec3 a = gl_in[0].gl_Position.xyz;
    vec3 b = gl_in[1].gl_Position.xyz;
    vec3 c = gl_in[2].gl_Position.xyz;
    gl_TessLevelOuter[0] = edgeLevel(b, c);
    gl_TessLevelOuter[1] = edgeLevel(c, a);
    gl_TessLevelOuter[2] = edgeLevel(a, b);
    gl_TessLevelInner[0] = (gl_TessLevelOuter[0] + gl_TessLevelOuter[1] + gl_TessLevelOuter[2]) / 3.0;
#else
    gl_TessLevelOuter[0] = gl_TessLevelOuter[1] = gl_TessLevelOuter[2] = g_tessellationAmount;
    gl_TessLevelInner[0] = g_tessellationAmount;
#endif

#ifdef OGRE_PN_TRIANGLES
    // Cubic position and quadratic normal control points in object space.
    b210 = controlPoint(a, b, vNormal[0]);
    b120 = controlPoint(b, a, vNormal[1]);
    b021 = controlPoint(b, c, vNormal[1]);
    b012 = controlPoint(c, b, vNormal[2]);
    b102 = controlPoint(c, a, vNormal[2]);
    b201 = controlPoint(a, c, vNormal[0]);
    vec3 edgeMean = (b210 + b120 + b021 + b012 + b102 + b201) / 6.0;
    b111 = edgeMean + (0.5 * (edgeMean - ((a + b + c) / 3.0)));
    n110 = normalPoint(b - a, vNormal[0] + vNormal[1]);
    n011 = normalPoint(c - b, vNormal[1] + vNormal[2]);
    n101 = normalPoint(a - c, vNormal[2] + vNormal[0]);
#endif
}
