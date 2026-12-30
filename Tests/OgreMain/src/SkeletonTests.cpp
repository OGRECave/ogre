// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#include <gtest/gtest.h>

#include "RootWithoutRenderSystemFixture.h"

#include "OgreBone.h"
#include "OgreEntity.h"
#include "OgreMesh.h"
#include "OgreMeshManager.h"
#include "OgreSceneManager.h"
#include "OgreSkeleton.h"
#include "OgreSkeletonInstance.h"
#include "OgreSkeletonManager.h"

using namespace Ogre;

class SkeletonTests : public RootWithoutRenderSystemFixture
{
protected:
    MeshPtr mMesh;
};

TEST_F(SkeletonTests, linkedSkeletonAnimationSource)
{
    auto sceneMgr = mRoot->createSceneManager();
    auto entity = sceneMgr->createEntity("jaiqua.mesh");
    entity->getSkeleton()->addLinkedSkeletonAnimationSource("ninja.skeleton");
    entity->refreshAvailableAnimationState();
    EXPECT_TRUE(entity->getAnimationState("Stealth")); // animation from ninja.sekeleton
}

TEST_F(SkeletonTests, MeshWithSkeletonDestroyedAfterRoot)
{
    mMesh = MeshManager::getSingleton().createManual("Mesh", RGN_DEFAULT);
    auto skeleton = SkeletonManager::getSingleton().create("Skeleton", RGN_DEFAULT, true);
    skeleton->load();
    mMesh->_notifySkeleton(skeleton);

    // drop Root while the fixture, and with it the Mesh and its Skeleton, live on
    mRoot.reset();
}

TEST(AnimationStateTests, BlendMaskUpdates)
{
    AnimationStateSet states;
    auto state = states.createAnimationState("walk", 0, 1);
    auto dirty = states.getDirtyFrameNumber();
    state->createBlendMask(2);
    state->destroyBlendMask();
    EXPECT_EQ(dirty, states.getDirtyFrameNumber());

    state->setEnabled(true);
    dirty = states.getDirtyFrameNumber();
    state->createBlendMask(2, 0.5f);
    EXPECT_EQ(dirty + 1, states.getDirtyFrameNumber());
    state->destroyBlendMask();
    EXPECT_EQ(dirty + 2, states.getDirtyFrameNumber());
    EXPECT_FALSE(state->hasBlendMask());

    AnimationState::BoneBlendMask mask{0.25f, 0.75f};
    state->_setBlendMask(&mask);
    EXPECT_EQ(dirty + 3, states.getDirtyFrameNumber());
    EXPECT_EQ(mask, *state->getBlendMask());

    AnimationState::BoneBlendMask shorter(1), longer(3);
    EXPECT_THROW(state->_setBlendMask(&shorter), InvalidParametersException);
    EXPECT_THROW(state->_setBlendMask(&longer), InvalidParametersException);
    EXPECT_THROW(state->_setBlendMask(nullptr), InvalidParametersException);
    EXPECT_EQ(dirty + 3, states.getDirtyFrameNumber());
    EXPECT_EQ(mask, *state->getBlendMask());
}

TEST_F(SkeletonTests, BlendMaskMustMatchSkeleton)
{
    auto entity = mRoot->createSceneManager()->createEntity("jaiqua.mesh");
    auto states = entity->getAllAnimationStates();
    auto state = states->getAnimationStates().begin()->second;
    state->setEnabled(true);
    state->createBlendMask(1);
    EXPECT_THROW(entity->getSkeleton()->setAnimationState(*states), InvalidParametersException);
}

TEST_F(SkeletonTests, CloneKeepsBlendMask)
{
    auto sceneMgr = mRoot->createSceneManager();
    auto entity = sceneMgr->createEntity("jaiqua.mesh");
    auto state = entity->getAllAnimationStates()->getAnimationStateIterator().begin()->second;
    state->createBlendMask(entity->getSkeleton()->getNumBones());
    state->setBlendMaskEntry(0, 0.0f);

    auto clone = entity->clone("clone");
    auto cloneState = clone->getAnimationState(state->getAnimationName());
    ASSERT_TRUE(cloneState->hasBlendMask());
    EXPECT_EQ(cloneState->getBlendMaskEntry(0), 0.0f);
}

TEST_F(SkeletonTests, AnonymousBones)
{
    auto skeleton = SkeletonManager::getSingleton().create("Skeleton", RGN_DEFAULT, true);
    skeleton->load();
    auto root = skeleton->createBone("", 0);
    auto child = skeleton->createBone("");
    root->addChild(child);
    child->addChild(skeleton->createBone("Bone0"));

    EXPECT_FALSE(skeleton->hasBone(""));
    EXPECT_THROW(skeleton->createBone("Bone0"), ItemIdentityException);
    EXPECT_THROW(skeleton->createBone("", 0), ItemIdentityException);

    SkeletonInstance instance(skeleton);
    instance.load();
    EXPECT_TRUE(instance.getBone(0)->getName().empty());
    EXPECT_TRUE(instance.getBone(1)->getName().empty());
    EXPECT_EQ(instance.getBone(0), instance.getBone(1)->getParent());
    EXPECT_EQ(instance.getBone(1), instance.getBone("Bone0")->getParent());
}

TEST_F(SkeletonTests, AnonymousBoneLodAndMerge)
{
    auto source = SkeletonManager::getSingleton().create("Source", RGN_DEFAULT, true);
    auto lod = SkeletonManager::getSingleton().create("LOD", RGN_DEFAULT, true);
    source->load();
    lod->load();
    auto first = source->createBone("");
    auto second = source->createBone("");
    auto named = source->createBone("named");

    EXPECT_FALSE(lod->hasBone(*first));
    lod->createBone("");
    lod->createBone("named");
    EXPECT_TRUE(lod->hasBone(*first));
    EXPECT_FALSE(lod->hasBone(*second));
    EXPECT_TRUE(lod->hasBone(*named));

    Skeleton::BoneHandleMap map;
    lod->_buildMapBoneByName(source.get(), map);
    EXPECT_EQ((Skeleton::BoneHandleMap{0, 2, 1}), map);
    lod->_mergeSkeletonAnimations(source.get(), map);
    EXPECT_EQ(3, lod->getNumBones());
    EXPECT_TRUE(lod->getBone(2)->getName().empty());
    EXPECT_EQ("named", lod->getBone(1)->getName());
}

TEST_F(SkeletonTests, AnonymousBoneAttachment)
{
    auto skeleton = SkeletonManager::getSingleton().create("Skeleton", RGN_DEFAULT, true);
    skeleton->load();
    auto root = skeleton->createBone();
    EXPECT_EQ("Bone0", root->getName());
    root->addChild(skeleton->createBone(""));
    skeleton->setBindingPose();
    mMesh = MeshManager::getSingleton().createManual("Mesh", RGN_DEFAULT);
    mMesh->_notifySkeleton(skeleton);
    auto scene = mRoot->createSceneManager();
    auto entity = scene->createEntity(mMesh);
    auto child = scene->createEntity("jaiqua.mesh");
    EXPECT_THROW(entity->attachObjectToBone(2, child), InvalidParametersException);
    entity->attachObjectToBone(1, child);
    EXPECT_EQ(entity->getSkeleton()->getBone(1), child->getParentNode()->getParent());
    entity->detachObjectFromBone(child);
    entity->attachObjectToBone("Bone0", child);
    EXPECT_EQ(entity->getSkeleton()->getBone(0), child->getParentNode()->getParent());
    entity->detachObjectFromBone(child);
}
