
// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#include <gtest/gtest.h>

#include <OgrePlugin.h>
#include <OgreConfigFile.h>
#include <fstream>
#include <OgreEntity.h>
#include <OgreSubEntity.h>
#include <OgreParticleSystemManager.h>
#include <OgreParticleAffector.h>
#include <OgreParticle.h>

#include "RootWithoutRenderSystemFixture.h"

using namespace Ogre;

#if !defined(OGRE_STATIC_LIB) && OGRE_PLATFORM == OGRE_PLATFORM_LINUX
TEST(PluginTests, rejectNonPluginLibrary)
{
    Root root("", "", "");
    // OgreMain is loadable but has no plugin entry points. A failed load
    // must not be remembered on retry or at shutdown.
    EXPECT_THROW(root.loadPlugin("libOgreMain"), ItemIdentityException);
    EXPECT_THROW(root.loadPlugin("libOgreMain"), ItemIdentityException);
}
#endif

typedef RootWithoutRenderSystemFixture DotSceneTests;

TEST_F(DotSceneTests, exportImport)
{
    String pluginsCfg = mFSLayer->getConfigFilePath("plugins.cfg");
    ConfigFile cf;
    cf.load(pluginsCfg);

    auto pluginDir = cf.getSetting("PluginFolder");

    try
    {
        mRoot->loadPlugin(pluginDir+"/Plugin_DotScene");
    }
    catch (const std::exception& e)
    {
        GTEST_SKIP() << "Plugin_DotScene not found";
    }

    mRoot->getInstalledPlugins().front()->initialise();

    auto sceneMgr = mRoot->createSceneManager();
    auto entity = sceneMgr->createEntity("Entity", "jaiqua.mesh");
    auto entityUnlit = sceneMgr->createEntity("EntityUnlit", "jaiqua.mesh");
    entityUnlit->setMaterialName("BaseWhiteNoLighting");
    auto camera = sceneMgr->createCamera("MainCamera");
    auto light = sceneMgr->createLight();
    sceneMgr->getRootSceneNode()->createChildSceneNode(Vector3(1, 0, 0))->attachObject(entity);
    sceneMgr->getRootSceneNode()->createChildSceneNode(Vector3(0, 1, 0))->attachObject(camera);
    sceneMgr->getRootSceneNode()->createChildSceneNode(Vector3(0, 0, 1))->attachObject(light);
    sceneMgr->getRootSceneNode()->createChildSceneNode(Vector3(1, 1, 1))->attachObject(entityUnlit);

    sceneMgr->getRootSceneNode()->saveChildren("DotSceneTest.scene");

    sceneMgr->clearScene();
    sceneMgr->destroyAllCameras();

    EXPECT_TRUE(sceneMgr->getRootSceneNode()->getChildren().empty());

    sceneMgr->getRootSceneNode()->loadChildren("DotSceneTest.scene");

    EXPECT_EQ(sceneMgr->getRootSceneNode()->getChildren().size(), 4);

    for (auto c : sceneMgr->getRootSceneNode()->getChildren())
        EXPECT_EQ(dynamic_cast<SceneNode*>(c)->getAttachedObjects().size(), 1);

    EXPECT_TRUE(sceneMgr->getCamera("MainCamera")->getParentSceneNode()->getPosition() == Vector3(0, 1, 0));
    EXPECT_TRUE(sceneMgr->getEntity("Entity")->getParentSceneNode()->getPosition() == Vector3(1, 0, 0));
    EXPECT_EQ(sceneMgr->getEntity("EntityUnlit")->getSubEntity(0)->getMaterialName(), "BaseWhiteNoLighting");

    FileSystemLayer::removeFile("DotSceneTest.scene");

    mRoot->getInstalledPlugins().front()->shutdown();
}

TEST_F(DotSceneTests, loadTwiceWithNamePrefix)
{
    String pluginsCfg = mFSLayer->getConfigFilePath("plugins.cfg");
    ConfigFile cf;
    cf.load(pluginsCfg);

    auto pluginDir = cf.getSetting("PluginFolder");

    try
    {
        mRoot->loadPlugin(pluginDir+"/Plugin_DotScene");
    }
    catch (const std::exception& e)
    {
        GTEST_SKIP() << "Plugin_DotScene not found";
    }

    mRoot->getInstalledPlugins().front()->initialise();

    auto sceneMgr = mRoot->createSceneManager();
    auto camera = sceneMgr->createCamera("Camera");
    auto light = sceneMgr->createLight("Light");
    sceneMgr->getRootSceneNode()->createChildSceneNode("CameraNode")->attachObject(camera);
    sceneMgr->getRootSceneNode()->createChildSceneNode("LightNode")->attachObject(light);

    sceneMgr->getRootSceneNode()->saveChildren("DotScenePrefixTest.scene");

    sceneMgr->clearScene();
    sceneMgr->destroyAllCameras();

    for (const char* prefix : {"A_", "B_"})
    {
        auto node = sceneMgr->getRootSceneNode()->createChildSceneNode();
        std::map<String, Any> options;
        options["namePrefix"] = String(prefix);
        node->getUserObjectBindings().setUserAny("_DotSceneLoaderOptions", options);
        EXPECT_NO_THROW(node->loadChildren("DotScenePrefixTest.scene"));
        EXPECT_EQ(node->getChildren().size(), 2);
    }

    EXPECT_TRUE(sceneMgr->hasCamera("A_Camera"));
    EXPECT_TRUE(sceneMgr->hasCamera("B_Camera"));
    EXPECT_TRUE(sceneMgr->hasLight("A_Light"));
    EXPECT_TRUE(sceneMgr->hasLight("B_Light"));

    FileSystemLayer::removeFile("DotScenePrefixTest.scene");

    mRoot->getInstalledPlugins().front()->shutdown();
}

TEST_F(DotSceneTests, trackTargetWithNamePrefix)
{
    String pluginsCfg = mFSLayer->getConfigFilePath("plugins.cfg");
    ConfigFile cf;
    cf.load(pluginsCfg);

    auto pluginDir = cf.getSetting("PluginFolder");

    try
    {
        mRoot->loadPlugin(pluginDir+"/Plugin_DotScene");
    }
    catch (const std::exception& e)
    {
        GTEST_SKIP() << "Plugin_DotScene not found";
    }

    mRoot->getInstalledPlugins().front()->initialise();

    std::ofstream("DotSceneTrackTest.scene") << "<scene formatVersion=\"1.1\"><nodes>"
                                                "<node name=\"Target\"><position x=\"10\" y=\"0\" z=\"0\"/></node>"
                                                "<node name=\"Looker\"><lookTarget nodeName=\"Target\"/></node>"
                                                "<node name=\"Tracker\"><trackTarget nodeName=\"Target\"/></node>"
                                                "</nodes></scene>";

    auto sceneMgr = mRoot->createSceneManager();
    auto node = sceneMgr->getRootSceneNode()->createChildSceneNode();
    std::map<String, Any> options;
    options["namePrefix"] = String("A_");
    node->getUserObjectBindings().setUserAny("_DotSceneLoaderOptions", options);
    node->loadChildren("DotSceneTrackTest.scene");

    EXPECT_EQ(sceneMgr->getSceneNode("A_Tracker")->getAutoTrackTarget(), sceneMgr->getSceneNode("A_Target"));
    EXPECT_TRUE(sceneMgr->getSceneNode("A_Looker")->getOrientation().zAxis().positionEquals(Vector3::NEGATIVE_UNIT_X));

    FileSystemLayer::removeFile("DotSceneTrackTest.scene");

    mRoot->getInstalledPlugins().front()->shutdown();
}
typedef RootWithoutRenderSystemFixture ParticleFXTests;

TEST_F(ParticleFXTests, TextureAnimatorStart)
{
    String pluginsCfg = mFSLayer->getConfigFilePath("plugins.cfg");
    ConfigFile cf;
    cf.load(pluginsCfg);
    auto pluginDir = cf.getSetting("PluginFolder");

    try
    {
        mRoot->loadPlugin(pluginDir+"/Plugin_ParticleFX");
    }
    catch (const std::exception& e)
    {
        GTEST_SKIP() << "Plugin_ParticleFX not found";
    }

    auto affector = ParticleSystemManager::getSingleton()._createAffector("TextureAnimator", NULL);
    affector->setParameter("texcoord_start", "4");
    affector->setParameter("texcoord_count", "4");

    Particle p;
    affector->_initParticle(&p);
    EXPECT_EQ(p.mTexcoordIndex, 4);

    affector->setParameter("random_offset", "true");
    affector->_initParticle(&p);
    EXPECT_GE(p.mTexcoordIndex, 4);
    EXPECT_LT(p.mTexcoordIndex, 8);

    ParticleSystemManager::getSingleton()._destroyAffector(affector);
}
