// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#include <gtest/gtest.h>

#include "OgreRoot.h"
#include "OgreOverlaySystem.h"
#include "OgreBorderPanelOverlayElement.h"
#include "OgreTextAreaOverlayElement.h"

using namespace Ogre;

class OverlayTests : public ::testing::Test
{
public:
    std::unique_ptr<Root> mRoot;
    std::unique_ptr<OverlaySystem> mOverlaySystem;

    void SetUp() override
    {
        mRoot.reset(new Root(""));
        mOverlaySystem.reset(new OverlaySystem());
    }
    void TearDown() override
    {
        mOverlaySystem.reset();
        mRoot.reset();
    }
};

//--------------------------------------------------------------------------
TEST_F(OverlayTests, BorderSizeAspectAdjusted)
{
    BorderPanelOverlayElement panel("panel");
    panel.setMetricsMode(GMM_RELATIVE_ASPECT_ADJUSTED);
    panel.setBorderSize(100, 200, 50, 25);

    EXPECT_EQ(panel.getLeftBorderSize(), 100);
    EXPECT_EQ(panel.getRightBorderSize(), 200);
    EXPECT_EQ(panel.getTopBorderSize(), 50);
    EXPECT_EQ(panel.getBottomBorderSize(), 25);

    // instancing a template copies the parameters through their string form
    BorderPanelOverlayElement copy("copy");
    copy.setParameter("metrics_mode", panel.getParameter("metrics_mode"));
    copy.setParameter("border_size", panel.getParameter("border_size"));
    EXPECT_EQ(copy.getParameter("border_size"), "100 200 50 25");
}

//--------------------------------------------------------------------------
TEST_F(OverlayTests, TextAreaSizeAspectAdjusted)
{
    TextAreaOverlayElement text("text");
    text.setMetricsMode(GMM_RELATIVE_ASPECT_ADJUSTED);
    text.setCharHeight(300);
    text.setSpaceWidth(120);

    EXPECT_EQ(text.getCharHeight(), 300);
    EXPECT_EQ(text.getSpaceWidth(), 120);

    // instancing a template copies the parameters through their string form
    TextAreaOverlayElement copy("copy");
    copy.setParameter("metrics_mode", text.getParameter("metrics_mode"));
    copy.setParameter("char_height", text.getParameter("char_height"));
    copy.setParameter("space_width", text.getParameter("space_width"));
    EXPECT_EQ(copy.getParameter("char_height"), "300");
    EXPECT_EQ(copy.getParameter("space_width"), "120");
}
