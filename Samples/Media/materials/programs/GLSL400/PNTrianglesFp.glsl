// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#version 400 core

uniform sampler2D diffuseMap;
in vec2 texCoord;
out vec4 fragColour;

#ifdef OGRE_PN_TRIANGLES
in vec3 objPosition;
in vec3 objNormal;
uniform vec4 lightPosition;
uniform vec4 lightDiffuse;
uniform vec4 surfaceDiffuse;
#endif

void main()
{
    vec3 colour = texture(diffuseMap, texCoord).rgb;
#ifdef OGRE_PN_TRIANGLES
    vec3 lightDir = normalize(lightPosition.xyz - (objPosition * lightPosition.w));
    colour *= surfaceDiffuse.rgb * lightDiffuse.rgb * max(dot(normalize(objNormal), lightDir), 0.0);
#endif
    fragColour = vec4(colour, 1.0);
}
