// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#ifdef OGRE_GLSL
#version 400 core
#endif
#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
uniform mat4 worldViewProj;
)

MAIN_PARAMETERS
IN(vec4 vertex, POSITION)
#ifdef OGRE_PER_LIGHT
IN(vec3 normal, NORMAL)
IN(vec3 tangent, TANGENT)
IN(vec2 uv0, TEXCOORD0)
OUT(vec2 texCoord, TEXCOORD0)
OUT(vec3 objPosition, TEXCOORD1)
OUT(vec3 objNormal, TEXCOORD2)
OUT(vec3 objTangent, TEXCOORD3)
#endif
MAIN_DECLARATION
{
    gl_Position = mul(worldViewProj, vertex);
#ifdef OGRE_PER_LIGHT
    texCoord = uv0;
    objPosition = vertex.xyz;
    objNormal = normal;
    objTangent = tangent;
#endif
}
