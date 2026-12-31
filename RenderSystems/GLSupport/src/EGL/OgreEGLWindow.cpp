/*
-----------------------------------------------------------------------------
This source file is part of OGRE
    (Object-oriented Graphics Rendering Engine)
For the latest info, see http://www.ogre3d.org/

Copyright (c) 2008 Renato Araujo Oliveira Filho <renatox@gmail.com>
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
--------------------------------------------------------------------------*/

#include "OgreException.h"
#include "OgreStringConverter.h"


#include "OgreEGLSupport.h"
#include "OgreEGLWindow.h"
#include "OgreEGLContext.h"

#include <EGL/eglext.h>

namespace Ogre {
    EGLWindow::EGLWindow(EGLSupport *glsupport)
        : GLWindow(), mGLSupport(glsupport),
          mWindow(0),
          mNativeDisplay(EGL_DEFAULT_DISPLAY),
          mEglDisplay(EGL_NO_DISPLAY),
          mEglConfig(0),
          mEglSurface(0),
          mHdrDisplay(false)
    {
        mActive = true;//todo
    }

    EGLWindow::~EGLWindow()
    {
        destroy();

        if (mContext)
        {
            delete mContext;
        }

        mContext = 0;
    }

    void EGLWindow::destroy(void)
    {
        if (mClosed)
        {
            return;
        }

        mClosed = true;
        mActive = false;

        if (mIsFullScreen)
        {
            mGLSupport->switchMode();
            switchFullScreen(false);
        }
    }

    void EGLWindow::setFullscreen(bool fullscreen, uint width, uint height)
    {
        short frequency = 0;

        if (mClosed || !mIsTopLevel)
        {
            return;
        }

        if (fullscreen == mIsFullScreen && width == mWidth && height == mHeight)
        {
            return;
        }
        if (fullscreen)
        {
            mGLSupport->switchMode(width, height, frequency);
        }
        else
        {
            mGLSupport->switchMode();
        }

        if (mIsFullScreen != fullscreen)
        {
            switchFullScreen(fullscreen);
        }

        if (!mIsFullScreen)
        {
            resize(width, height);
            reposition(mLeft, mTop);
        }
    }

    void EGLWindow::swapBuffers()
    {
        if (mClosed || mIsExternalGLControl)
        {
            return;
        }
        mContext->setCurrent();
        if (eglSwapBuffers(mEglDisplay, mEglSurface) == EGL_FALSE)
        {
            EGLint error = eglGetError();
            const char* name = error == EGL_BAD_ALLOC ? "EGL_BAD_ALLOC" : "EGL error";
            const char* note = error == EGL_BAD_ALLOC ? ", possibly out of video memory" : "";
            OGRE_EXCEPT(Exception::ERR_RENDERINGAPI_ERROR,
                        StringUtil::format("%s (0x%04X%s)", name, error, note));
        }
    }

    void EGLWindow::getCustomAttribute( const String& name, void* pData )
    {
        if (name == "DISPLAY")
        {
            *static_cast<EGLDisplay*>(pData) = mEglDisplay;
            return;
        }
        else if (name == "GLCONTEXT")
        {
            *static_cast<GLContext**>(pData) = mContext;
            return;
        } 
        else if (name == "WINDOW")
        {
            *static_cast<NativeWindowType*>(pData) = mWindow;
            return;
        } 
    }

    PixelFormat EGLWindow::suggestPixelFormat() const
    {
        return mGLSupport->getContextProfile() == GLNativeSupport::CONTEXT_ES ? PF_BYTE_RGBA : PF_BYTE_RGB;
    }

    void EGLWindow::create(const String& name, unsigned int width, unsigned int height, bool fullScreen,
                           const NameValuePairList* miscParams)
    {
#if OGRE_PLATFORM != OGRE_PLATFORM_EMSCRIPTEN
        int samples = 0;

        if (miscParams)
        {
            NameValuePairList::const_iterator opt;
            if ((opt = miscParams->find("FSAA")) != miscParams->end())
            {
                samples = StringConverter::parseUnsignedInt(opt->second);
            }
            if ((opt = miscParams->find("gamma")) != miscParams->end())
            {
                mHwGamma = StringConverter::parseBool(opt->second);
            }
        }

        int minAttribs[] = {
            EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
            EGL_BLUE_SIZE, 5,
            EGL_GREEN_SIZE, 6,
            EGL_RED_SIZE, 5,
            EGL_DEPTH_SIZE, 16,
            EGL_NONE
        };

        int maxAttribs[] = {
            EGL_RED_SIZE,       8,
            EGL_GREEN_SIZE,     8,
            EGL_BLUE_SIZE,      8,
            EGL_DEPTH_SIZE,     24,
            EGL_ALPHA_SIZE,     8,
            EGL_STENCIL_SIZE,   8,
            EGL_SAMPLE_BUFFERS, 1,
            EGL_SAMPLES, samples,
            EGL_NONE
        };

        mEglConfig = mGLSupport->selectGLConfig(minAttribs, maxAttribs);
        mEglDisplay = mGLSupport->getGLDisplay();

        int pbufferAttribs[] = {
                EGL_WIDTH, int(width),
                EGL_HEIGHT, int(height),
                EGL_NONE, EGL_NONE, EGL_NONE,
        };
        const bool wantSrgb = mHwGamma && mGLSupport->checkExtension("EGL_KHR_gl_colorspace");
        if (wantSrgb)
        {
            pbufferAttribs[4] = EGL_GL_COLORSPACE_KHR;
            pbufferAttribs[5] = EGL_GL_COLORSPACE_SRGB_KHR;
        }

        mEglSurface = eglCreatePbufferSurface(mEglDisplay, mEglConfig, pbufferAttribs);
        if (mEglSurface == EGL_NO_SURFACE && wantSrgb)
        {
            // not every EGL implementation accepts the colorspace attribute on pbuffers
            mHwGamma = false;
            pbufferAttribs[4] = EGL_NONE;
            mEglSurface = eglCreatePbufferSurface(mEglDisplay, mEglConfig, pbufferAttribs);
        }
        else if (mEglSurface == EGL_NO_SURFACE)
        {
            mHwGamma = false;
        }
        mContext = createEGLContext(NULL);
        mIsExternalGLControl = true; // dont want swapBuffers
        mName = name;
        mWidth = width;
        mHeight = height;

        finaliseWindow();
#endif
    }

    ::EGLSurface EGLWindow::createSurfaceFromWindow(::EGLDisplay display,
                                                    NativeWindowType win)
    {
        ::EGLSurface surface;

        int* attrib_list = NULL;
#if OGRE_PLATFORM != OGRE_PLATFORM_EMSCRIPTEN
        int attribs[] = {EGL_GL_COLORSPACE_KHR, EGL_GL_COLORSPACE_SRGB_KHR, EGL_NONE};

        if (mHdrDisplay && mGLSupport->checkExtension("EGL_EXT_gl_colorspace_scrgb_linear"))
        {
            attribs[1] = EGL_GL_COLORSPACE_SCRGB_LINEAR_EXT;
            attrib_list = attribs;
            mHwGamma = true; // hdr implies hw gamma
        }

        if (!attrib_list) // Fallback to sRGB if not HDR or HDR not supported
        {
            mHwGamma = mHwGamma && mGLSupport->checkExtension("EGL_KHR_gl_colorspace");
            if (mHwGamma)
                attrib_list = attribs;
        }
#endif

#ifdef OGRE_WAYLAND
        // the platform entry point takes the wl_egl_window as void*, so it works
        // even where <EGL/eglplatform.h> describes another platform (QNX)
        static auto eglCreatePlatformWindowSurface_ = (PFNEGLCREATEPLATFORMWINDOWSURFACEEXTPROC)
            eglGetProcAddress("eglCreatePlatformWindowSurfaceEXT");
        if (!eglCreatePlatformWindowSurface_)
            OGRE_EXCEPT(Exception::ERR_RENDERINGAPI_ERROR, "EGL_EXT_platform_base required");
        surface = eglCreatePlatformWindowSurface_(display, mEglConfig, reinterpret_cast<void*>(win), attrib_list);
#else
        surface = eglCreateWindowSurface(display, mEglConfig, (EGLNativeWindowType)win, attrib_list);
#endif
        EGL_CHECK_ERROR

        if (surface == EGL_NO_SURFACE)
        {
            OGRE_EXCEPT(Exception::ERR_RENDERINGAPI_ERROR,
                        "Fail to create EGLSurface based on NativeWindowType");
        }
        return surface;
    }

    void EGLWindow::setVSyncEnabled(bool vsync) {
        mVSync = vsync;
        // we need to make our context current to set vsync
        // store previous context to restore when finished.
        ::EGLSurface oldRead = eglGetCurrentSurface(EGL_READ);
        EGL_CHECK_ERROR
        ::EGLSurface oldDraw = eglGetCurrentSurface(EGL_DRAW);
        EGL_CHECK_ERROR
        ::EGLContext  oldContext  = eglGetCurrentContext();
        EGL_CHECK_ERROR
        ::EGLDisplay dpy = mGLSupport->getGLDisplay();

        mContext->setCurrent();

        if (! mIsExternalGLControl )
        {
            eglSwapInterval(dpy, vsync ? mVSyncInterval : 0);
            EGL_CHECK_ERROR
        }

        mContext->endCurrent();

        eglMakeCurrent (dpy, oldDraw, oldRead, oldContext);
        EGL_CHECK_ERROR
    }

    void EGLWindow::finaliseWindow()
    {
        // query selected config
        int Rsz, Gsz, Bsz, Asz, fsaa;
        eglGetConfigAttrib(mEglDisplay, mEglConfig, EGL_RED_SIZE, &Rsz);
        eglGetConfigAttrib(mEglDisplay, mEglConfig, EGL_BLUE_SIZE, &Gsz);
        eglGetConfigAttrib(mEglDisplay, mEglConfig, EGL_GREEN_SIZE, &Bsz);
        eglGetConfigAttrib(mEglDisplay, mEglConfig, EGL_ALPHA_SIZE, &Asz);
        eglGetConfigAttrib(mEglDisplay, mEglConfig, EGL_SAMPLES, &fsaa);

        LogManager::getSingleton().logMessage(
            StringUtil::format("EGLWindow: colourBufferSize=%d/%d/%d/%d gamma=%d FSAA=%d", Rsz, Bsz, Gsz,
                               Asz, mHwGamma, fsaa));

        mActive = true;
        mVisible = true;
        mFSAA = fsaa;
        mClosed = false;
    }
}
