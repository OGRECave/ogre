#include "RootWithoutRenderSystemFixture.h"

#include "OgreLodConfig.h"
#include "OgreDefaultHardwareBufferManager.h"
#include "OgreVertexIndexData.h"
#include "OgreEdgeListBuilder.h"
#include "OgreMesh.h"
#include "OgreMeshManager.h"
#include "OgreSubMesh.h"
#include "OgreMeshSerializer.h"
#include "OgreRoot.h"
#include "OgreException.h"
#include "OgreArchive.h"
#include "OgreArchiveManager.h"
#include "OgreFileSystem.h"
#include "OgreConfigFile.h"
#include "OgreMeshLodGenerator.h"
#include "OgrePixelCountLodStrategy.h"
#include "OgreLodCollapseCostQuadric.h"
#include "OgreRenderWindow.h"
#include "OgreLodConfigSerializer.h"
#include "OgreWorkQueue.h"

using namespace Ogre;

class MeshLodTests : public RootWithoutRenderSystemFixture
{
public:
    MeshPtr mMesh;

    void SetUp() override;
    void TearDown() override;
    void runMeshLodConfigTests(LodConfig::Advanced& advanced);
    void blockedWaitForLodGeneration(const MeshPtr& mesh);
    void addProfile(LodConfig& config);
    void setTestLodConfig(LodConfig& config);
};

//--------------------------------------------------------------------------
void MeshLodTests::SetUp()
{
    RootWithoutRenderSystemFixture::SetUp();

    new MeshLodGenerator;
    // Create the mesh for testing
    mMesh = MeshManager::getSingleton().load("Sinbad.mesh", ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
}
//--------------------------------------------------------------------------
void MeshLodTests::TearDown()
{
    if (mMesh) {
        mMesh->unload();
        mMesh.reset();
    }
    OGRE_DELETE MeshLodGenerator::getSingletonPtr();
    RootWithoutRenderSystemFixture::TearDown();
}
//--------------------------------------------------------------------------
void MeshLodTests::addProfile(LodConfig& config)
{
    // Get the first two vertices and put the edge into the profile
    // It doesn't matter if there is no such edge, because edges are removed and created dynamically.
    // The vertex positions should exist or you get an assert.
    VertexData* vertexData = config.mesh->getSubMesh(0)->vertexData;
    const VertexElement* elemPos = vertexData->vertexDeclaration->findElementBySemantic(VES_POSITION);
    HardwareVertexBufferSharedPtr vbuf = vertexData->vertexBufferBinding->getBuffer(elemPos->getSource());
    assert(vbuf->getNumVertices() > 2);
    unsigned char* vertex = static_cast<unsigned char*>(vbuf->lock(HardwareBuffer::HBL_READ_ONLY));
    float* pFloat;
    elemPos->baseVertexPointerToElement(vertex, &pFloat);
    ProfiledEdge edge;
    edge.src.x = *pFloat++;
    edge.src.y = *pFloat++;
    edge.src.z = *pFloat;
    vertex += vbuf->getVertexSize();
    elemPos->baseVertexPointerToElement(vertex, &pFloat);
    edge.dst.x = *pFloat++;
    edge.dst.y = *pFloat++;
    edge.dst.z = *pFloat;
    edge.cost = LodData::NEVER_COLLAPSE_COST;
    config.advanced.profile.push_back(edge);
    vbuf->unlock();
}
//--------------------------------------------------------------------------
TEST_F(MeshLodTests,MeshLodGenerator)
{
    LodConfig config;
    setTestLodConfig(config);

    MeshLodGenerator& gen = MeshLodGenerator::getSingleton();
    gen.generateLodLevels(config);
    addProfile(config);
    config.advanced.useBackgroundQueue = false;
    config.advanced.useCompression = false;
    config.advanced.useVertexNormals = false;
    gen.generateLodLevels(config);

    LodConfig config2(config);
    config2.advanced.useBackgroundQueue = true;
    config2.mesh->removeLodLevels();
    gen.generateLodLevels(config);
    blockedWaitForLodGeneration(config.mesh);
    EXPECT_TRUE(config.levels.size() == config2.levels.size());
    for (size_t i = 0; i < config.levels.size(); i++) 
    {
        EXPECT_TRUE(config.levels[i].outSkipped == config2.levels[i].outSkipped);
        EXPECT_TRUE(config.levels[i].outUniqueVertexCount == config2.levels[i].outUniqueVertexCount);
    }
}
//--------------------------------------------------------------------------
/// places the vertices behind other data in the buffers, as in a buffer shared with other meshes
static void addVertexPadding(VertexData* data, size_t padding)
{
    // copy, the bindings are replaced below
    auto bindings = data->vertexBufferBinding->getBindings();
    for (const auto& binding : bindings)
    {
        auto src = binding.second;
        size_t vertexSize = src->getVertexSize();
        auto dst = HardwareBufferManager::getSingleton().createVertexBuffer(
            vertexSize, src->getNumVertices() + padding, src->getUsage(), src->hasShadowBuffer());

        // positions far away from the mesh, which would change the result if read
        std::vector<float> garbage(dst->getSizeInBytes() / sizeof(float), 1e5f);
        dst->writeData(0, garbage.size() * sizeof(float), garbage.data(), true);
        dst->copyData(*src, 0, padding * vertexSize, src->getSizeInBytes());
        data->vertexBufferBinding->setBinding(binding.first, dst);
    }
    data->vertexStart += padding;
}
//--------------------------------------------------------------------------
TEST_F(MeshLodTests, VertexStart)
{
    // edge lists for stencil shadows still require vertexStart 0
    mMesh->freeEdgeList();
    MeshPtr padded = mMesh->clone("MeshLodTestsPadded.mesh");
    if (padded->sharedVertexData)
        addVertexPadding(padded->sharedVertexData, 7);
    for (auto subMesh : padded->getSubMeshes())
    {
        if (!subMesh->useSharedVertices)
            addVertexPadding(subMesh->vertexData, 7);
    }

    LodConfig config;
    setTestLodConfig(config);
    config.advanced.useBackgroundQueue = false;
    LodConfig paddedConfig(config);
    paddedConfig.mesh = padded;

    MeshLodGenerator& gen = MeshLodGenerator::getSingleton();
    gen.generateLodLevels(config);
    gen.generateLodLevels(paddedConfig);

    ASSERT_EQ(config.levels.size(), paddedConfig.levels.size());
    for (size_t i = 0; i < config.levels.size(); i++)
    {
        EXPECT_EQ(config.levels[i].outSkipped, paddedConfig.levels[i].outSkipped);
        EXPECT_EQ(config.levels[i].outUniqueVertexCount, paddedConfig.levels[i].outUniqueVertexCount);
    }

    ASSERT_EQ(mMesh->getNumSubMeshes(), padded->getNumSubMeshes());
    for (size_t i = 0; i < mMesh->getNumSubMeshes(); i++)
    {
        const auto& lods = mMesh->getSubMesh(i)->mLodFaceList;
        const auto& paddedLods = padded->getSubMesh(i)->mLodFaceList;
        ASSERT_EQ(lods.size(), paddedLods.size());
        for (size_t j = 0; j < lods.size(); j++)
            EXPECT_EQ(lods[j]->indexCount, paddedLods[j]->indexCount);
    }
}
//--------------------------------------------------------------------------
/// loses the previous contents when locked with HBL_DISCARD, as D3D11 does
class DiscardingBuffer : public DefaultHardwareBuffer
{
public:
    using DefaultHardwareBuffer::DefaultHardwareBuffer;
    void* lock(size_t offset, size_t length, LockOptions options) override
    {
        void* data = DefaultHardwareBuffer::lock(offset, length, options);
        if (options == HBL_DISCARD)
            memset(data, 0xCD, length);
        return data;
    }
};

class DiscardingBufferManager : public DefaultHardwareBufferManagerBase
{
public:
    HardwareIndexBufferPtr createIndexBuffer(HardwareIndexBuffer::IndexType type, size_t numIndexes,
                                             HardwareBuffer::Usage usage, bool useShadowBuffer) override
    {
        return std::make_shared<HardwareIndexBuffer>(
            this, type, numIndexes, new DiscardingBuffer(HardwareIndexBuffer::indexSize(type) * numIndexes));
    }
};
//--------------------------------------------------------------------------
TEST_F(MeshLodTests, EmptySubMeshes)
{
    DiscardingBufferManager bufferManager;
    mMesh->setHardwareBufferManager(&bufferManager);
    // building it would read the vertices at the generated indices
    mMesh->freeEdgeList();

    for (bool useCompression : {false, true})
    {
        LodConfig config;
        setTestLodConfig(config);
        // the small submeshes have no triangles left in both levels
        config.levels.clear();
        config.createGeneratedLodLevel(10, 0.9);
        config.createGeneratedLodLevel(9, 0.95);
        config.advanced.useCompression = useCompression;
        MeshLodGenerator::getSingleton().generateLodLevels(config);

        size_t dummyCount = 0;
        for (auto subMesh : mMesh->getSubMeshes())
        {
            EXPECT_EQ(subMesh->mLodFaceList.size(), config.levels.size());
            for (auto lod : subMesh->mLodFaceList)
            {
                std::vector<uint16> indices(lod->indexCount);
                lod->indexBuffer->readData(lod->indexStart * sizeof(uint16), indices.size() * sizeof(uint16),
                                           indices.data());
                EXPECT_LT(*std::max_element(indices.begin(), indices.end()), subMesh->vertexData->vertexCount);
                dummyCount += indices == std::vector<uint16>{0, 0, 0};
            }
        }
        EXPECT_GT(dummyCount, 0u);
    }

    mMesh->setHardwareBufferManager(nullptr);
}
//--------------------------------------------------------------------------
void MeshLodTests::blockedWaitForLodGeneration(const MeshPtr& mesh)
{
    bool success = false;
    const int timeout = 5000;
    WorkQueue* wq = Root::getSingleton().getWorkQueue();
    for (int i = 0; i < timeout; i++) 
    {
        OGRE_THREAD_SLEEP(1);
        wq->processMainThreadTasks(); // Injects the Lod if ready
        if (mesh->getNumLodLevels() != 1) {
            success = true;
            break;
        }
    }
    // timeout
    EXPECT_TRUE(success);
}
//--------------------------------------------------------------------------
TEST_F(MeshLodTests,LodConfigSerializer)
{
    LodConfig config, config2;
    setTestLodConfig(config);
    addProfile(config);
    LodConfigSerializer serializer;
    auto stream = std::make_shared<MemoryDataStream>(
        "testLodConfigSerializer.lodconfig", 16 * 1024, true);
    serializer.exportLodConfig(config, stream);
    DataStreamPtr readStream = std::make_shared<MemoryDataStream>(
        "testLodConfigSerializer.lodconfig", stream->getPtr(), stream->tell(), false, true);
    serializer.importLodConfig(&config2, readStream);
    EXPECT_EQ(config.mesh->getHandle(), config2.mesh->getHandle());
    EXPECT_EQ(config.strategy, config2.strategy);
    EXPECT_EQ(config.advanced.outsideWalkAngle, config.advanced.outsideWalkAngle);
    EXPECT_EQ(config.advanced.outsideWeight, config.advanced.outsideWeight);
    EXPECT_EQ(config.advanced.useBackgroundQueue, config.advanced.useBackgroundQueue);
    EXPECT_EQ(config.advanced.useCompression, config.advanced.useCompression);
    EXPECT_EQ(config.advanced.useVertexNormals, config.advanced.useVertexNormals);

    {
        // Compare profiles
        LodProfile& p1 = config.advanced.profile;
        LodProfile& p2 = config2.advanced.profile;

        ASSERT_EQ(p1.size(), p2.size());
        for (size_t i = 0; i < p1.size(); i++)
        {
            EXPECT_EQ(p1[i].src, p2[i].src);
            EXPECT_EQ(p1[i].dst, p2[i].dst);
            EXPECT_FLOAT_EQ(p1[i].cost, p2[i].cost);
        }
    }

    {
        // Compare Lod Levels
        LodConfig::LodLevelList& l1 = config.levels;
        LodConfig::LodLevelList& l2 = config2.levels;

        ASSERT_EQ(l1.size(), l2.size());
        for (size_t i = 0; i < l1.size(); i++)
        {
            EXPECT_EQ(l1[i].distance , l2[i].distance);
            EXPECT_EQ(l1[i].manualMeshName, l2[i].manualMeshName);
            EXPECT_EQ(l1[i].reductionMethod, l2[i].reductionMethod);
            EXPECT_FLOAT_EQ(l1[i].reductionValue, l2[i].reductionValue);
        }
    }
}
//--------------------------------------------------------------------------
TEST_F(MeshLodTests,ManualLodLevels)
{
    MeshLodGenerator& gen = MeshLodGenerator::getSingleton();
    LodConfig config;
    setTestLodConfig(config);
    gen.generateLodLevels(config, LodCollapseCostPtr(new LodCollapseCostQuadric()));
}
//--------------------------------------------------------------------------
TEST_F(MeshLodTests,QuadricError)
{
    LodConfig config;
    setTestLodConfig(config);
    MeshLodGenerator& gen = MeshLodGenerator::getSingleton();
    gen.generateLodLevels(config, LodCollapseCostPtr(new LodCollapseCostQuadric()));
}
//--------------------------------------------------------------------------
void MeshLodTests::setTestLodConfig(LodConfig& config)
{
    config.mesh = mMesh;
    config.strategy = PixelCountLodStrategy::getSingletonPtr();
    config.levels.clear();
    config.createGeneratedLodLevel(10, 0.1);
    config.createGeneratedLodLevel(9, 0.2);
    config.createGeneratedLodLevel(8, 0.3);
    config.advanced.outsideWeight = 1.0;
    config.advanced.useCompression = true;
    config.advanced.useVertexNormals = true;
    config.advanced.useBackgroundQueue = false;
}
//--------------------------------------------------------------------------
