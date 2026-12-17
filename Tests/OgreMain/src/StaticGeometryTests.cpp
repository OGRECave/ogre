// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#include "Ogre.h"
#include "RootWithoutRenderSystemFixture.h"

using namespace Ogre;

typedef RootWithoutRenderSystemFixture StaticGeometryTests;

TEST_F(StaticGeometryTests, SkipDegenerateGeometry)
{
    SceneManager* sceneMgr = mRoot->createSceneManager();
    MeshPtr mesh = MeshManager::getSingleton().createManual("OneVertexMesh", RGN_DEFAULT);
    SubMesh* sub = mesh->createSubMesh();
    sub->useSharedVertices = false;
    sub->vertexData = new VertexData();
    sub->vertexData->vertexDeclaration->addElement(0, 0, VET_FLOAT3, VES_POSITION);
    auto vbuf = HardwareBufferManager::getSingleton().createVertexBuffer(
        sizeof(float) * 3, 1, HBU_CPU_TO_GPU);
    float position[3] = {0, 0, 0};
    vbuf->writeData(0, sizeof(position), position);
    sub->vertexData->vertexBufferBinding->setBinding(0, vbuf);
    sub->vertexData->vertexCount = 1;

    auto ibuf = HardwareBufferManager::getSingleton().createIndexBuffer(
        HardwareIndexBuffer::IT_16BIT, 3, HBU_CPU_TO_GPU);
    uint16 indices[3] = {0, 0, 0};
    ibuf->writeData(0, sizeof(indices), indices);
    sub->indexData->indexBuffer = ibuf;
    sub->indexData->indexCount = 3;

    StaticGeometry* sg = sceneMgr->createStaticGeometry("Test");
    sg->addEntity(sceneMgr->createEntity("OneVertexEntity", mesh), Vector3::ZERO);
    sg->build();

    struct Visitor : Renderable::Visitor
    {
        size_t count = 0;
        void visit(Renderable*, ushort, bool, Any*) override { ++count; }
    } visitor;
    sg->visitRenderables(&visitor);
    EXPECT_EQ(visitor.count, 0u);
}
