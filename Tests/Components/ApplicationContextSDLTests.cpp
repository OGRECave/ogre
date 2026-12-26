// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#include <gtest/gtest.h>
#include <SDL_events.h>
#include <SDL_hints.h>
#include <SDL_version.h>
#include <SDL_video.h>

#include "OgreApplicationContext.h"
#include "OgreRenderWindow.h"
#include "OgreRoot.h"

namespace
{
class TestWindow : public Ogre::RenderWindow
{
public:
    void create(const Ogre::String&, unsigned int, unsigned int, bool, const Ogre::NameValuePairList*) override {}
    void destroy() override {}
    void copyContentsToMemory(const Ogre::Box&, const Ogre::PixelBox&, FrameBuffer) override {}
    bool requiresTextureFlipping() const override { return false; }
    void reposition(int, int) override { ADD_FAILURE() << "A move event must not move the native window"; }
};

struct TestContext : OgreBites::ApplicationContextSDL
{
    TestContext(TestWindow& win, SDL_Window* native) : ApplicationContextSDL("")
    {
        mWindows.push_back({&win, native});
    }

    void windowMoved(Ogre::RenderWindow* win) override
    {
        ++mMoves;
        win->getMetrics(mWidth, mHeight, mLeft, mTop);
    }

    int mMoves = 0, mLeft = 0, mTop = 0;
    unsigned int mWidth = 0, mHeight = 0;
};
}

TEST(ApplicationContextSDLTests, MoveUpdatesMetricsBeforeCallback)
{
    if (SDL_GetCurrentVideoDriver())
        GTEST_SKIP() << "Another video driver is active";
    struct VideoScope
    {
#if SDL_VERSION_ATLEAST(2, 24, 0)
        // SDL2 checks the driver hint even when VideoInit names the dummy driver.
        bool setHint = !SDL_GetHint(SDL_HINT_VIDEODRIVER) && SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
#endif
        ~VideoScope()
        {
            SDL_VideoQuit();
#if SDL_VERSION_ATLEAST(2, 24, 0)
            if (setHint)
                SDL_ResetHint(SDL_HINT_VIDEODRIVER);
#endif
        }
    } video;
    if (SDL_VideoInit("dummy") < 0)
        GTEST_SKIP() << SDL_GetError();

    SDL_Window* native = SDL_CreateWindow("test", 0, 0, 32, 24, SDL_WINDOW_HIDDEN);
    ASSERT_NE(nullptr, native) << SDL_GetError();
    Ogre::Root root("");
    TestWindow win;
    win.resize(32, 24);
    TestContext context(win, native);

    SDL_Event event{};
    event.type = SDL_WINDOWEVENT;
    event.window.windowID = SDL_GetWindowID(native);
    event.window.event = SDL_WINDOWEVENT_MOVED;
    event.window.data1 = -73;
    event.window.data2 = 102;
    ASSERT_EQ(1, SDL_PushEvent(&event));
    context.pollEvents();

    EXPECT_EQ(1, context.mMoves);
    EXPECT_EQ(-73, context.mLeft);
    EXPECT_EQ(102, context.mTop);
    EXPECT_EQ(32u, context.mWidth);
    EXPECT_EQ(24u, context.mHeight);
}
