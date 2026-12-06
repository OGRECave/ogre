/*
-----------------------------------------------------------------------------
This source file is part of OGRE
    (Object-oriented Graphics Rendering Engine)
For the latest info, see http://www.ogre3d.org/

Copyright (c) 2000-2014 Torus Knot Software Ltd

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
-----------------------------------------------------------------------------
*/
#include <gtest/gtest.h>
#include "OgrePolygon.h"

using namespace Ogre;

namespace
{
    Polygon makeTriangle(const Vector3& a, const Vector3& b, const Vector3& c)
    {
        Polygon p;
        p.insertVertex(a);
        p.insertVertex(b);
        p.insertVertex(c);
        return p;
    }
}

//--------------------------------------------------------------------------
TEST(PolygonTests, NormalFollowsSetVertex)
{
    Polygon p = makeTriangle(Vector3(0, 0, 0), Vector3(1, 0, 0), Vector3(0, 1, 0));
    EXPECT_TRUE(p.getNormal().positionEquals(Vector3::UNIT_Z));

    // turn the triangle into the XZ plane
    p.setVertex(Vector3(0, 0, 1), 2);
    EXPECT_TRUE(p.getNormal().positionEquals(Vector3::NEGATIVE_UNIT_Y));
}
//--------------------------------------------------------------------------
TEST(PolygonTests, NormalFollowsInsertVertex)
{
    Polygon p = makeTriangle(Vector3(0, 0, 0), Vector3(1, 0, 0), Vector3(0, 1, 0));
    EXPECT_TRUE(p.getNormal().positionEquals(Vector3::UNIT_Z));

    // a new first vertex changes the vertices the normal is computed from
    p.insertVertex(Vector3(0, 0, 1), 0);
    EXPECT_TRUE(p.getNormal().positionEquals(Vector3::NEGATIVE_UNIT_Y));
}
//--------------------------------------------------------------------------
TEST(PolygonTests, NormalFollowsDeleteVertex)
{
    Polygon p;
    p.insertVertex(Vector3(0, 0, 1));
    p.insertVertex(Vector3(0, 0, 0));
    p.insertVertex(Vector3(1, 0, 0));
    p.insertVertex(Vector3(0, 1, 0));
    EXPECT_TRUE(p.getNormal().positionEquals(Vector3::NEGATIVE_UNIT_Y));

    p.deleteVertex(0);
    EXPECT_TRUE(p.getNormal().positionEquals(Vector3::UNIT_Z));
}
