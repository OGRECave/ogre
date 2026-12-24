#version 150

// Ogre port of Nvidia's IsoSurf.cg file
// Modified code follows. See http://developer.download.nvidia.com/SDK/10/opengl/samples.html for original
//
// Cg port of Yury Uralsky's metaball FX shader
//
// Authors: Simon Green and Yury Urlasky
// Email: sdkfeedback@nvidia.com
//
// Copyright (c) NVIDIA Corporation. All rights reserved.
////////////////////////////////////////////////////////////////////////////////////////////////////

// Per-vertex normals and field values from IsosurfVS.glsl.
in vec3 N[];
in vec2 oField[];

out vec3 oNormal;

uniform float IsoValue;

layout(lines_adjacency) in;
layout(triangle_strip, max_vertices = 4) out;

// Estimate where isosurface intersects grid edge with endpoints v0, v1.
void CalcIntersection(vec4 Pos0,
                      vec3 N0,
                      vec2 Field0,
                      vec4 Pos1,
                      vec3 N1,
                      vec2 Field1)
{
    float t = (IsoValue - Field0.x) / (Field1.x - Field0.x);
    if ((Field0.x < IsoValue) && (Field1.x > Field0.x))
    {
        if (t > 0 && t < 1)
        {
            gl_Position = mix(Pos0, Pos1, t);
            oNormal = mix(N0, N1, t);
            EmitVertex();
        }
    }
}

// Geometry shader
// input: line with adjacency (tetrahedron)
// outputs: zero, one or two triangles depending if isosurface intersects tetrahedron
void main()
{
    // Construct index for this tetrahedron.
    uint index = uint((uint(oField[0].y) << 3) |
                      (uint(oField[1].y) << 2) |
                      (uint(oField[2].y) << 1) |
                      uint(oField[3].y));

    // Don't bother if all vertices out or all vertices inside isosurface.
    if (index > uint(0) && index < uint(15))
    {
        // Uber-compressed version of the edge table.
        uint edgeListHex[8] = 
            uint[8](uint(0x0001cde0), uint(0x98b08c9d), uint(0x674046ce), uint(0x487bc480), 
                    uint(0x21301d2e), uint(0x139bd910), uint(0x26376e20), uint(0x3b700000));

        uint edgeValFull = edgeListHex[index/uint(2)];
        uint three = uint(0x3);
        uint edgeVal = (index % uint(2) == uint(1)) ? (edgeValFull & uint(0xFFFF)) : ((edgeValFull >> 16) & uint(0xFFFF));
        ivec4 e0 = ivec4((edgeVal >> 14) & three, (edgeVal >> 12) & three, (edgeVal >> 10) & three, (edgeVal >> 8) & three);
        ivec4 e1 = ivec4((edgeVal >> 6) & three, (edgeVal >> 4) & three, (edgeVal >> 2) & three, (edgeVal >> 0) & three);

        CalcIntersection(gl_in[e0.x].gl_Position, N[e0.x], oField[e0.x],
                         gl_in[e0.y].gl_Position, N[e0.y], oField[e0.y]);
        CalcIntersection(gl_in[e0.z].gl_Position, N[e0.z], oField[e0.z],
                         gl_in[e0.w].gl_Position, N[e0.w], oField[e0.w]);
        CalcIntersection(gl_in[e1.x].gl_Position, N[e1.x], oField[e1.x],
                         gl_in[e1.y].gl_Position, N[e1.y], oField[e1.y]);

        // Emit additional triangle, if necessary.
        if (e1.z != -1)
        {
            CalcIntersection(gl_in[e1.z].gl_Position, N[e1.z], oField[e1.z],
                             gl_in[e1.w].gl_Position, N[e1.w], oField[e1.w]);
        }

        EndPrimitive();
    }
}
