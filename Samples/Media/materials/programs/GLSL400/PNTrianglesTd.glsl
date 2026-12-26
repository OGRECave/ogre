// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#version 400 core

layout(triangles, equal_spacing, ccw) in;

uniform mat4 worldViewProj;
in vec2 tcUV[];
out vec2 texCoord;

#ifdef OGRE_PN_TRIANGLES
in vec3 tcNormal[];
patch in vec3 b210, b120, b021, b012, b102, b201;
patch in vec3 b111;
patch in vec3 n110, n011, n101;
out vec3 objPosition;
out vec3 objNormal;
#endif

void main()
{
    float u = gl_TessCoord.x;
    float v = gl_TessCoord.y;
    float w = gl_TessCoord.z;
    texCoord = (tcUV[0] * u) + (tcUV[1] * v) + (tcUV[2] * w);

    vec3 a = gl_in[0].gl_Position.xyz;
    vec3 b = gl_in[1].gl_Position.xyz;
    vec3 c = gl_in[2].gl_Position.xyz;
#ifdef OGRE_PN_TRIANGLES
    // Cubic triangular Bezier patch in barycentric coordinates.
    vec3 corners = (a * u * u * u) + (b * v * v * v) + (c * w * w * w);
    vec3 edgeAB = u * v * ((b210 * u) + (b120 * v));
    vec3 edgeBC = v * w * ((b021 * v) + (b012 * w));
    vec3 edgeCA = w * u * ((b102 * w) + (b201 * u));
    vec3 position = corners + (3.0 * (edgeAB + edgeBC + edgeCA)) + (6.0 * u * v * w * b111);
    objPosition = position;
    objNormal = normalize((tcNormal[0] * u * u) + (tcNormal[1] * v * v) + (tcNormal[2] * w * w)
                        + (n110 * u * v) + (n011 * v * w) + (n101 * w * u));
#else
    vec3 position = (a * u) + (b * v) + (c * w);
#endif
    gl_Position = worldViewProj * vec4(position, 1.0);
}
