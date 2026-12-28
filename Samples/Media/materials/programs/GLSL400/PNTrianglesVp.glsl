// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#ifdef OGRE_GLSL
#version 400 core
#endif
#include <OgreUnifiedShader.h>

MAIN_PARAMETERS
IN(vec4 vertex, POSITION)
IN(vec2 uv0, TEXCOORD0)
OUT(vec2 vUV, TEXCOORD0)
#ifdef OGRE_PN_TRIANGLES
IN(vec3 normal, NORMAL)
OUT(vec3 vNormal, TEXCOORD1)
#endif
MAIN_DECLARATION
{
    gl_Position = vertex;
    vUV = uv0;
#ifdef OGRE_PN_TRIANGLES
    vNormal = normalize(normal);
#endif
}
