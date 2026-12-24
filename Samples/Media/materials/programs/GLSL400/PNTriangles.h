// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#ifdef OGRE_HLSL
struct ControlPoint
{
    vec2 uv : TEXCOORD0;
#ifdef OGRE_PN_TRIANGLES
    vec3 normal : TEXCOORD1;
#endif
    vec4 position : SV_Position;
};

struct PatchConstants
{
    float edges[3] : SV_TessFactor;
    float inside : SV_InsideTessFactor;
#ifdef OGRE_PN_TRIANGLES
    vec3 b210 : POSITION3;
    vec3 b120 : POSITION4;
    vec3 b021 : POSITION5;
    vec3 b012 : POSITION6;
    vec3 b102 : POSITION7;
    vec3 b201 : POSITION8;
    vec3 b111 : CENTER;
    vec3 n110 : NORMAL3;
    vec3 n011 : NORMAL4;
    vec3 n101 : NORMAL5;
#endif
};
#elif defined(OGRE_PN_TRIANGLES)
struct PatchConstants
{
    vec3 b210, b120, b021, b012, b102, b201;
    vec3 b111;
    vec3 n110, n011, n101;
};
#endif
