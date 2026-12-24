// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#ifdef OGRE_GLSL
OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
#elif defined(OGRE_CG)
#define VPOS POSITION
#endif
#include <OgreUnifiedShader.h>

MAIN_PARAMETERS
IN(float shadowDepth, TEXCOORD0)
MAIN_DECLARATION
{
    gl_FragColor = vec4_splat(shadowDepth);
}
