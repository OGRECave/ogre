// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#ifdef OGRE_GLSL
#version 400 core
#endif
#include <OgreUnifiedShader.h>

SAMPLER2D(diffuseMap, 0);
#ifdef OGRE_PN_TRIANGLES
OGRE_UNIFORMS(
uniform vec4 lightPosition;
uniform vec4 lightDiffuse;
uniform vec4 surfaceDiffuse;
)
#endif

MAIN_PARAMETERS
IN(vec2 texCoord, TEXCOORD0)
#ifdef OGRE_PN_TRIANGLES
IN(vec3 objPosition, TEXCOORD1)
IN(vec3 objNormal, TEXCOORD2)
#endif
MAIN_DECLARATION
{
    vec3 colour = texture2D(diffuseMap, texCoord).rgb;
#ifdef OGRE_PN_TRIANGLES
    vec3 lightDir = normalize(lightPosition.xyz - (objPosition * lightPosition.w));
    colour *= surfaceDiffuse.rgb * lightDiffuse.rgb * max(dot(normalize(objNormal), lightDir), 0.0);
#endif
    gl_FragColor = vec4(colour, 1.0);
}
