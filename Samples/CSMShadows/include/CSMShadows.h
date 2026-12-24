// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
/*  Copyright 2010-2012 Matthew Paul Reid
 */

#include "SdkSample.h"

#include "CSMGpuConstants.h"
#include "ShadowCameraSetupStableCSM.h"

using namespace Ogre;
using namespace OgreBites;

class CSMShadows : public SdkSample
{
public:
    CSMShadows()
    {
        mInfo["Title"] = "CSM Shadows";
        mInfo["Description"] = "A demonstration of a custom shadow camera implementation";
        mInfo["Thumbnail"] = "thumb_csm.png";
        mInfo["Category"] = "Lighting";
    }

    void cleanupContent() override
    {
        mSceneMgr->removeShadowTextureListener(mGpuConstants.get());
        mGpuConstants.reset();
        MeshManager::getSingleton().remove("CSMShadows/Plane", RGN_DEFAULT);
    }

    enum {
        NUM_CASCADES = 4
    };

    void testCapabilities(const Ogre::RenderSystemCapabilities* caps) override
    {
        requireMaterial("CSMShadows/Rockwall");
        requireMaterial("CSMShadows/Athene");
    }

    void setupContent() override
    {
        mCameraMan->setStyle(CS_ORBIT);

        setupGeometry();
        setupLights();
        setupShadows();

        mTrayMgr->showCursor();
    }

private:
    void setupGeometry()
    {
        float scale = 0.5f;
        Vector3 scaleVec(scale, scale, scale);
        {
            SceneNode* node = mSceneMgr->getRootSceneNode()->createChildSceneNode();
            Entity* athene = mSceneMgr->createEntity("athene", "athene.mesh");
            athene->setMaterialName("CSMShadows/Athene");
            node->attachObject(athene);
            node->translate(0, -27 * scale, 0);
            node->yaw(Degree(90));
            node->setScale(scaleVec);
        }

        {
            SceneNode* node = mSceneMgr->getRootSceneNode()->createChildSceneNode();
            Entity* athene = mSceneMgr->createEntity("athene2", "athene.mesh");
            athene->setMaterialName("CSMShadows/Athene");
            node->attachObject(athene);
            node->translate(30, -27 * scale, 22);
            node->yaw(Degree(-45));
            node->setScale(scaleVec);
        }

        Entity* pEnt;
        // Columns
        for (int x = -4; x <= 4; ++x)
        {
            for (int z = -4; z <= 4; ++z)
            {
                if (x != 0 || z != 0)
                {
                    SceneNode* node = mSceneMgr->getRootSceneNode()->createChildSceneNode();
                    pEnt = mSceneMgr->createEntity(StringUtil::format("col%d_%d", x, z), "column.mesh");
                    pEnt->setMaterialName("CSMShadows/Rockwall");
                    node->attachObject(pEnt);
                    node->translate(x * 500, 0, z * 500);
                    node->setScale(scale * 2, scale, scale * 2);
                }
            }
        }

        // Skybox
        mSceneMgr->setSkyBox(true, "Examples/StormySkyBox");

        // Floor plane (use POSM plane def)
        MovablePlane plane("*mPlane");
        plane.normal = Vector3::UNIT_Y;
        plane.d = 107 * scale;
        MeshManager::getSingleton().createPlane("CSMShadows/Plane", RGN_DEFAULT, plane, 6000, 6000, 50, 50, true, 1,
                                                25.0f / scale, 25.0f / scale, Vector3::UNIT_Z);
        Entity* planeEntity = mSceneMgr->createEntity("plane", "CSMShadows/Plane");
        planeEntity->setMaterialName("CSMShadows/Rockwall");
        planeEntity->setCastShadows(false);
        mSceneMgr->getRootSceneNode()->createChildSceneNode()->attachObject(planeEntity);
    }

    void setupLights()
    {
        mSceneMgr->setAmbientLight(ColourValue(0.3, 0.3, 0.3));
        Light* light = mSceneMgr->createLight(Light::LT_DIRECTIONAL);
        Vector3 direction(1, -1, 0.4);
        light->setCastShadows(true);
        light->setShadowFarClipDistance(12000);

        auto node = mSceneMgr->getRootSceneNode()->createChildSceneNode();
        node->attachObject(light);
        node->setDirection(direction.normalisedCopy());
    }

    void setupShadows()
    {
        // GLSL before 4.20 and monolithic programs need explicit sampler assignments.
        for (auto name : {"CSMShadows/Athene", "CSMShadows/Rockwall"})
        {
            auto mat = MaterialManager::getSingleton().getByName(name);
            auto params = mat->getTechnique(0)->getPass(0)->getFragmentProgramParameters();
            if (params->_findNamedConstantDefinition("shadowTexture0", false))
            {
                for (int i = 0; i < NUM_CASCADES; ++i)
                    params->setNamedConstant("shadowTexture" + StringConverter::toString(i), i + 1);
                params->setNamedConstant("jitterMapUnit", NUM_CASCADES + 1);
            }
        }

        // Scene manager shadow settings
        mSceneMgr->setShadowTechnique(SHADOWTYPE_TEXTURE_MODULATIVE_INTEGRATED);
        mSceneMgr->setShadowCasterRenderBackFaces(false);

        mSceneMgr->setShadowTextureCount(NUM_CASCADES);
        mSceneMgr->setShadowTextureCountPerLightType(Light::LT_DIRECTIONAL, NUM_CASCADES);

        mGpuConstants = std::make_unique<CSMGpuConstants>(NUM_CASCADES);
        mSceneMgr->addShadowTextureListener(mGpuConstants.get());

        for (int i = 0; i < NUM_CASCADES; i++)
            mSceneMgr->setShadowTextureConfig(i, 1024, 1024, PF_FLOAT32_R);

        float farClip = 5000.0f;

        // Create the CSM shadow setup
        auto shadowSetup = std::make_shared<StableCSMShadowCameraSetup>();

        float lambda = 0.93f; // lower lamdba means more uniform, higher lambda means more logarithmic
        float firstSplitDist = 50.0f;

        shadowSetup->calculateSplitPoints(NUM_CASCADES, firstSplitDist, farClip, lambda);
        StableCSMShadowCameraSetup::SplitPointList points = shadowSetup->getSplitPoints();

        // Apply settings
        shadowSetup->setSplitPoints(points);
        float splitPadding = 1.0f;
        shadowSetup->setSplitPadding(splitPadding);
        mSceneMgr->setShadowCameraSetup(shadowSetup);
    }

    std::unique_ptr<CSMGpuConstants> mGpuConstants;
};
