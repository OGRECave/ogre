// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#version 400 core

in vec4 vertex;
uniform mat4 worldViewProj;

#ifdef OGRE_PER_LIGHT
in vec3 normal;
in vec3 tangent;
in vec2 uv0;
out vec2 texCoord;
out vec3 objPosition;
out vec3 objNormal;
out vec3 objTangent;
#endif

void main()
{
    gl_Position = worldViewProj * vertex;
#ifdef OGRE_PER_LIGHT
    texCoord = uv0;
    objPosition = vertex.xyz;
    objNormal = normal;
    objTangent = tangent;
#endif
}
