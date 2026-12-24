// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT
// Copyright 2010-2012 Matthew Paul Reid

#ifdef OGRE_GLSL
OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
#endif
#include <OgreUnifiedShader.h>
#include "CsmShadows.h"

OGRE_UNIFORMS(
uniform mat4 worldViewProj;
uniform mat4 worldIT;
uniform mat4 texWorldViewProj;
)

MAIN_PARAMETERS
IN(vec4 vertex, POSITION)
IN(vec3 normal, NORMAL)
IN(vec2 uv0, TEXCOORD0)
OUT(vec3 uvDepth, TEXCOORD0)
OUT(vec3 worldNormal, TEXCOORD1)
OUT(vec3 lightSpacePos, TEXCOORD2)
MAIN_DECLARATION
{
    gl_Position = mul(worldViewProj, vertex);
    uvDepth = vec3(uv0, gl_Position.w);
    worldNormal = mul(worldIT, vec4(normal, 0.0)).xyz;
    lightSpacePos = mul(texWorldViewProj, vertex).xyz;
    lightSpacePos.z = getShadowDepth(lightSpacePos.z);
}
