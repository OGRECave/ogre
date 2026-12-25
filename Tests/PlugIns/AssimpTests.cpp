// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#include "RootWithoutRenderSystemFixture.h"

#include "OgreAssimpLoader.h"
#include "OgreMaterialManager.h"
#include "OgreMeshManager.h"
#include "OgrePass.h"
#include "OgreRoot.h"
#include "OgreTechnique.h"

using namespace Ogre;

class AssimpTests : public RootWithoutRenderSystemFixture
{
public:
    AssimpPlugin mPlugin;

    void SetUp() override
    {
        RootWithoutRenderSystemFixture::SetUp();
        mRoot->installPlugin(&mPlugin);
    }

    void TearDown() override
    {
        mRoot->uninstallPlugin(&mPlugin);
        RootWithoutRenderSystemFixture::TearDown();
    }
};

TEST_F(AssimpTests, MaterialOpacity)
{
    auto mesh = MeshManager::getSingleton().load("opacity.obj", "Tests");
    ASSERT_EQ(mesh->getNumSubMeshes(), 2u);

    auto& matMgr = MaterialManager::getSingleton();

    auto glass = matMgr.getByName("opacity.objglass", "Tests");
    ASSERT_TRUE(glass);
    auto pass = glass->getTechnique(0)->getPass(0);
    EXPECT_EQ(pass->getDiffuse(), ColourValue(0.2, 0.4, 0.6, 0.25));
    EXPECT_TRUE(pass->isTransparent());
    EXPECT_FALSE(pass->getDepthWriteEnabled());

    auto frame = matMgr.getByName("opacity.objframe", "Tests");
    ASSERT_TRUE(frame);
    pass = frame->getTechnique(0)->getPass(0);
    EXPECT_EQ(pass->getDiffuse(), ColourValue(0.8, 0.8, 0.8, 1));
    EXPECT_FALSE(pass->isTransparent());
    EXPECT_TRUE(pass->getDepthWriteEnabled());
}
