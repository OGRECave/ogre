// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#version 150

#ifdef OGRE_VERTEX_SHADER
in vec4 vertex;
uniform mat4 worldViewProjMatrix;

void main()
{
    gl_Position = worldViewProjMatrix * vertex;
}
#else
out float shadowDepth;

void main()
{
    // The shadow maps use PF_FLOAT32_R with a clear value of one.
#ifdef OGRE_REVERSED_Z
    shadowDepth = 1.0 - gl_FragCoord.z;
#else
    shadowDepth = gl_FragCoord.z;
#endif
}
#endif
