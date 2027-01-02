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

#include "OgreRoot.h"
#include "OgreTerrain.h"
#include "OgreTerrainQuadTreeNode.h"
#include "OgreTerrainGroup.h"
#include "OgreTerrainMaterialGeneratorA.h"
#include "OgreShaderGenerator.h"
#include "OgreMaterialManager.h"
#include "OgreWorkQueue.h"
#include "OgreRay.h"
#include "OgreFileSystemLayer.h"

#include "OgreBuildSettings.h"
#include "OgreStaticPluginLoader.h"
#include "OgreConfigFile.h"
#include "OgreResourceGroupManager.h"
#include "OgreLogManager.h"
#include "OgreSTBICodec.h"
#include "OgreStreamSerialiser.h"
#include "OgreDefaultHardwareBufferManager.h"

using namespace Ogre;

class TerrainTests : public ::testing::Test
{
public:
    Root* mRoot;
    SceneManager* mSceneMgr;
    TerrainGlobalOptions* mTerrainOpts;

    void SetUp() override;
    void TearDown() override;
};

//--------------------------------------------------------------------------
void TerrainTests::SetUp()
{
    mRoot = OGRE_NEW Root("");


    STBIImageCodec::startup();

    mTerrainOpts = OGRE_NEW TerrainGlobalOptions();

    // Load resource paths from config file
    ConfigFile cf;
    cf.load(FileSystemLayer(OGRE_VERSION_NAME).getConfigFilePath("resources.cfg"));

    // Go through all sections & settings in the file
    String secName, typeName, archName;
    ConfigFile::SettingsBySection_::const_iterator seci;
    for(seci = cf.getSettingsBySection().begin(); seci != cf.getSettingsBySection().end(); ++seci) {
        secName = seci->first;
        const ConfigFile::SettingsMultiMap& settings = seci->second;
        ConfigFile::SettingsMultiMap::const_iterator i;
        for (i = settings.begin(); i != settings.end(); ++i)
        {
            typeName = i->first;
            archName = i->second;
            ResourceGroupManager::getSingleton().addResourceLocation(
                archName, typeName, secName);
        }
    }

    mSceneMgr = mRoot->createSceneManager();
}
//--------------------------------------------------------------------------
void TerrainTests::TearDown()
{
    STBIImageCodec::shutdown();
    OGRE_DELETE mTerrainOpts;
    RTShader::ShaderGenerator::destroy();
    OGRE_DELETE mRoot;
}
//--------------------------------------------------------------------------
TEST_F(TerrainTests, shadowFilter)
{
    using namespace RTShader;
    ASSERT_TRUE(ShaderGenerator::initialize());
    TerrainMaterialGeneratorA generator;
    auto shadow = generator.getMainRenderState()->getSubRenderState(SRS_SHADOW_MAPPING);
    ASSERT_NE(shadow, nullptr);
    EXPECT_TRUE(shadow->setParameter("filter", "pcf16"));
    EXPECT_TRUE(shadow->setParameter("filter", "pcf4"));
}

TEST_F(TerrainTests, rayIntersectsAllAlignments)
{
    const Terrain::Alignment aligns[] = {
        Terrain::ALIGN_X_Z, Terrain::ALIGN_X_Y, Terrain::ALIGN_Y_Z};
    const Vector3 ups[] = {Vector3::UNIT_Y, Vector3::UNIT_Z, Vector3::UNIT_X};

    for (size_t i = 0; i < 3; ++i)
    {
        Terrain t(mSceneMgr);

        Terrain::ImportData imp;
        imp.terrainAlign = aligns[i];
        imp.terrainSize = 17;
        imp.maxBatchSize = 9;
        imp.minBatchSize = 5;
        imp.worldSize = 100;
        imp.constantHeight = 0;
        imp.pos = Vector3(10, 20, 30);
        ASSERT_TRUE(t.prepare(imp));

        Vector3 localPoint;
        t.getPoint(8, 8, &localPoint);
        const Vector3 worldPoint = localPoint + t.getPosition();
        const Vector3& up = ups[i];

        Ray ray(worldPoint + up * 50.0f, -up);
        std::pair<bool, Vector3> hit = t.rayIntersects(ray);
        ASSERT_TRUE(hit.first);
        EXPECT_NEAR(hit.second.x, worldPoint.x, 0.01f);
        EXPECT_NEAR(hit.second.y, worldPoint.y, 0.01f);
        EXPECT_NEAR(hit.second.z, worldPoint.z, 0.01f);
    }
}

TEST_F(TerrainTests, rayIntersectsCascade)
{
    Terrain::ImportData imp;
    imp.terrainSize = 17;
    imp.maxBatchSize = 9;
    imp.minBatchSize = 5;
    imp.worldSize = 100;
    imp.constantHeight = 0;

    Terrain a(mSceneMgr), b(mSceneMgr);
    ASSERT_TRUE(a.prepare(imp));
    imp.pos = Vector3(100, 0, 0);
    ASSERT_TRUE(b.prepare(imp));
    a.setNeighbour(Terrain::NEIGHBOUR_EAST, &b);

    // starts above a, lands at x = 100 inside b
    Ray ray(Vector3(0, 10, 0), Vector3(1, -0.1f, 0).normalisedCopy());
    EXPECT_FALSE(a.rayIntersects(ray).first);

    // distanceLimit 0 means no limit
    std::pair<bool, Vector3> hit = a.rayIntersects(ray, true);
    ASSERT_TRUE(hit.first);
    EXPECT_NEAR(hit.second.x, 100, 0.01f);
    EXPECT_NEAR(hit.second.y, 0, 0.01f);
}

TEST_F(TerrainTests, heightClampedToEdge)
{
    // height rises along x: 0 at the left edge, 16 at the right
    const int N = 17;
    std::vector<float> heights(N * N);
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++)
            heights[y * N + x] = float(x);

    Terrain::ImportData imp;
    imp.terrainSize = N;
    imp.maxBatchSize = 9;
    imp.minBatchSize = 5;
    imp.worldSize = 160;
    imp.inputFloat = heights.data();

    Terrain t(mSceneMgr);
    ASSERT_TRUE(t.prepare(imp));

    for (Real x : {-81.0f, -90.0f, -100.0f, -1000.0f})
        EXPECT_FLOAT_EQ(t.getHeightAtWorldPosition(x, 0, 0), 0) << "x = " << x;
    for (Real x : {81.0f, 1000.0f})
        EXPECT_FLOAT_EQ(t.getHeightAtWorldPosition(x, 0, 0), 16) << "x = " << x;
    EXPECT_FLOAT_EQ(t.getHeightAtTerrainPosition(-0.5f, -0.5f), 0);
}

TEST_F(TerrainTests, heightAtWorldPositionAllAlignments)
{
    // height = x index of the point
    const int N = 17;
    std::vector<float> heights(N * N);
    for (int i = 0; i < N * N; i++)
        heights[i] = float(i % N);

    for (auto align : {Terrain::ALIGN_X_Z, Terrain::ALIGN_X_Y, Terrain::ALIGN_Y_Z})
    {
        Terrain::ImportData imp;
        imp.terrainAlign = align;
        imp.terrainSize = N;
        imp.maxBatchSize = 9;
        imp.minBatchSize = 5;
        imp.worldSize = 160;
        imp.pos = Vector3(10, 20, 30);
        imp.inputFloat = heights.data();

        Terrain t(mSceneMgr);
        ASSERT_TRUE(t.prepare(imp));

        for (uint32 x : {2, 12})
        {
            Vector3 pos;
            t.getPoint(x, 5, &pos);
            EXPECT_FLOAT_EQ(t.getHeightAtWorldPosition(pos + t.getPosition()), float(x)) << "align " << align;
        }
    }
}

TEST_F(TerrainTests, blendTextureIndex)
{
    Terrain t(mSceneMgr);

    Terrain::ImportData imp;
    imp.terrainSize = 17;
    imp.maxBatchSize = 9;
    imp.minBatchSize = 5;
    imp.worldSize = 100;
    imp.constantHeight = 0;
    ASSERT_TRUE(t.prepare(imp));

    // each blend texture holds 4 layers, so layers 1-4 use texture 0 and 5 uses texture 1
    while (t.getLayerCount() < 6)
        t.addLayer(Real(100));

    for (uint8 i = 1; i < t.getLayerCount(); ++i)
        EXPECT_EQ(t.getBlendTextureIndex(i), t.getLayerBlendTextureIndex(i).first);
}

TEST_F(TerrainTests, largeTerrainRowSkipNoOverflow)
{
    // Height depends only on the source row, so every vertex in a row has the same height.
    const uint16 N = 4097;
    std::vector<float> heights(size_t(N) * N);
    for (uint16 y = 0; y < N; ++y)
        for (uint16 x = 0; x < N; ++x)
            heights[size_t(y) * N + x] = float(y);

    Terrain::ImportData imp;
    imp.terrainSize = N;
    imp.maxBatchSize = 65;
    imp.minBatchSize = 33;
    imp.worldSize = 4096;
    imp.inputFloat = heights.data();

    Terrain t(mSceneMgr);
    ASSERT_TRUE(t.prepare(imp));

    TerrainQuadTreeNode* root = t.getQuadTree();
    ASSERT_NE(root, nullptr);
    const uint16 res = 65;
    root->assignVertexData(0, 1, res, res);
    VertexData* vd = root->getCpuVertexData();
    ASSERT_NE(vd, nullptr);
    HardwareVertexBufferPtr posbuf = vd->vertexBufferBinding->getBuffer(0);
    ASSERT_NE(posbuf, nullptr);

    const VertexDeclaration* dcl = vd->vertexDeclaration;
    const bool compressed = dcl->findElementBySemantic(VES_POSITION)->getType() == VET_SHORT2;
    const size_t stride = posbuf->getVertexSize();
    const uint16 inc = (N - 1) / (res - 1);
    const unsigned char* data = static_cast<const unsigned char*>(posbuf->lock(HardwareBuffer::HBL_READ_ONLY));
    auto heightAt = [&](uint16 row) -> float
    {
        const unsigned char* vertex = data + size_t(row) * res * stride;
        return compressed ? *reinterpret_cast<const float*>(vertex + 4) : reinterpret_cast<const float*>(vertex)[1];
    };
    const float base = heightAt(0);
    for (uint16 row = 1; row < res; ++row)
        EXPECT_FLOAT_EQ(heightAt(row) - base, float(row * inc)) << "row = " << row;
    posbuf->unlock();
}

TEST_F(TerrainTests, maxBatchSizeLargerThanTerrain)
{
    Terrain::ImportData imp;
    imp.terrainSize = 33;
    imp.minBatchSize = 17;
    imp.maxBatchSize = 65;
    imp.worldSize = 100;
    imp.constantHeight = 0;

    Terrain t(mSceneMgr);
    ASSERT_TRUE(t.prepare(imp));
    EXPECT_EQ(t.getMaxBatchSize(), 33);
    EXPECT_EQ(t.getNumLodLevels(), 2);
    EXPECT_EQ(t.getNumLodLevelsPerLeaf(), 2);
}

TEST_F(TerrainTests, create)
{
    Terrain* t = OGRE_NEW Terrain(mSceneMgr);
    Image img;
    img.load("terrain.png", ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);

    Terrain::ImportData imp;
    imp.inputImage = &img;
    imp.terrainSize = 513;
    imp.worldSize = 1000;
    imp.minBatchSize = 33;
    imp.maxBatchSize = 65;
    ASSERT_TRUE(t->prepare(imp));

    {
        DefaultHardwareBufferManager hbm;
        StreamSerialiser ser(Root::createFileStream("TerrainTest.dat"));
        t->save(ser);
        OGRE_DELETE t;
    }

    // read-back from file
    t = OGRE_NEW Terrain(mSceneMgr);
    StreamSerialiser ser(Root::openFileStream("TerrainTest.dat"));
    ASSERT_TRUE(t->prepare(ser));
    ASSERT_EQ(t->getSize(), imp.terrainSize);

    OGRE_DELETE t;

    FileSystemLayer::removeFile("TerrainTest.dat");
}
//--------------------------------------------------------------------------
struct PlainMaterialGenerator : public TerrainMaterialGenerator
{
    PlainMaterialGenerator() { mLayerDecl.push_back(TerrainLayerSampler("albedo", PF_BYTE_RGBA)); }
    MaterialPtr generate(const Terrain* t) override { return get(t->getMaterialName()); }
    MaterialPtr generateForCompositeMap(const Terrain* t) override { return get(t->getMaterialName() + "/c"); }
    static MaterialPtr get(const String& name)
    {
        return static_pointer_cast<Material>(MaterialManager::getSingleton().createOrRetrieve(name, RGN_DEFAULT).first);
    }
};

TEST_F(TerrainTests, groupStitchesImportedNeighbourEdges)
{
    DefaultHardwareBufferManager hbm;
    mRoot->getWorkQueue()->startup();
    mTerrainOpts->setDefaultMaterialGenerator(std::make_shared<PlainMaterialGenerator>());

    // file based terrain, loaded after the imported one
    {
        Terrain t(mSceneMgr);
        Terrain::ImportData imp;
        imp.terrainSize = 17;
        imp.maxBatchSize = 9;
        imp.minBatchSize = 5;
        imp.worldSize = 100;
        imp.constantHeight = 60;
        ASSERT_TRUE(t.prepare(imp));
        StreamSerialiser ser(Root::createFileStream("TerrainNeighbourTest.dat"));
        t.save(ser);
    }
    ResourceGroupManager::getSingleton().addResourceLocation(".", "FileSystem", "TerrainNeighbourTest");

    {
        TerrainGroup group(mSceneMgr, Terrain::ALIGN_X_Z, 17, 100);
        group.setResourceGroup("TerrainNeighbourTest");
        group.getDefaultImportSettings().maxBatchSize = 9;
        group.getDefaultImportSettings().minBatchSize = 5;
        group.defineTerrain(0, 0, 0.0f);
        group.defineTerrain(1, 0, "TerrainNeighbourTest.dat");
        group.defineTerrain(0, 1, 30.0f);
        group.loadAllTerrains(true);
        while (group.isDerivedDataUpdateInProgress())
            mRoot->getWorkQueue()->processMainThreadTasks();

        Terrain* t00 = group.getTerrain(0, 0);
        Terrain* t10 = group.getTerrain(1, 0);
        Terrain* t01 = group.getTerrain(0, 1);
        ASSERT_TRUE(t00 && t10 && t01);
        for (long i = 1; i < 16; ++i)
        {
            // imported tile matches the file based tile loaded after it
            EXPECT_FLOAT_EQ(t00->getHeightAtPoint(16, i), t10->getHeightAtPoint(0, i));
            // and imported tiles match each other
            EXPECT_FLOAT_EQ(t00->getHeightAtPoint(i, 16), t01->getHeightAtPoint(i, 0));
        }
    }

    ResourceGroupManager::getSingleton().destroyResourceGroup("TerrainNeighbourTest");
    FileSystemLayer::removeFile("TerrainNeighbourTest.dat");
}
