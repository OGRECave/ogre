/*
-----------------------------------------------------------------------------
This source file is part of OGRE
(Object-oriented Graphics Rendering Engine)
For the latest info, see http://www.ogre3d.org/

Copyright (c) 2000-2014 Torus Knot Software Ltd
Also see acknowledgements in Readme.html

You may use this sample code for anything you like, it is not covered by the
same license as the rest of the engine.
-----------------------------------------------------------------------------
*/
#include "SdkSample.h"
#include "SamplePlugin.h"
#include "OgreRectangle2D.h"

using namespace Ogre;
using namespace OgreBites;

/// Visualise fragment execution order over a fixed number of pixels.
class _OgreSampleClassExport Sample_AtomicCounters : public SdkSample, private Ogre::Viewport::Listener
{
public:
    Sample_AtomicCounters()
    {
        mInfo["Title"] = "Atomic Counters";
        mInfo["Description"] = "An example of using atomic counters to visualise GPU rasterization order";
        mInfo["Thumbnail"] = "thumb_atomicc.png";
        mInfo["Category"] = "ShaderFeatures";
    }

    void testCapabilities(const RenderSystemCapabilities* caps) override
    {
        requireMaterial("Example/RasterizationOrder");
    }

    bool frameEnded(const FrameEvent& evt) override
    {
        GpuProgramManager::getSingleton().getSharedParameters("CounterBuffer")->setNamedConstant("ac", 0);
        return true;
    }

    void setupContent() override
    {
        mViewport->setBackgroundColour(ColourValue(0.3, 0.3, 0.3));

        mRectangle = mSceneMgr->createScreenSpaceRect();
        viewportDimensionsChanged(mViewport);
        mViewport->addListener(this);

        MaterialPtr mat = MaterialManager::getSingleton().getByName("Example/RasterizationOrder");
        mRectangle->setMaterial(mat);
        mSceneMgr->getRootSceneNode()->createChildSceneNode()->attachObject(mRectangle);
    }

    /// Stop listening before the scene destroys the rectangle.
    void cleanupContent() override
    {
        mViewport->removeListener(this);
        mRectangle = nullptr;
    }

private:
    /** Keep the pixel count in sync with the divisor in RasterizationOrderFp.glsl.
        @param viewport The viewport containing the sample rectangle.
    */
    void viewportDimensionsChanged(Ogre::Viewport* viewport) override
    {
        const auto width = viewport->getActualWidth();
        const auto height = viewport->getActualHeight();
        if (!width || !height)
            return;

        constexpr float sizeInPixels = 480.0f;
        const float halfWidth = sizeInPixels / width;
        const float halfHeight = sizeInPixels / height;
        mRectangle->setCorners(-halfWidth, halfHeight, halfWidth, -halfHeight, false);
    }

    Ogre::Rectangle2D* mRectangle = nullptr;
};
