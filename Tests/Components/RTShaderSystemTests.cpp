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
#include "Ogre.h"
#include "RootWithoutRenderSystemFixture.h"
#include "OgreShaderGenerator.h"
#include "OgreShaderProgramManager.h"
#include "OgreShaderFunctionAtom.h"
#include "OgreMaterialSerializer.h"

using namespace Ogre;

struct RTShaderSystem : public RootWithoutRenderSystemFixture
{
    void SetUp() override
    {
        RootWithoutRenderSystemFixture::SetUp();

        RTShader::ShaderGenerator::initialize();
        RTShader::ShaderGenerator::getSingleton().setTargetLanguage("glsl");
    }
    void TearDown() override
    {
        RTShader::ShaderGenerator::destroy();
        RootWithoutRenderSystemFixture::TearDown();
    }
};

TEST_F(RTShaderSystem, createShaderBasedTechnique)
{
    auto& shaderGen = RTShader::ShaderGenerator::getSingleton();
    auto mat = MaterialManager::getSingleton().create("TestMat", RGN_DEFAULT);

    EXPECT_TRUE(shaderGen.createShaderBasedTechnique(mat->getTechniques()[0], "MyScheme"));
    shaderGen.getRenderState("MyScheme")->setLightCountAutoUpdate(false);

    EXPECT_EQ(mat->getTechniques().size(), size_t(1));
    shaderGen.validateMaterial("MyScheme", *mat);
    EXPECT_EQ(mat->getTechniques().size(), size_t(2));

    auto newTech = mat->getTechniques()[1];

    EXPECT_EQ(newTech->getSchemeName(), "MyScheme");
    EXPECT_TRUE(newTech->getPasses()[0]->hasGpuProgram(GPT_VERTEX_PROGRAM));
    EXPECT_TRUE(newTech->getPasses()[0]->hasGpuProgram(GPT_FRAGMENT_PROGRAM));

    EXPECT_TRUE(shaderGen.removeShaderBasedTechnique(mat->getTechniques()[0], "MyScheme"));
}

TEST_F(RTShaderSystem, FogModeSharedBetweenSceneManagers)
{
    auto& shaderGen = RTShader::ShaderGenerator::getSingleton();
    auto fogged = mRoot->createSceneManager();
    auto plain = mRoot->createSceneManager();
    shaderGen.addSceneManager(fogged);
    shaderGen.addSceneManager(plain);

    auto mat = MaterialManager::getSingleton().create("TestMat", RGN_DEFAULT);
    shaderGen.createShaderBasedTechnique(mat->getTechniques()[0], "MyScheme");
    auto renderState = shaderGen.getRenderState("MyScheme");
    renderState->setLightCountAutoUpdate(false);
    auto vsName = [&]() { return mat->getTechniques()[1]->getPasses()[0]->getVertexProgramName(); };

    // no fog: the shaders are built without it
    shaderGen.validateScheme("MyScheme");
    auto noFogVs = vsName();
    EXPECT_EQ(shaderGen.getFogMode("MyScheme"), FOG_NONE);

    // enabling fog builds the fogged shaders
    fogged->setFog(FOG_LINEAR, ColourValue::Black, 0, 10, 20);
    shaderGen.validateScheme("MyScheme");
    auto fogVs = vsName();
    EXPECT_NE(fogVs, noFogVs);
    EXPECT_EQ(shaderGen.getFogMode("MyScheme"), FOG_LINEAR);

    // like the light count, the mode is not dropped again: a scene manager without fog renders
    // the fogged shaders unfogged through the neutral fog_params
    shaderGen._setActiveSceneManager(plain);
    shaderGen.validateScheme("MyScheme");
    EXPECT_EQ(vsName(), fogVs);

    fogged->setFog(FOG_NONE);
    shaderGen._setActiveSceneManager(fogged);
    shaderGen.validateScheme("MyScheme");
    EXPECT_EQ(vsName(), fogVs);
    EXPECT_EQ(shaderGen.getFogMode("MyScheme"), FOG_LINEAR);

    // a different mode still rebuilds
    fogged->setFog(FOG_EXP2, ColourValue::Black, 0.1, 0, 0);
    shaderGen.validateScheme("MyScheme");
    EXPECT_NE(vsName(), fogVs);
    EXPECT_EQ(shaderGen.getFogMode("MyScheme"), FOG_EXP2);

    shaderGen.removeSceneManager(fogged);
    shaderGen.removeSceneManager(plain);
}

TEST_F(RTShaderSystem, FogWithoutManagedScheme)
{
    using namespace RTShader;
    auto& shaderGen = ShaderGenerator::getSingleton();
    auto mat = MaterialManager::getSingleton().create("TestMat", RGN_DEFAULT);
    auto pass = mat->getTechnique(0)->getPass(0);
    EXPECT_EQ(shaderGen.getFogMode(MSN_DEFAULT), FOG_NONE);

    auto scene = mRoot->createSceneManager();
    shaderGen.addSceneManager(scene);
    scene->setFog(FOG_LINEAR, ColourValue::Black, 0, 10, 20);
    EXPECT_EQ(shaderGen.getFogMode(MSN_DEFAULT), FOG_LINEAR);
    EXPECT_EQ(shaderGen.getFogMode(MSN_SHADERGEN), FOG_NONE);

    // Terrain links the fog stage directly into a pass on the default material scheme.
    TargetRenderState target;
    target.link({SRS_FOG}, pass, pass);
    EXPECT_NE(target.getSubRenderState(SRS_FOG), nullptr);

    pass->setFog(true, FOG_NONE);
    target.link({SRS_FOG}, pass, pass);
    EXPECT_EQ(target.getSubRenderState(SRS_FOG), nullptr);
    shaderGen.removeSceneManager(scene);
}

TEST_F(RTShaderSystem, MaterialSerializer)
{
    auto& shaderGen = RTShader::ShaderGenerator::getSingleton();
    auto mat = MaterialManager::getSingleton().create("TestMat", RGN_DEFAULT);

    shaderGen.createShaderBasedTechnique(mat->getTechniques()[0], "MyScheme");
    shaderGen.getRenderState("MyScheme")->setLightCountAutoUpdate(false);

    auto rstate = shaderGen.getRenderState("MyScheme", *mat);
    rstate->addTemplateSubRenderState(shaderGen.createSubRenderState("FFP_Colour"));

    shaderGen.validateMaterial("MyScheme", *mat);

    MaterialSerializer ser;
    ser.addListener(shaderGen.getMaterialSerializerListener());
    ser.queueForExport(mat);
    EXPECT_TRUE(ser.getQueuedAsString().find("colour_stage") != String::npos);
}

TEST_F(RTShaderSystem, TargetRenderState)
{
    auto mat = MaterialManager::getSingleton().create("TestMat", RGN_DEFAULT);
    auto pass = mat->getTechniques()[0]->getPasses()[0];

    using namespace RTShader;
    TargetRenderState targetRenderState;
    targetRenderState.link({"FFP_Transform", "FFP_Colour"}, pass, pass);
    targetRenderState.acquirePrograms(pass);

    EXPECT_TRUE(pass->hasGpuProgram(GPT_VERTEX_PROGRAM));
    EXPECT_TRUE(pass->hasGpuProgram(GPT_FRAGMENT_PROGRAM));
}

TEST_F(RTShaderSystem, SubRenderStateInstances)
{
    using namespace RTShader;
    auto& shaderGen = ShaderGenerator::getSingleton();
    auto mat = MaterialManager::getSingleton().create("TestMat", RGN_DEFAULT);

    shaderGen.createShaderBasedTechnique(mat->getTechniques()[0], "MyScheme");
    auto renderState = shaderGen.getRenderState("MyScheme");
    renderState->setLightCountAutoUpdate(false);

    auto templateSRS = shaderGen.createSubRenderState(SRS_TRANSFORM);
    renderState->addTemplateSubRenderState(templateSRS);

    shaderGen.validateMaterial("MyScheme", *mat);

    // the instance used by the generated pass must be reachable from the template
    const auto& instances = templateSRS->getAccessor()->getSubRenderStateInstanceSet();
    ASSERT_EQ(instances.size(), size_t(1));
    EXPECT_EQ((*instances.begin())->getType(), SRS_TRANSFORM);

    shaderGen.removeShaderBasedTechnique(mat->getTechniques()[0], "MyScheme");
}

TEST_F(RTShaderSystem, ClusteredLightCulling)
{
    auto mat = MaterialManager::getSingleton().create("TestMat", RGN_DEFAULT);
    auto pass = mat->getTechniques()[0]->getPasses()[0];
    pass->setLightingEnabled(true);

    using namespace RTShader;
    RenderState renderState;
    renderState.addTemplateSubRenderStates({SRS_COOK_TORRANCE_LIGHTING, SRS_CLUSTERED_LIGHT_CULLING});

    TargetRenderState targetRenderState;
    targetRenderState.setLightCount(4);
    targetRenderState.link(renderState, pass, pass);

    // the pass is not SO_PHONG, the lighting model is taken from the linked render state
    EXPECT_TRUE(targetRenderState.getSubRenderState(SRS_CLUSTERED_LIGHT_CULLING));

    // without a lighting SRS nothing consumes the froxel light list
    RenderState noLightingState;
    noLightingState.addTemplateSubRenderState(
        ShaderGenerator::getSingleton().createSubRenderState(SRS_CLUSTERED_LIGHT_CULLING));

    TargetRenderState noLighting;
    noLighting.setLightCount(4);
    noLighting.link(noLightingState, pass, pass);

    EXPECT_FALSE(noLighting.getSubRenderState(SRS_CLUSTERED_LIGHT_CULLING));
}

TEST_F(RTShaderSystem, FunctionInvocationOrder)
{
    using namespace RTShader;

    FunctionInvocation a("name", 0);
    FunctionInvocation b("name", 0);
    FunctionInvocation c("name", 0);

    a.pushOperand(ParameterFactory::createConstParam(Vector3()), Operand::OPS_IN);
    b.pushOperand(ParameterFactory::createConstParam(Vector3()), Operand::OPS_IN, Operand::OPM_XY);
    c.pushOperand(ParameterFactory::createConstParam(Vector3()), Operand::OPS_IN, Operand::OPM_XYZ);

    EXPECT_FALSE(b == a);
    EXPECT_TRUE(b < a);

    EXPECT_TRUE(c == a);
    EXPECT_FALSE(c < a);
}

TEST_F(RTShaderSystem, NormalMapTextureUnitParameters)
{
    struct ErrorCounter : ScriptCompilerListener
    {
        int count = 0;
        void handleError(ScriptCompiler*, uint32, const String&, int, const String&) override { count++; }
    } errors;
    ScriptCompilerManager::getSingleton().setListener(&errors);

    String script = "material NormalMapTest { technique { pass { texture_unit { rtshader_system {"
                    " normal_map parallax_occlusion height_scale 0.1 } } } } }";
    DataStreamPtr stream = std::make_shared<MemoryDataStream>("memory.material", &script[0], script.size());
    MaterialManager::getSingleton().parseScript(stream, RGN_DEFAULT);

    ScriptCompilerManager::getSingleton().setListener(NULL);
    EXPECT_EQ(errors.count, 0);
}

TEST_F(RTShaderSystem, PerPixelLightingFlagsSerializer)
{
    auto& shaderGen = RTShader::ShaderGenerator::getSingleton();
    auto srs = shaderGen.createSubRenderState("SGX_PerPixelLighting");
    srs->setParameter("two_sided", String("true"));
    srs->setParameter("normalised", String("true"));

    MaterialSerializer ser;
    shaderGen.getSubRenderStateFactory("SGX_PerPixelLighting")->writeInstance(&ser, srs, (Pass*)NULL, (Pass*)NULL);
    EXPECT_NE(ser.getQueuedAsString().find("lighting_stage per_pixel two_sided normalised"), String::npos);

    shaderGen.destroySubRenderState(srs);
}

TEST_F(RTShaderSystem, GBufferTargetsSerializer)
{
    auto& shaderGen = RTShader::ShaderGenerator::getSingleton();
    auto srs = shaderGen.createSubRenderState("GBuffer");
    srs->setParameter("target_buffers", StringVector{"normal_viewdepth", "viewpos"});

    MaterialSerializer ser;
    shaderGen.getSubRenderStateFactory("GBuffer")->writeInstance(&ser, srs, (Pass*)NULL, (Pass*)NULL);
    EXPECT_NE(ser.getQueuedAsString().find("lighting_stage gbuffer normal_viewdepth viewpos"), String::npos);

    shaderGen.destroySubRenderState(srs);
}
