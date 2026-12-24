// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

// Orthographic light projections have w = 1. Store forward depth in the
// PF_FLOAT32_R shadow maps so that their clear value of one is always lit.
float getShadowDepth(float z)
{
#ifdef OGRE_REVERSED_Z
    return 1.0 - z;
#elif defined(OGRE_GLSL)
    return z * 0.5 + 0.5;
#else
    return z;
#endif
}
