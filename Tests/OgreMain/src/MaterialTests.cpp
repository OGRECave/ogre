// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
// SPDX-License-Identifier: MIT

#include <gtest/gtest.h>

#include "OgreDataStream.h"
#include "OgreGpuProgramManager.h"
#include "OgreLight.h"
#include "OgreMaterial.h"
#include "OgreMaterialManager.h"
#include "OgreMaterialSerializer.h"
#include "OgrePass.h"
#include "OgreRoot.h"
#include "OgreTechnique.h"
#include "OgreTextureManager.h"
#include "OgreTextureUnitState.h"

using namespace Ogre;

TEST(MaterialTests, Serializer)
{
    Root root;
    DefaultTextureManager texMgr;

    String group = "General";

    auto mat = std::make_shared<Material>(nullptr, "Material Name", 0, group);
    auto pass = mat->createTechnique()->createPass();
    auto tus = pass->createTextureUnitState();
    tus->setContentType(TextureUnitState::CONTENT_SHADOW);
    tus->setName("Test TUS");
    pass->setAmbient(ColourValue::Green);

    pass->createTextureUnitState("TextureName");

    // export to string
    MaterialSerializer ser;
    ser.queueForExport(mat);
    auto str = ser.getQueuedAsString();

    // printf("%s\n", str.c_str());

    // load again
    DataStreamPtr stream = std::make_shared<MemoryDataStream>("memory.material", &str[0], str.size());
    MaterialManager::getSingleton().parseScript(stream, group);

    auto mat2 = MaterialManager::getSingleton().getByName("Material Name", group);
    ASSERT_TRUE(mat2);
    EXPECT_EQ(mat2->getTechniques().size(), mat->getTechniques().size());
    EXPECT_EQ(mat2->getTechniques()[0]->getPasses()[0]->getAmbient(), ColourValue::Green);
    EXPECT_EQ(mat2->getTechniques()[0]->getPasses()[0]->getTextureUnitState(0)->getName(),
              "Test TUS");
    EXPECT_EQ(mat2->getTechniques()[0]->getPasses()[0]->getTextureUnitState("Test TUS")->getContentType(),
              TextureUnitState::CONTENT_SHADOW);
    EXPECT_EQ(mat2->getTechniques()[0]->getPasses()[0]->getTextureUnitState(1)->getTextureName(),
              "TextureName");
}

TEST(MaterialTests, LateShadowCaster)
{
    Root root("");
    auto tech = MaterialManager::getSingleton().create("Material", RGN_DEFAULT)->createTechnique();
    tech->setShadowCasterMaterial("Caster");
    EXPECT_FALSE(tech->getShadowCasterMaterial());

    MaterialManager::getSingleton().create("Caster", RGN_DEFAULT);

    // force call _load() due to missing rendersystem
    tech->_load();

    EXPECT_TRUE(tech->getShadowCasterMaterial());
}

TEST(MaterialTests, TessellationProgramRefs)
{
    Root root;

    String group = "General";
    auto& gpm = GpuProgramManager::getSingleton();
    gpm.createProgram("hs", group, "null", GPT_HULL_PROGRAM);
    gpm.createProgram("ds", group, "null", GPT_DOMAIN_PROGRAM);

    auto mat = std::make_shared<Material>(nullptr, "Material Name", 0, group);
    auto pass = mat->createTechnique()->createPass();
    pass->setGpuProgram(GPT_HULL_PROGRAM, gpm.getByName("hs", group));
    pass->setGpuProgram(GPT_DOMAIN_PROGRAM, gpm.getByName("ds", group));

    MaterialSerializer ser;
    ser.queueForExport(mat);
    auto str = ser.getQueuedAsString();

    DataStreamPtr stream = std::make_shared<MemoryDataStream>("memory.material", &str[0], str.size());
    MaterialManager::getSingleton().parseScript(stream, group);

    auto mat2 = MaterialManager::getSingleton().getByName("Material Name", group);
    ASSERT_TRUE(mat2);
    EXPECT_TRUE(mat2->getTechnique(0)->getPass(0)->hasTessellationHullProgram());
    EXPECT_TRUE(mat2->getTechnique(0)->getPass(0)->hasTessellationDomainProgram());
}

TEST(MaterialTests, IterateRectLights)
{
    Root root("");
    String src = "material Mat { technique { pass { iteration once_per_light rect } } }";
    DataStreamPtr stream = std::make_shared<MemoryDataStream>("memory.material", &src[0], src.size());
    MaterialManager::getSingleton().parseScript(stream, RGN_DEFAULT);

    auto pass = MaterialManager::getSingleton().getByName("Mat")->getTechnique(0)->getPass(0);
    EXPECT_EQ(pass->getOnlyLightType(), Light::LT_RECTLIGHT);
}

TEST(MaterialTests, ColourOpExTwoManualColours)
{
    Root root("");
    String src = "material Mat { technique { pass { texture_unit {"
                 " colour_op_ex modulate src_manual src_manual 1 0 0 0 0 1 } } } }";
    DataStreamPtr stream = std::make_shared<MemoryDataStream>("memory.material", &src[0], src.size());
    MaterialManager::getSingleton().parseScript(stream, RGN_DEFAULT);

    auto tus = MaterialManager::getSingleton().getByName("Mat")->getTechnique(0)->getPass(0)->getTextureUnitState(0);
    EXPECT_EQ(tus->getColourBlendMode().colourArg1, ColourValue(1, 0, 0));
    EXPECT_EQ(tus->getColourBlendMode().colourArg2, ColourValue(0, 0, 1));
}

TEST(MaterialTests, AlphaOpExManualArgsSerializer)
{
    Root root("");
    auto mat = std::make_shared<Material>(nullptr, "Mat", 0, RGN_DEFAULT);
    auto tus = mat->createTechnique()->createPass()->createTextureUnitState();
    tus->setAlphaOperation(LBX_BLEND_MANUAL, LBS_MANUAL, LBS_MANUAL, 0.25, 0.75, 0.5);

    MaterialSerializer ser;
    ser.queueForExport(mat);
    auto str = ser.getQueuedAsString();

    DataStreamPtr stream = std::make_shared<MemoryDataStream>("memory.material", &str[0], str.size());
    MaterialManager::getSingleton().parseScript(stream, RGN_DEFAULT);

    auto mode = MaterialManager::getSingleton().getByName("Mat")->getTechnique(0)->getPass(0)->getTextureUnitState(0)->getAlphaBlendMode();
    EXPECT_EQ(mode.factor, 0.5);
    EXPECT_EQ(mode.alphaArg1, 0.25);
    EXPECT_EQ(mode.alphaArg2, 0.75);
}

TEST(MaterialTests, PassBlendOpColourWriteLineWidthSerializer)
{
    Root root("");
    auto mat = std::make_shared<Material>(nullptr, "Mat", 0, RGN_DEFAULT);
    auto pass = mat->createTechnique()->createPass();
    pass->setSeparateSceneBlendingOperation(SBO_MAX, SBO_REVERSE_SUBTRACT);
    pass->setColourWriteEnabled(true, false, true, false);
    pass->setLineWidth(3);

    MaterialSerializer ser;
    ser.queueForExport(mat);
    auto str = ser.getQueuedAsString();

    DataStreamPtr stream = std::make_shared<MemoryDataStream>("memory.material", &str[0], str.size());
    MaterialManager::getSingleton().parseScript(stream, RGN_DEFAULT);

    auto pass2 = MaterialManager::getSingleton().getByName("Mat")->getTechnique(0)->getPass(0);
    EXPECT_EQ(pass2->getSceneBlendingOperation(), SBO_MAX);
    EXPECT_EQ(pass2->getSceneBlendingOperationAlpha(), SBO_REVERSE_SUBTRACT);
    bool r, g, b, a;
    pass2->getColourWriteEnabled(r, g, b, a);
    EXPECT_TRUE(r);
    EXPECT_FALSE(g);
    EXPECT_TRUE(b);
    EXPECT_FALSE(a);
    EXPECT_EQ(pass2->getLineWidth(), 3);
}

TEST(MaterialTests, SeparateSceneBlendSerializer)
{
    Root root("");
    auto mat = std::make_shared<Material>(nullptr, "Mat", 0, RGN_DEFAULT);
    auto pass = mat->createTechnique()->createPass();
    pass->setSeparateSceneBlending(SBF_SOURCE_ALPHA, SBF_ONE_MINUS_SOURCE_ALPHA, SBF_ONE, SBF_ONE_MINUS_SOURCE_ALPHA);

    MaterialSerializer ser;
    ser.queueForExport(mat);
    auto str = ser.getQueuedAsString();

    DataStreamPtr stream = std::make_shared<MemoryDataStream>("memory.material", &str[0], str.size());
    MaterialManager::getSingleton().parseScript(stream, RGN_DEFAULT);

    auto pass2 = MaterialManager::getSingleton().getByName("Mat")->getTechnique(0)->getPass(0);
    EXPECT_EQ(pass2->getSourceBlendFactor(), SBF_SOURCE_ALPHA);
    EXPECT_EQ(pass2->getDestBlendFactor(), SBF_ONE_MINUS_SOURCE_ALPHA);
    EXPECT_EQ(pass2->getSourceBlendFactorAlpha(), SBF_ONE);
    EXPECT_EQ(pass2->getDestBlendFactorAlpha(), SBF_ONE_MINUS_SOURCE_ALPHA);
}

TEST(MaterialTests, TextureUnitGammaCompareUnorderedAccessSerializer)
{
    Root root("");
    DefaultTextureManager texMgr;
    auto mat = std::make_shared<Material>(nullptr, "Mat", 0, RGN_DEFAULT);
    auto tus = mat->createTechnique()->createPass()->createTextureUnitState("tex.png");
    tus->setHardwareGammaEnabled(true);
    tus->setTextureCompareEnabled(true);
    tus->setTextureCompareFunction(CMPF_GREATER);
    tus->setUnorderedAccessMipLevel(1);

    MaterialSerializer ser;
    ser.queueForExport(mat);
    auto str = ser.getQueuedAsString();

    DataStreamPtr stream = std::make_shared<MemoryDataStream>("memory.material", &str[0], str.size());
    MaterialManager::getSingleton().parseScript(stream, RGN_DEFAULT);

    auto tus2 = MaterialManager::getSingleton().getByName("Mat")->getTechnique(0)->getPass(0)->getTextureUnitState(0);
    EXPECT_TRUE(tus2->isHardwareGammaEnabled());
    EXPECT_TRUE(tus2->getTextureCompareEnabled());
    EXPECT_EQ(tus2->getTextureCompareFunction(), CMPF_GREATER);
    EXPECT_EQ(tus2->getUnorderedAccessMipLevel(), 1);
}

TEST(MaterialTests, DestroyedAfterRoot)
{
    MaterialPtr material;
    {
        Root root("");
        material = MaterialManager::getSingleton().create("Material", RGN_DEFAULT, true);
        material->load();
    }
    material.reset();
}

TEST(MaterialTests, RemovePassResetsIlluminationPasses)
{
    Root root("");
    auto mat = MaterialManager::getSingleton().create("RemovePass", RGN_DEFAULT);
    auto tech = mat->createTechnique();
    tech->createPass()->setLightingEnabled(false);
    auto pass = tech->createPass();
    pass->setLightingEnabled(false);
    mat->load();
    ASSERT_EQ(tech->getIlluminationPasses().size(), 2u);

    tech->removePass(1);
    ASSERT_EQ(tech->getIlluminationPasses().size(), 1u);
    EXPECT_NE(tech->getIlluminationPasses()[0]->originalPass, pass);
}

TEST(MaterialTests, BestTechniqueKeepsMaterialLoaded)
{
    Root root("");
    struct Resolver : MaterialManager::Listener
    {
        Technique* handleSchemeNotFound(unsigned short, const String& schemeName, Material* mat,
                                        unsigned short, const Renderable*) override
        {
            auto tech = mat->createTechnique(); // unloads mat
            tech->setSchemeName(schemeName);
            return tech;
        }
    } resolver;
    MaterialManager::getSingleton().addListener(&resolver);
    MaterialManager::getSingleton().setActiveScheme("MyScheme");

    auto mat = MaterialManager::getSingleton().create("Caster", RGN_DEFAULT);
    mat->createTechnique();
    mat->load();
    EXPECT_TRUE(mat->getBestTechnique());
    EXPECT_TRUE(mat->isLoaded());

    MaterialManager::getSingleton().removeListener(&resolver);
}

TEST(MaterialTests, CloneHasOwnSampler)
{
    Root root("");
    DefaultTextureManager texMgr;
    auto mat = MaterialManager::getSingleton().create("Original", RGN_DEFAULT);
    auto tus = mat->createTechnique()->createPass()->createTextureUnitState("tex.png");
    tus->setTextureAddressingMode(TAM_CLAMP);
    tus->setTextureAnisotropy(4);

    auto clone = mat->clone("Clone");
    auto tus2 = clone->getTechnique(0)->getPass(0)->getTextureUnitState(0);
    tus2->setTextureAddressingMode(TAM_MIRROR);

    EXPECT_EQ(tus->getTextureAddressingMode().u, TAM_CLAMP);
    EXPECT_EQ(tus2->getTextureAddressingMode().u, TAM_MIRROR);
    EXPECT_EQ(tus2->getTextureAnisotropy(), 4u);

    auto tus3 = clone->clone("Clone2")->getTechnique(0)->getPass(0)->getTextureUnitState(0);
    tus3->setTextureAddressingMode(TAM_BORDER);
    EXPECT_EQ(tus2->getTextureAddressingMode().u, TAM_MIRROR);
}

TEST(MaterialTests, ClonePreservesSamplerSharing)
{
    Root root("");
    DefaultTextureManager texMgr;
    auto mat = MaterialManager::getSingleton().create("Original", RGN_DEFAULT);
    auto pass = mat->createTechnique()->createPass();
    auto local = pass->createTextureUnitState("local.png");
    local->setTextureAddressingMode(TAM_CLAMP);
    auto shared = texMgr.createSampler("Shared");
    pass->createTextureUnitState("shared.png")->setSampler(shared);
    pass->createTextureUnitState("default.png");

    *mat->createTechnique() = *mat->getTechnique(0);
    EXPECT_EQ(mat->getTechnique(1)->getPass(0)->getTextureUnitState(0)->getSampler(), local->getSampler());

    auto clone = mat->clone("Clone");
    auto pass0 = clone->getTechnique(0)->getPass(0);
    auto pass1 = clone->getTechnique(1)->getPass(0);
    EXPECT_NE(pass0->getTextureUnitState(0)->getSampler(), local->getSampler());
    EXPECT_EQ(pass0->getTextureUnitState(0)->getSampler(), pass1->getTextureUnitState(0)->getSampler());
    EXPECT_EQ(pass0->getTextureUnitState(1)->getSampler(), shared);
    EXPECT_EQ(pass1->getTextureUnitState(1)->getSampler(), shared);
    EXPECT_TRUE(pass0->getTextureUnitState(2)->isDefaultFiltering());
}
