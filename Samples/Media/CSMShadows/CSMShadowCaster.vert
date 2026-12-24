// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#ifdef OGRE_GLSL
OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
#endif
#include <OgreUnifiedShader.h>
#include "CsmShadows.h"

OGRE_UNIFORMS(
uniform mat4 worldViewProjMatrix;
)

MAIN_PARAMETERS
IN(vec4 vertex, POSITION)
OUT(float shadowDepth, TEXCOORD0)
MAIN_DECLARATION
{
    gl_Position = mul(worldViewProjMatrix, vertex);
    shadowDepth = getShadowDepth(gl_Position.z);
}
