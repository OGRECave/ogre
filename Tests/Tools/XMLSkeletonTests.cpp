// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#include "RootWithoutRenderSystemFixture.h"
#include "OgreXMLSkeletonSerializer.h"
#include "OgreAnimation.h"
#include "OgreAnimationTrack.h"
#include "OgreBone.h"
#include "OgreKeyFrame.h"
#include "OgreSkeletonManager.h"
#include "OgreStringConverter.h"

#include <cstdio>

using namespace Ogre;

class XMLSkeletonTests : public RootWithoutRenderSystemFixture
{
protected:
    const String path = testing::TempDir() + "OgreSkeleton-" + StringConverter::toString(reinterpret_cast<size_t>(this)) + ".xml";
    XMLSkeletonSerializer serializer;

    SkeletonPtr makeSkeleton(const String& name)
    {
        auto skel = SkeletonManager::getSingleton().create(name, RGN_DEFAULT, true);
        skel->load();
        return skel;
    }

    void TearDown() override
    {
        std::remove(path.c_str());
        RootWithoutRenderSystemFixture::TearDown();
    }
};

TEST_F(XMLSkeletonTests, RoundTrip)
{
    for (int anonymous = 0; anonymous <= 2; ++anonymous)
    {
        SCOPED_TRACE(anonymous);
        const auto suffix = StringConverter::toString(anonymous);
        auto src = makeSkeleton("source" + suffix);
        auto dst = makeSkeleton("target" + suffix);
        auto root = src->createBone(anonymous > 0 ? "" : "root");
        auto child = src->createBone(anonymous > 1 ? "" : "child");
        root->addChild(child);
        child->addChild(src->createBone("Bone0"));
        root->addChild(src->createBone("Bone0_"));

        // A track may have a handle without an associated node.
        auto track = src->createAnimation("pose", 1)->createNodeTrack(child->getHandle());
        track->createNodeKeyFrame(0)->setTranslate(Vector3(3, 2, 1));
        serializer.exportSkeleton(src.get(), path);
        serializer.importSkeleton(path, dst.get());

        ASSERT_EQ(src->getNumBones(), dst->getNumBones());
        for (auto bone : src->getBones())
        {
            auto copy = dst->getBone(bone->getHandle());
            EXPECT_EQ(bone->getName(), copy->getName());
            if (auto parent = static_cast<Bone*>(bone->getParent()))
            {
                EXPECT_EQ(dst->getBone(parent->getHandle()), copy->getParent());
            }
        }
        auto restored = dst->getAnimation("pose")->getNodeTrack(child->getHandle());
        EXPECT_EQ(dst->getBone(1), restored->getAssociatedNode());
        EXPECT_EQ(Vector3(3, 2, 1), restored->getNodeKeyFrame(0)->getTranslate());
    }
}

TEST_F(XMLSkeletonTests, LegacyReferences)
{
    auto src = makeSkeleton("source");
    auto root = src->createBone("");
    root->addChild(src->createBone("child"));
    serializer.exportSkeleton(src.get(), path);
    pugi::xml_document doc;
    ASSERT_TRUE(doc.load_file(path.c_str()));
    auto xml = doc.child("skeleton");
    auto bones = xml.child("bones");
    for (auto bone : bones.children("bone"))
        bone.remove_attribute("id");
    auto ref = xml.child("bonehierarchy").child("boneparent");
    ASSERT_TRUE(ref.remove_attribute("parentid"));
    ASSERT_TRUE(doc.save_file(path.c_str()));

    auto legacy = makeSkeleton("legacy");
    serializer.importSkeleton(path, legacy.get());
    EXPECT_EQ(legacy->getBone(0), legacy->getBone(1)->getParent());

    bones.append_copy(bones.child("bone"));
    ASSERT_TRUE(doc.save_file(path.c_str()));
    EXPECT_THROW(serializer.importSkeleton(path, makeSkeleton("ambiguous").get()), InvalidParametersException);

    ref.append_attribute("parentid") = 2;
    ref.attribute("parent") = "child";
    ASSERT_TRUE(doc.save_file(path.c_str()));
    auto numeric = makeSkeleton("numeric");
    serializer.importSkeleton(path, numeric.get());
    EXPECT_EQ(numeric->getBone(2), numeric->getBone("child")->getParent());

    ref.attribute("parentid") = "65536";
    ASSERT_TRUE(doc.save_file(path.c_str()));
    EXPECT_THROW(serializer.importSkeleton(path, makeSkeleton("invalid").get()), InvalidParametersException);
}
