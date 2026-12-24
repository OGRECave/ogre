// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#version 400 core

out vec4 fragColour;

#ifdef OGRE_PER_LIGHT
in vec2 texCoord;
in vec3 objPosition;
in vec3 objNormal;
in vec3 objTangent;

uniform sampler2D normalMap;
uniform sampler2D diffuseMap;
uniform sampler2D specularMap;
uniform vec3 cameraPosition;
uniform vec4 lightPosition;
uniform vec4 lightDiffuse;
uniform vec4 surfaceDiffuse;
uniform vec4 surfaceSpecular;

void main()
{
    vec3 n = normalize(objNormal);
    vec3 t = normalize(objTangent - (n * dot(objTangent, n)));
    vec3 mapped = (texture(normalMap, texCoord).rgb * 2.0) - 1.0;
    n = normalize(mat3(t, cross(n, t), n) * mapped);

    vec3 lightDir = normalize(lightPosition.xyz - (objPosition * lightPosition.w));
    vec3 viewDir = normalize(cameraPosition - objPosition);
    vec3 diffuse = texture(diffuseMap, texCoord).rgb * surfaceDiffuse.rgb * max(dot(n, lightDir), 0.0);
    vec2 spec = texture(specularMap, texCoord).rg;
    float reflection = pow(max(dot(reflect(-viewDir, n), lightDir), 0.0), 10.0);
    float fresnel = pow(1.0 - clamp(dot(viewDir, n), 0.0, 1.0), 10.0);
    vec3 specular = (spec.r * fresnel * vec3(0.172)) + (spec.g * reflection * surfaceSpecular.rgb);
    fragColour = vec4((diffuse + specular) * lightDiffuse.rgb, 1.0);
}
#else
uniform vec4 ambient;

void main()
{
    fragColour = ambient;
}
#endif
