// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#include <gtest/gtest.h>

#include "Ogre.h"
#include "OgreRenderQueue.h"

using namespace Ogre;

TEST(DefaultDebugDrawerTests, CameraSuppressesOnlyNodeAxes)
{
    struct Listener : RenderQueue::RenderableListener
    {
        std::vector<RenderOperation::OperationType> mOperations;
        bool renderableQueued(Renderable* renderable, uint8, ushort, Technique**, RenderQueue*) override
        {
            RenderOperation op;
            renderable->getRenderOperation(op);
            mOperations.push_back(op.operationType);
            return false;
        }
    } listener;

    DefaultHardwareBufferManager buffers;
    Root root("");
    MaterialManager::getSingleton().initialise();
    auto scene = root.createSceneManager();
    scene->getRenderQueue()->setRenderableListener(&listener);
    auto drawer = scene->getDebugDrawer();

    auto node = scene->getRootSceneNode()->createChildSceneNode();
    Frustum frustum("Frustum");
    node->attachObject(&frustum);
    auto camera = scene->createCamera("Camera");
    node->attachObject(camera);
    node->setDisplaySceneNode(true);
    node->showBoundingBox(true);
    node->_update(true, true);

    drawer->drawSceneNode(node);
    drawer->postFindVisibleObjects(scene, SceneManager::IRS_RENDER_TO_TEXTURE, nullptr);
    ASSERT_EQ(1u, listener.mOperations.size());
    EXPECT_EQ(RenderOperation::OT_LINE_LIST, listener.mOperations.front());

    // A frustum without a camera still gets axes.
    listener.mOperations.clear();
    node->detachObject(camera);
    node->showBoundingBox(false);
    node->_update(true, true);
    drawer->drawSceneNode(node);
    drawer->postFindVisibleObjects(scene, SceneManager::IRS_NONE, nullptr);
    ASSERT_EQ(1u, listener.mOperations.size());
    EXPECT_EQ(RenderOperation::OT_TRIANGLE_LIST, listener.mOperations.front());
}
