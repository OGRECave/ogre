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
#include "OgreStableHeaders.h"

#if defined(_WIN32)
  #include <windows.h>
  #include <processthreadsapi.h>
#endif

namespace Ogre
{
#if OGRE_THREAD_SUPPORT
// Names the *calling* thread. Truncate to 15 chars for Linux compatibility.
static void set_current_thread_name(std::string name)
{
    name = name.substr(0, 15); // truncate to 15 chars for Linux compatibility
#if defined(_WIN32)
    // Windows 10 1607+ / Server 2016+; visible in debuggers and ETW traces.
    std::wstring w(name.begin(), name.end()); // ASCII names only

    // Look it up at runtime: older Windows versions don't provide it, and some
    // MinGW headers do not declare it at all.
    typedef HRESULT (WINAPI *SetThreadDescriptionFn)(HANDLE, PCWSTR);
    static SetThreadDescriptionFn pSetThreadDescription = []() -> SetThreadDescriptionFn
    {
        HMODULE kernel32 = ::GetModuleHandleW(L"kernel32.dll");
        return kernel32 ? reinterpret_cast<SetThreadDescriptionFn>(
                              ::GetProcAddress(kernel32, "SetThreadDescription"))
                        : nullptr;
    }();

    if (pSetThreadDescription)
        pSetThreadDescription(::GetCurrentThread(), w.c_str());

#elif defined(__APPLE__)
    pthread_setname_np(name.c_str()); // current thread only

#elif defined(__linux__)
    pthread_setname_np(pthread_self(), name.c_str());

#elif defined(__FreeBSD__)
    pthread_set_name_np(pthread_self(), name.c_str());

#elif defined(__NetBSD__)
    pthread_setname_np(pthread_self(), "%s", (void*)name.c_str());

#else
    (void)name; // unsupported platform
#endif
}
#endif

    //---------------------------------------------------------------------
    DefaultWorkQueue::DefaultWorkQueue(const String& name)
    : DefaultWorkQueueBase(name), mNumThreadsRegisteredWithRS(0)
    {
    }
    //---------------------------------------------------------------------
    DefaultWorkQueue::~DefaultWorkQueue()
    {
        shutdown();
    }
    //---------------------------------------------------------------------
    void DefaultWorkQueue::startup(bool forceRestart)
    {
        if (mIsRunning)
        {
            if (forceRestart)
                shutdown();
            else
                return;
        }

        mShuttingDown = false;

        LogManager::getSingleton().stream() <<
            "DefaultWorkQueue('" << mName << "') initialising on thread " <<
            OGRE_THREAD_CURRENT_ID
            << ".";

#if OGRE_THREAD_SUPPORT
        if (mWorkerRenderSystemAccess)
            Root::getSingleton().getRenderSystem()->preExtraThreadsStarted();

        mNumThreadsRegisteredWithRS = 0;
        for (size_t i = 0; i < mWorkerThreadCount; ++i)
        {
            OGRE_THREAD_CREATE(t, [this]() { _threadMain(); });
            mWorkers.push_back(t);
        }

        if (mWorkerRenderSystemAccess)
        {
                    OGRE_WQ_LOCK_MUTEX_NAMED(mInitMutex, initLock);
            // have to wait until all threads are registered with the render system
            while (mNumThreadsRegisteredWithRS < mWorkerThreadCount)
                OGRE_THREAD_WAIT(mInitSync, mInitMutex, initLock);

            Root::getSingleton().getRenderSystem()->postExtraThreadsStarted();

        }
#endif

        mIsRunning = true;
    }
    //---------------------------------------------------------------------
    void DefaultWorkQueue::notifyThreadRegistered()
    {
            OGRE_WQ_LOCK_MUTEX(mInitMutex);

        ++mNumThreadsRegisteredWithRS;

        // wake up main thread
        OGRE_THREAD_NOTIFY_ALL(mInitSync);

    }
    //---------------------------------------------------------------------
    void DefaultWorkQueue::shutdown()
    {
        if( !mIsRunning )
            return;

        LogManager::getSingleton().stream() <<
            "DefaultWorkQueue('" << mName << "') shutting down on thread " <<
            OGRE_THREAD_CURRENT_ID
            << ".";

        {
            // set under the lock, so a worker can not miss the notification below
            // between checking the flag and starting to wait
            OGRE_WQ_LOCK_MUTEX(mRequestMutex);
            mShuttingDown = true;
        }

#if OGRE_THREAD_SUPPORT
        // wake all threads (they should check shutting down as first thing after wait)
        OGRE_THREAD_NOTIFY_ALL(mRequestCondition);

        // all our threads should have been woken now, so join
        for (WorkerThreadList::iterator i = mWorkers.begin(); i != mWorkers.end(); ++i)
        {
            (*i)->join();
            OGRE_THREAD_DESTROY(*i);
        }
        mWorkers.clear();
#endif

        mIsRunning = false;
    }
    //---------------------------------------------------------------------
    void DefaultWorkQueue::notifyWorkers()
    {
        // wake up waiting thread
            OGRE_THREAD_NOTIFY_ONE(mRequestCondition);
    }

    //---------------------------------------------------------------------
    void DefaultWorkQueue::waitForNextRequest()
    {
#if OGRE_THREAD_SUPPORT
        // Lock; note that OGRE_THREAD_WAIT will free the lock
            OGRE_WQ_LOCK_MUTEX_NAMED(mRequestMutex, queueLock);
        if (mTasks.empty() && !mShuttingDown)
        {
            // frees lock and suspends the thread
            OGRE_THREAD_WAIT(mRequestCondition, mRequestMutex, queueLock);
        }
        // When we get back here, it's because we've been notified 
        // and thus the thread has been woken up. Lock has also been
        // re-acquired, but we won't use it. It's safe to try processing and fail
        // if another thread has got in first and grabbed the request
#endif

    }
    //---------------------------------------------------------------------
    void DefaultWorkQueue::_threadMain()
    {
        // default worker thread
#if OGRE_THREAD_SUPPORT
        LogManager::getSingleton().stream() << 
            "DefaultWorkQueue('" << getName() << "')::WorkerFunc - thread " 
            << OGRE_THREAD_CURRENT_ID << " starting.";

        set_current_thread_name("[Ogre] Worker");

        // Initialise the thread for RS if necessary
        if (mWorkerRenderSystemAccess)
        {
            Root::getSingleton().getRenderSystem()->registerThread();
            notifyThreadRegistered();
        }

        // Spin forever until we're told to shut down
        while (!isShuttingDown())
        {
            waitForNextRequest();
            _processNextRequest();
        }

        LogManager::getSingleton().stream() << 
            "DefaultWorkQueue('" << getName() << "')::WorkerFunc - thread " 
            << OGRE_THREAD_CURRENT_ID << " stopped.";
#endif
    }

}
