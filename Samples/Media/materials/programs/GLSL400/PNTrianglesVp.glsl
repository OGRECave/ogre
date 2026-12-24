// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#version 400 core

in vec4 vertex;
in vec3 normal;
in vec2 uv0;
out vec3 vNormal;
out vec2 vUV;

void main()
{
    gl_Position = vertex;
    vNormal = normalize(normal);
    vUV = uv0;
}
