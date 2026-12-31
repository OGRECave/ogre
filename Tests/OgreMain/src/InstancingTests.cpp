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

#include "Ogre.h"
#include "OgreInstancedEntity.h"
#include "OgreInstanceBatchShader.h"
#include "OgreInstanceManager.h"
#include "RootWithoutRenderSystemFixture.h"

using namespace Ogre;

typedef RootWithoutRenderSystemFixture Instancing;

TEST_F(Instancing, Bounds) {
    SceneManager* sceneMgr = mRoot->createSceneManager();
    Entity* entity = sceneMgr->createEntity("robot.mesh");

    MeshPtr mesh = entity->getMesh();
    InstanceBatchShader batch(NULL, mesh, entity->getSubEntity(0)->getMaterial(), 1, NULL, "");
    InstancedEntity instanced_entity(&batch, 0);

    SceneNode* node = sceneMgr->createSceneNode();
    node->attachObject(&instanced_entity);
    node->attachObject(entity);
    node->translate(Vector3::UNIT_X);
    node->setScale(Vector3(2, 2, 2));

    EXPECT_EQ(instanced_entity.getBoundingBox(), entity->getBoundingBox());
    EXPECT_EQ(instanced_entity.getBoundingRadius(), entity->getBoundingRadius());
}

TEST_F(Instancing, UnshareVerticesBoneAssignments) {
    MeshPtr mesh = MeshManager::getSingleton().createManual("SharedVertices", RGN_DEFAULT);
    mesh->createVertexData();
    mesh->sharedVertexData->vertexDeclaration->addElement(0, 0, VET_FLOAT1, VES_POSITION);
    auto vbuf = HardwareBufferManager::getSingleton().createVertexBuffer(sizeof(float), 3, HBU_CPU_TO_GPU);
    mesh->sharedVertexData->vertexBufferBinding->setBinding(0, vbuf);
    mesh->sharedVertexData->vertexCount = 3;

    for (auto indices : {std::vector<uint16>{1, 0}, std::vector<uint16>{2}})
    {
        SubMesh* sub = mesh->createSubMesh();
        sub->useSharedVertices = true;
        sub->indexData->indexBuffer = HardwareBufferManager::getSingleton().createIndexBuffer(
            HardwareIndexBuffer::IT_16BIT, indices.size(), HBU_CPU_TO_GPU);
        sub->indexData->indexBuffer->writeData(0, indices.size() * sizeof(uint16), indices.data());
        sub->indexData->indexCount = indices.size();
    }
    for (unsigned short i = 0; i < 3; i++)
        mesh->addBoneAssignment({i, i, 1});

    mRoot->createSceneManager()->createInstanceManager("Unshare", "SharedVertices", RGN_DEFAULT,
                                                       InstanceManager::ShaderBased, 1);

    auto bones = [](SubMesh* sub) {
        std::vector<std::pair<unsigned, unsigned short>> ret;
        for (auto& b : sub->getBoneAssignments())
            ret.emplace_back(b.second.vertexIndex, b.second.boneIndex);
        return ret;
    };
    using Bones = std::vector<std::pair<unsigned, unsigned short>>;
    EXPECT_EQ(bones(mesh->getSubMesh(0)), (Bones{{0, 1}, {1, 0}}));
    EXPECT_EQ(bones(mesh->getSubMesh(1)), (Bones{{0, 2}}));
}

TEST_F(Instancing, UnshareVerticesKeepsOwnVertices) {
    MeshPtr mesh = MeshManager::getSingleton().createManual("OwnVertices", RGN_DEFAULT);
    mesh->createVertexData();
    mesh->sharedVertexData->vertexDeclaration->addElement(0, 0, VET_FLOAT1, VES_POSITION);
    mesh->sharedVertexData->vertexBufferBinding->setBinding(
        0, HardwareBufferManager::getSingleton().createVertexBuffer(sizeof(float), 1, HBU_CPU_TO_GPU));
    mesh->sharedVertexData->vertexCount = 1;

    SubMesh* sub = mesh->createSubMesh();
    sub->useSharedVertices = false;
    VertexData* ownVertices = sub->vertexData = new VertexData();
    uint16 index = 0;
    sub->indexData->indexBuffer = HardwareBufferManager::getSingleton().createIndexBuffer(
        HardwareIndexBuffer::IT_16BIT, 1, HBU_CPU_TO_GPU);
    sub->indexData->indexBuffer->writeData(0, sizeof(index), &index);
    sub->indexData->indexCount = 1;

    mRoot->createSceneManager()->createInstanceManager("OwnVertices", "OwnVertices", RGN_DEFAULT,
                                                       InstanceManager::ShaderBased, 1);
    EXPECT_EQ(sub->vertexData, ownVertices);
}

TEST_F(Instancing, ShaderBatchFromVertexAndIndexStart) {
    MeshPtr mesh = MeshManager::getSingleton().createManual("VertexStart", RGN_DEFAULT);
    SubMesh* sub = mesh->createSubMesh();
    sub->vertexData = new VertexData();
    sub->vertexData->vertexDeclaration->addElement(0, 0, VET_FLOAT1, VES_POSITION);
    auto vbuf = HardwareBufferManager::getSingleton().createVertexBuffer(sizeof(float), 6, HBU_CPU_TO_GPU);
    float positions[6] = {-1, -1, -1, 10, 11, 12};
    vbuf->writeData(0, sizeof(positions), positions);
    sub->vertexData->vertexBufferBinding->setBinding(0, vbuf);
    sub->vertexData->vertexStart = 3;
    sub->vertexData->vertexCount = 3;

    auto ibuf = HardwareBufferManager::getSingleton().createIndexBuffer(HardwareIndexBuffer::IT_16BIT, 6,
                                                                        HBU_CPU_TO_GPU);
    uint16 indices[6] = {1, 2, 0, 0, 1, 2};
    ibuf->writeData(0, sizeof(indices), indices);
    sub->indexData->indexBuffer = ibuf;
    sub->indexData->indexStart = 3;
    sub->indexData->indexCount = 3;

    InstanceBatchShader batch(NULL, mesh, MaterialManager::getSingleton().getDefaultMaterial(), 1, NULL, "");
    RenderOperation op = batch.build(sub);

    uint16 batchIndices[3];
    op.indexData->indexBuffer->readData(0, sizeof(batchIndices), batchIndices);
    EXPECT_EQ(batchIndices[0], 0);
    EXPECT_EQ(batchIndices[1], 1);
    EXPECT_EQ(batchIndices[2], 2);

    float batchPositions[3];
    op.vertexData->vertexBufferBinding->getBuffer(0)->readData(0, sizeof(batchPositions), batchPositions);
    EXPECT_EQ(batchPositions[0], 10);
    EXPECT_EQ(batchPositions[1], 11);
    EXPECT_EQ(batchPositions[2], 12);
}

TEST_F(Instancing, ReusedEntityStartsFresh) {
    SceneManager* sceneMgr = mRoot->createSceneManager();
    Entity* entity = sceneMgr->createEntity("robot.mesh");

    MeshPtr mesh = entity->getMesh();
    InstanceBatchShader batch(NULL, mesh, entity->getSubEntity(0)->getMaterial(), 1, NULL, "");
    InstancedEntity instanced_entity(&batch, 0);
    instanced_entity.setInUse(true);

    instanced_entity.setPosition(Vector3(1, 2, 3));
    instanced_entity.setOrientation(Quaternion(Degree(90), Vector3::UNIT_Y));
    instanced_entity.setScale(Vector3(5, 5, 5));
    instanced_entity.setVisible(false);

    batch.removeInstancedEntity(&instanced_entity);
    InstancedEntity* reused = batch.createInstancedEntity();
    ASSERT_EQ(reused, &instanced_entity);

    EXPECT_EQ(reused->getPosition(), Vector3::ZERO);
    EXPECT_EQ(reused->getOrientation(), Quaternion::IDENTITY);
    EXPECT_EQ(reused->getScale(), Vector3::UNIT_SCALE);
    EXPECT_EQ(reused->getMaxScaleCoef(), 1);
    EXPECT_TRUE(reused->getVisible());
}

TEST_F(Instancing, MaterialLod) {
    SceneManager* sceneMgr = mRoot->createSceneManager();

    MaterialPtr mat = MaterialManager::getSingleton().create("InstancedLodMat", RGN_DEFAULT);
    mat->setLodLevels({100});

    MeshPtr mesh = MeshManager::getSingleton().createPlane("InstancedLodPlane", RGN_DEFAULT,
                                                           Plane(Vector3::UNIT_Z, 0), 1, 1);
    InstanceBatchShader batch(NULL, mesh, mat, 1, NULL, "");
    batch.buildFrom(mesh->getSubMesh(0), RenderOperation());
    sceneMgr->getRootSceneNode()->createChildSceneNode()->attachObject(batch.createInstancedEntity());
    batch._updateBounds();

    auto lodIndexAt = [&](Real distance, Real lodBias) {
        Camera* cam = sceneMgr->createCamera(StringUtil::format("%g %g", distance, lodBias));
        cam->setLodBias(lodBias);
        sceneMgr->getRootSceneNode()->createChildSceneNode(Vector3(0, 0, distance))->attachObject(cam);
        batch._notifyCurrentCamera(cam);
        return batch._getMaterialLodIndex();
    };

    EXPECT_EQ(lodIndexAt(90, 1), 0);
    EXPECT_EQ(lodIndexAt(110, 1), 1);
    EXPECT_EQ(lodIndexAt(130, 2), 0);
    EXPECT_EQ(lodIndexAt(150, 2), 1);
}

#if !OGRE_NO_MESHLOD
TEST_F(Instancing, GroupByMeshLod)
{
    auto scene = mRoot->createSceneManager();
    auto camera = scene->createCamera("camera");
    scene->getRootSceneNode()->attachObject(camera);
    auto mat = MaterialManager::getSingleton().create("Instanced", "General");
    auto pass = mat->getTechnique(0)->getPass(0);
    auto program = GpuProgramManager::getSingleton().createProgram("InstancedVS", "General", "null", GPT_VERTEX_PROGRAM);
    program->setInstancingIncluded(true);
    pass->setGpuProgram(GPT_VERTEX_PROGRAM, program);

    QueuedRenderableCollection queue;
    queue.addOrganisationMode(QueuedRenderableCollection::OM_PASS_GROUP);
    RenderableList objects;
    for (ushort level : {1, 0, 1, 0})
    {
        auto entity = scene->createEntity("robot.mesh");
        scene->getRootSceneNode()->createChildSceneNode()->attachObject(entity);
        entity->setMeshLodBias(1, level, level);
        entity->_notifyCurrentCamera(camera);
        ASSERT_EQ(level, entity->getCurrentLodIndex());
        objects.push_back(entity->getSubEntity(0));
        queue.addRenderable(pass, objects.back());
    }
    struct Visitor : QueuedRenderableVisitor
    {
        RenderableList order;
        void visit(RenderablePass*) override { FAIL(); }
        void visit(const Pass*, RenderableList& rs) override { order = rs; }
    } visitor;
    queue.sort(camera);
    queue.acceptVisitor(&visitor, QueuedRenderableCollection::OM_PASS_GROUP);
    EXPECT_EQ((RenderableList{objects[1], objects[3], objects[0], objects[2]}), visitor.order);
}
#endif
