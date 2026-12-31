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
#include "OgreAnimation.h"
#include "OgreAnimationTrack.h"
#include "OgreKeyFrame.h"
#include "OgreBone.h"
#include "OgreSceneManager.h"
#include "OgreSkeletonInstance.h"
#include "OgreSubEntity.h"
#include "OgreVertexIndexData.h"
#include "RootWithoutRenderSystemFixture.h"

using namespace Ogre;

//--------------------------------------------------------------------------
TEST(AnimationTests, CloneSplineNodeTrack)
{
    Animation anim("walk", 2);
    anim.setInterpolationMode(Animation::IM_SPLINE);
    NodeAnimationTrack* track = anim.createNodeTrack(0);
    track->createNodeKeyFrame(0)->setTranslate(Vector3(0, 0, 0));
    track->createNodeKeyFrame(1)->setTranslate(Vector3(10, 0, 0));
    track->createNodeKeyFrame(2)->setTranslate(Vector3(10, 10, 0));

    TransformKeyFrame expected(0, 0);
    track->getInterpolatedKeyFrame(anim._getTimeIndex(0.5), &expected);

    std::unique_ptr<Animation> copy(anim.clone("walk2"));
    TransformKeyFrame actual(0, 0);
    copy->getNodeTrack(0)->getInterpolatedKeyFrame(copy->_getTimeIndex(0.5), &actual);

    EXPECT_TRUE(actual.getTranslate().positionEquals(expected.getTranslate()));
}

typedef RootWithoutRenderSystemFixture EntityAnimationTests;

TEST_F(EntityAnimationTests, ManualBoneUpdatesSharedEntities)
{
    auto scene = mRoot->createSceneManager();
    auto first = scene->createEntity("jaiqua.mesh");
    auto second = scene->createEntity("jaiqua.mesh");
    auto third = scene->createEntity("jaiqua.mesh");
    second->shareSkeletonInstanceWith(first);
    third->shareSkeletonInstanceWith(first);
    auto bone = first->getSkeleton()->getRootBones().front();
    bone->setManuallyControlled(true);

    auto firstVertexX = [](Entity* entity) {
        auto data = entity->getSubEntity(0)->getVertexDataForBinding();
        auto pos = data->vertexDeclaration->findElementBySemantic(VES_POSITION);
        auto buffer = data->vertexBufferBinding->getBuffer(pos->getSource());
        float x;
        buffer->readData(data->vertexStart * buffer->getVertexSize() + pos->getOffset(), sizeof(x), &x);
        return x;
    };

    first->_updateAnimation();
    second->_updateAnimation();
    third->_updateAnimation();
    auto dirtyFrame = first->getAllAnimationStates()->getDirtyFrameNumber();
    mRoot->_fireFrameRenderingQueued();

    // Move twice in one frame and reverse which entity consumes the manual change.
    for (int i = 0; i < 2; ++i)
    {
        float before = firstVertexX(first);
        bone->translate(10, 0, 0);
        first->_updateAnimation();
        second->_updateAnimation();
        third->_updateAnimation();

        EXPECT_NE(before, firstVertexX(first));
        EXPECT_FLOAT_EQ(firstVertexX(first), firstVertexX(second));
        EXPECT_FLOAT_EQ(firstVertexX(first), firstVertexX(third));
        EXPECT_EQ(dirtyFrame, first->getAllAnimationStates()->getDirtyFrameNumber());
        std::swap(first, third);
    }
}

TEST_F(EntityAnimationTests, PoseTrackRejectsOutOfRangePoseIndex)
{
    Animation anim("pose", 1);
    VertexData vertexData;
    VertexAnimationTrack* track = anim.createVertexTrack(0, &vertexData, VAT_POSE);
    track->createVertexPoseKeyFrame(0)->addPoseReference(1, 1.0f);

    PoseList poses;
    EXPECT_THROW(track->applyToVertexData(&vertexData, anim._getTimeIndex(0), 1.0f, &poses),
                 Exception);
}
