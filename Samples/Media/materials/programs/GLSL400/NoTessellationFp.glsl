// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#ifdef OGRE_GLSL
#version 400 core
#endif
#include <OgreUnifiedShader.h>

#ifdef OGRE_PER_LIGHT
SAMPLER2D(normalMap, 0);
SAMPLER2D(diffuseMap, 1);
SAMPLER2D(specularMap, 2);

OGRE_UNIFORMS(
uniform vec3 cameraPosition;
uniform vec4 lightPosition;
uniform vec4 lightDiffuse;
uniform vec4 surfaceDiffuse;
uniform vec4 surfaceSpecular;
)
#else
OGRE_UNIFORMS(
uniform vec4 ambient;
)
#endif

MAIN_PARAMETERS
#ifdef OGRE_PER_LIGHT
IN(vec2 texCoord, TEXCOORD0)
IN(vec3 objPosition, TEXCOORD1)
IN(vec3 objNormal, TEXCOORD2)
IN(vec3 objTangent, TEXCOORD3)
#endif
MAIN_DECLARATION
{
#ifdef OGRE_PER_LIGHT
    vec3 n = normalize(objNormal);
    vec3 t = normalize(objTangent - (n * dot(objTangent, n)));
    vec3 mapped = (texture2D(normalMap, texCoord).rgb * 2.0) - 1.0;
    n = normalize(mul(mtxFromCols(t, cross(n, t), n), mapped));

    vec3 lightDir = normalize(lightPosition.xyz - (objPosition * lightPosition.w));
    vec3 viewDir = normalize(cameraPosition - objPosition);
    vec3 diffuse = texture2D(diffuseMap, texCoord).rgb * surfaceDiffuse.rgb * max(dot(n, lightDir), 0.0);
    vec2 spec = texture2D(specularMap, texCoord).rg;
    float reflection = pow(max(dot(reflect(-viewDir, n), lightDir), 0.0), 10.0);
    float fresnel = pow(1.0 - saturate(dot(viewDir, n)), 10.0);
    vec3 specular = (spec.r * fresnel * vec3_splat(0.172)) + (spec.g * reflection * surfaceSpecular.rgb);
    gl_FragColor = vec4((diffuse + specular) * lightDiffuse.rgb, 1.0);
#else
    gl_FragColor = ambient;
#endif
}
