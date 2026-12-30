// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.

#include "OgreApplicationContext.h"

#include "OgreException.h"
#include "OgreRoot.h"
#include "OgreRenderWindow.h"

#include <SDL.h>
#include <SDL_video.h>
#include <SDL_syswm.h>

#include "SDLInputMapping.h"

// OGRE_WAYLAND is only defined (as 1) for wayland builds
#ifndef OGRE_WAYLAND
#define OGRE_WAYLAND 0
#endif

namespace OgreBites {

// returns the window size in view points and the scale to its pixel size
static void getWindowSize(SDL_Window* win, int& width, int& height, float& scale)
{
    SDL_GetWindowSize(win, &width, &height);
    scale = 1.0f;
#if SDL_VERSION_ATLEAST(2, 26, 0)
    int pixelWidth, pixelHeight;
    SDL_GetWindowSizeInPixels(win, &pixelWidth, &pixelHeight);
    if (width > 0 && pixelWidth > 0)
        scale = float(pixelWidth) / width;
    else if (height > 0 && pixelHeight > 0)
        scale = float(pixelHeight) / height;
#endif
}

ApplicationContextSDL::ApplicationContextSDL(const Ogre::String& appName) : ApplicationContextBase(appName)
{
}

void ApplicationContextSDL::addInputListener(NativeWindowType* win, InputListener* lis)
{
    mInputListeners.insert(std::make_pair(SDL_GetWindowID(win), lis));
}


void ApplicationContextSDL::removeInputListener(NativeWindowType* win, InputListener* lis)
{
    mInputListeners.erase(std::make_pair(SDL_GetWindowID(win), lis));
}

NativeWindowPair ApplicationContextSDL::createWindow(const Ogre::String& name, Ogre::uint32 w, Ogre::uint32 h, Ogre::NameValuePairList miscParams)
{
    NativeWindowPair ret = {NULL, NULL};

    if(!SDL_WasInit(SDL_INIT_VIDEO)) {
        if(SDL_GameControllerAddMappingsFromFile("gamecontrollerdb.txt") > 0)
            Ogre::LogManager::getSingleton().logMessage("[SDL] gamecontrollerdb.txt loaded");

#if OGRE_PLATFORM == OGRE_PLATFORM_LINUX
        // The EGL backend is built for one windowing system only, so do not let
        // SDL pick the other one (e.g. X11 on a Wayland session) unless the
        // application chose a driver explicitly.
        if (!SDL_getenv("SDL_VIDEODRIVER"))
            SDL_setenv("SDL_VIDEODRIVER", OGRE_WAYLAND ? "wayland" : "x11", 1);
#endif

        if (SDL_InitSubSystem(SDL_INIT_VIDEO) < 0)
            OGRE_EXCEPT(Ogre::Exception::ERR_RENDERINGAPI_ERROR,
                        Ogre::String("SDL video initialization failed: ") + SDL_GetError());
        SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
    }

    auto p = mRoot->getRenderSystem()->getRenderWindowDescription();
    miscParams.insert(p.miscParams.begin(), p.miscParams.end());
    p.miscParams = miscParams;
    p.name = name;

    if(w > 0 && h > 0)
    {
        p.width = w;
        p.height= h;
    }

    int flags = p.useFullScreen ? SDL_WINDOW_FULLSCREEN : SDL_WINDOW_RESIZABLE;
#if OGRE_PLATFORM == OGRE_PLATFORM_LINUX
    // ALLOW_HIGHDPI makes SDL size the Wayland drawable in physical pixels and
    // enables wp_fractional_scale. Ogre still gets view point dimensions and
    // allocates the backbuffer in pixels using contentScalingFactor.
    flags |= SDL_WINDOW_ALLOW_HIGHDPI;
#endif
    int d = Ogre::StringConverter::parseInt(miscParams["monitorIndex"], 1) - 1;
    ret.native =
        SDL_CreateWindow(p.name.c_str(), SDL_WINDOWPOS_UNDEFINED_DISPLAY(d),
                         SDL_WINDOWPOS_UNDEFINED_DISPLAY(d), p.width, p.height, flags);

#if OGRE_PLATFORM != OGRE_PLATFORM_EMSCRIPTEN
    SDL_SysWMinfo wmInfo;
    SDL_VERSION(&wmInfo.version);
    SDL_GetWindowWMInfo(ret.native, &wmInfo);
#endif

    // for tiny rendersystem
    p.miscParams["sdlwin"] = Ogre::StringConverter::toString(size_t(ret.native));

#if OGRE_PLATFORM == OGRE_PLATFORM_LINUX
    if (wmInfo.subsystem == SDL_SYSWM_WAYLAND)
    {
#ifdef SDL_VIDEO_DRIVER_WAYLAND
        Ogre::LogManager::getSingleton().logMessage("[SDL] Creating Wayland window");
        p.miscParams["externalWlDisplay"] = Ogre::StringConverter::toString(size_t(wmInfo.info.wl.display));
        p.miscParams["externalWlSurface"] = Ogre::StringConverter::toString(size_t(wmInfo.info.wl.surface));

        int widthPt, heightPt;
        float scale;
        getWindowSize(ret.native, widthPt, heightPt, scale);
        p.width = widthPt;
        p.height = heightPt;
        // an explicit value from the render system options or the caller wins
        if (p.miscParams.find("contentScalingFactor") == p.miscParams.end())
            p.miscParams["contentScalingFactor"] = Ogre::StringConverter::toString(scale);
#endif
    }
    else if (wmInfo.subsystem == SDL_SYSWM_X11)
    {
#ifdef SDL_VIDEO_DRIVER_X11
        Ogre::LogManager::getSingleton().logMessage("[SDL] Creating X11 window");
        p.miscParams["externalWindowHandle"] = Ogre::StringConverter::toString(size_t(wmInfo.info.x11.window));
#endif
    }
#elif OGRE_PLATFORM == OGRE_PLATFORM_WIN32
    p.miscParams["externalWindowHandle"] = Ogre::StringConverter::toString(size_t(wmInfo.info.win.window));
#elif OGRE_PLATFORM == OGRE_PLATFORM_APPLE
    assert(wmInfo.subsystem == SDL_SYSWM_COCOA);
    p.miscParams["externalWindowHandle"] = Ogre::StringConverter::toString(size_t(wmInfo.info.cocoa.window));
#endif

    if(!mWindows.empty())
    {
        // additional windows should reuse the context
        p.miscParams["currentGLContext"] = "true";
    }

    ret.render = mRoot->createRenderWindow(p);
    mWindows.push_back(ret);
    return ret;
}

void ApplicationContextSDL::_destroyWindow(const NativeWindowPair& win)
{
    ApplicationContextBase::_destroyWindow(win);
    if(win.native)
        SDL_DestroyWindow(win.native);
}

void ApplicationContextSDL::setWindowGrab(NativeWindowType* win, bool _grab)
{
    SDL_bool grab = SDL_bool(_grab);

    SDL_SetWindowGrab(win, grab);
#if OGRE_PLATFORM != OGRE_PLATFORM_APPLE
    // osx workaround: mouse motion events are gone otherwise
    SDL_SetRelativeMouseMode(grab);
#else
    SDL_ShowCursor(!grab);
#endif
}

float ApplicationContextSDL::getDisplayDPI() const
{
    OgreAssert(!mWindows.empty(), "create a window first");
    float vdpi = -1;
    if(SDL_GetDisplayDPI(0, NULL, NULL, &vdpi) == 0 && vdpi > 0)
        return vdpi;

    return ApplicationContextBase::getDisplayDPI();
}

void ApplicationContextSDL::shutdown()
{
    ApplicationContextBase::shutdown();

    // the render system may still use the native display (e.g. EGL on Wayland),
    // so it has to be shut down before SDL closes the video subsystem
    if(mRoot)
    {
        mRoot->saveConfig();
        OGRE_DELETE mRoot;
        mRoot = NULL;
    }

    if(SDL_WasInit(SDL_INIT_VIDEO)) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
}

void ApplicationContextSDL::pollEvents()
{
    if(mWindows.empty())
    {
        // SDL events not initialized
        return;
    }

    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        switch (event.type)
        {
        case SDL_QUIT:
            mRoot->queueEndRendering();
            break;
        case SDL_WINDOWEVENT:
            if(event.window.event != SDL_WINDOWEVENT_RESIZED)
                continue;

            for(auto & window : mWindows)
            {
                if(event.window.windowID != SDL_GetWindowID(window.native))
                    continue;

                Ogre::RenderWindow* win = window.render;
                win->resize(event.window.data1, event.window.data2);
                windowResized(win);
            }
            break;
        case SDL_JOYDEVICEADDED:
            if(!SDL_IsGameController(event.cdevice.which))
            {
                SDL_JoystickOpen(event.cdevice.which);
                Ogre::LogManager::getSingleton().logMessage("Opened Joystick");
            }
            break;
        case SDL_CONTROLLERDEVICEADDED:
            if(auto c = SDL_GameControllerOpen(event.cdevice.which))
            {
                const char* name = SDL_GameControllerName(c);
                Ogre::LogManager::getSingleton().stream() << "Opened Gamepad: " << (name ? name : "unnamed");
            }
            break;
        case SDL_FINGERDOWN:
        case SDL_FINGERMOTION:
        case SDL_FINGERUP:
            // In a finger event, the usual windowID offset holds the touch device ID.
#if SDL_VERSION_ATLEAST(2, 0, 12)
            _fireInputEvent(convert(event), event.tfinger.windowID);
#else
            _fireInputEvent(convert(event), SDL_GetWindowID(mWindows.front().native));
#endif
            break;
        // touches arrive as finger events, so skip the mouse events SDL emulates from them
        case SDL_MOUSEMOTION:
            if(event.motion.which != SDL_TOUCH_MOUSEID)
                _fireInputEvent(convert(event), event.window.windowID);
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            if(event.button.which != SDL_TOUCH_MOUSEID)
                _fireInputEvent(convert(event), event.window.windowID);
            break;
        default:
            _fireInputEvent(convert(event), event.window.windowID);
            break;
        }
    }
}

}
