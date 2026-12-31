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
#include "OgrePageManager.h"
#include "OgreGrid2DPageStrategy.h"
#include "OgreGrid3DPageStrategy.h"
#include "OgreStreamSerialiser.h"
#include "OgreFileSystemLayer.h"
#include "OgreBuildSettings.h"


#include "OgreStaticPluginLoader.h"
#include "OgrePaging.h"
#include "OgreLogManager.h"

using namespace Ogre;

class PageCoreTests : public ::testing::Test
{
public:
    Root* mRoot;
    PageManager* mPageManager;
    SceneManager* mSceneMgr;

    void SetUp() override;
    void TearDown() override;
};
// Register the test suite

//--------------------------------------------------------------------------
void PageCoreTests::SetUp()
{    
    mRoot = OGRE_NEW Root("");

    mPageManager = OGRE_NEW PageManager();

    // make certain the resource location is NOT read-only
    ResourceGroupManager::getSingleton().addResourceLocation("./", "FileSystem",
        ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME, false, false);

    mSceneMgr = mRoot->createSceneManager();
}
//--------------------------------------------------------------------------
void PageCoreTests::TearDown()
{
    OGRE_DELETE mPageManager;
    OGRE_DELETE mRoot;
    FileSystemLayer::removeFile("Collections_Section00000000.page");
}
//--------------------------------------------------------------------------
TEST_F(PageCoreTests,SimpleCreateSaveLoadWorld)
{
    String worldName = "MyWorld";
    String sectionName1 = "Section1";
    String sectionName2 = "Section2";
    PagedWorld* world = mPageManager->createWorld(worldName);
    PagedWorldSection* section = world->createSection("Grid2D", mSceneMgr, sectionName1);
    section = world->createSection("Grid2D", mSceneMgr, sectionName2);

    // Create a page
    Page* p = section->loadOrCreatePage(Vector3::ZERO);

    p->createContentCollection("Simple");

    DataStreamPtr stream = std::make_shared<MemoryDataStream>(4096, true);
    world->save(stream);

    mPageManager->destroyWorld(world);
    world = 0;
    stream->seek(0);
    world = mPageManager->loadWorld(stream);

    EXPECT_EQ(worldName, world->getName());
    EXPECT_EQ((size_t)2, world->getSectionCount());

    section = world->getSection(sectionName1);
    EXPECT_TRUE(section != 0);
    section = world->getSection(sectionName2);
    EXPECT_TRUE(section != 0);
}
//--------------------------------------------------------------------------

TEST_F(PageCoreTests, LoadSectionWithUnknownStrategy)
{
    PagedWorld* world = mPageManager->createWorld("World");
    world->createSection("Grid2D", mSceneMgr, "Section");
    DataStreamPtr stream = std::make_shared<MemoryDataStream>(4096, true);
    world->save(stream);
    mPageManager->destroyWorld(world);

    mPageManager->removeStrategy(mPageManager->getStrategy("Grid2D"));

    stream->seek(0);
    EXPECT_THROW(mPageManager->loadWorld(stream), ItemIdentityException);
}
//--------------------------------------------------------------------------

TEST_F(PageCoreTests, LoadCollectionAfterUnknownType)
{
    PagedWorld* world = mPageManager->createWorld("Collections");
    auto section = world->createSection("Grid2D", mSceneMgr, "Section");
    Page page(0, section);
    {
        StreamSerialiser stream(Root::createFileStream("Collections_Section00000000.page", "General", true));
        stream.writeChunkBegin(Page::CHUNK_ID, Page::CHUNK_VERSION);
        uint32 id = page.getID();
        stream.write(&id);
        for (String type : {"Unknown", "Simple"})
        {
            stream.writeChunkBegin(Page::CHUNK_CONTENTCOLLECTION_DECLARATION_ID);
            stream.write(&type);
            stream.writeChunkEnd(Page::CHUNK_CONTENTCOLLECTION_DECLARATION_ID);
            stream.writeChunkBegin(SimplePageContentCollection::SUBCLASS_CHUNK_ID);
            stream.writeChunkEnd(SimplePageContentCollection::SUBCLASS_CHUNK_ID);
        }
        stream.writeChunkEnd(Page::CHUNK_ID);
    }
    page.load(true);
    ASSERT_EQ(1u, page.getContentCollectionCount());
    EXPECT_EQ("Simple", page.getContentCollection(0)->getType());
}

TEST_F(PageCoreTests, Grid3DOrigin)
{
    Grid3DPageStrategyData data;
    data.setCellSize(Vector3(100, 100, 100));
    data.setOrigin(Vector3(1000, 0, 0));

    int32 x, y, z;
    data.determineGridLocation(Vector3(1000, 0, 0), &x, &y, &z);
    EXPECT_EQ(0, x);

    Vector3 mid;
    data.getMidPointGridSpace(0, 0, 0, mid);
    EXPECT_EQ(Vector3(1000, 0, 0), mid);

    // the origin survives a save / load round trip
    DataStreamPtr stream = std::make_shared<MemoryDataStream>(1024, true);
    {
        StreamSerialiser ser(stream);
        data.save(ser);
    }
    stream->seek(0);
    Grid3DPageStrategyData loaded;
    {
        StreamSerialiser ser(stream);
        loaded.load(ser);
    }
    loaded.getMidPointGridSpace(0, 0, 0, mid);
    EXPECT_EQ(Vector3(1000, 0, 0), mid);
}
//--------------------------------------------------------------------------
