/*
-----------------------------------------------------------------------------
This source file is part of OGRE
    (Object-oriented Graphics Rendering Engine)
For the latest info, see http://www.ogre3d.org/

Copyright (c) 2000-present Torus Knot Software Ltd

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
#include "OgreVulkanProgram.h"

#include "OgreLogManager.h"
#include "OgreProfiler.h"
#include "OgreVulkanDevice.h"
#include "OgreVulkanMappings.h"

#include "OgreStringConverter.h"
#include "OgreVulkanUtils.h"

#include "OgreRenderSystemCapabilities.h"
#include "OgreRoot.h"

#define OgreProfileExhaustive OgreProfile

namespace Ogre
{
    /// Reads the inputs with a Location decoration of a vertex shader from its SPIR-V
    static void parseVertexInputs(const uint32* code, size_t numWords, std::vector<VulkanProgram::VertexInput>& inputs)
    {
        enum
        {
            OP_TYPE_INT = 21,
            OP_TYPE_FLOAT = 22,
            OP_TYPE_VECTOR = 23,
            OP_TYPE_MATRIX = 24,
            OP_TYPE_POINTER = 32,
            OP_VARIABLE = 59,
            OP_DECORATE = 71,
            DECORATION_LOCATION = 30,
            STORAGE_CLASS_INPUT = 1
        };
        struct TypeInfo
        {
            char baseType;
            uint32 numLocations;
        };
        std::map<uint32, uint32> locations;       // id -> location
        std::map<uint32, uint32> pointeeTypes;    // pointer type id -> pointee type id
        std::map<uint32, TypeInfo> types;         // type id -> info
        std::vector<std::pair<uint32, uint32>> variables; // (id, pointer type id) of the inputs

        for (size_t i = 5; i < numWords;) // skip the header
        {
            const uint32* w = code + i;
            const uint32 opcode = w[0] & 0xFFFF, wordCount = w[0] >> 16;
            if (wordCount == 0 || i + wordCount > numWords)
                break;
            switch (opcode)
            {
            case OP_DECORATE:
                if (wordCount >= 4 && w[2] == DECORATION_LOCATION)
                    locations[w[1]] = w[3];
                break;
            case OP_TYPE_INT:
                types[w[1]] = {w[3] ? 'i' : 'u', 1};
                break;
            case OP_TYPE_FLOAT:
                types[w[1]] = {w[2] == 64 ? 'd' : 'f', 1};
                break;
            case OP_TYPE_VECTOR:
                types[w[1]] = {types[w[2]].baseType, 1};
                break;
            case OP_TYPE_MATRIX:
                types[w[1]] = {types[w[2]].baseType, w[3]};
                break;
            case OP_TYPE_POINTER:
                if (w[2] == STORAGE_CLASS_INPUT)
                    pointeeTypes[w[1]] = w[3];
                break;
            case OP_VARIABLE:
                if (w[3] == STORAGE_CLASS_INPUT)
                    variables.push_back({w[2], w[1]});
                break;
            }
            i += wordCount;
        }

        for (const auto& var : variables)
        {
            auto location = locations.find(var.first); // built-ins have no location
            auto pointee = pointeeTypes.find(var.second);
            if (location == locations.end() || pointee == pointeeTypes.end())
                continue;
            auto type = types.find(pointee->second);
            if (type == types.end())
                continue;
            inputs.push_back({location->second, type->second.numLocations, type->second.baseType});
        }
    }
    //-----------------------------------------------------------------------
    VulkanProgram::VulkanProgram( ResourceManager *creator, const String &name, ResourceHandle handle,
                                  const String &group, bool isManual, ManualResourceLoader *loader,
                                  VulkanDevice *device ) :
        GpuProgram( creator, name, handle, group, isManual, loader ),
        mDevice( device ),
        mShaderModule( VK_NULL_HANDLE )
    {
        if( createParamDictionary( "VulkanProgram" ) )
        {
            setupBaseParamDictionary();
        }

        mDrawIdLocation = /*( mShaderSyntax == GLSL ) */ true ? 15 : 0;
    }
    //---------------------------------------------------------------------------
    VulkanProgram::~VulkanProgram()
    {
        // Have to call this here reather than in Resource destructor
        // since calling virtual methods in base destructors causes crash
        unload();
    }
    //-----------------------------------------------------------------------
    void VulkanProgram::loadFromSource()
    {
        mCompileError = false;

        VkShaderModuleCreateInfo moduleCi = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        moduleCi.codeSize = mSource.size();
        moduleCi.pCode = (const uint32*)mSource.data();
        OGRE_VK_CHECK(vkCreateShaderModule(mDevice->mDevice, &moduleCi, 0, &mShaderModule));

        mVertexInputs.clear();
        if (mType == GPT_VERTEX_PROGRAM)
            parseVertexInputs(moduleCi.pCode, moduleCi.codeSize / 4, mVertexInputs);

        setObjectName(mDevice->mDevice, (uint64_t)mShaderModule, VK_DEBUG_REPORT_OBJECT_TYPE_SHADER_MODULE_EXT,
                      mName.c_str());
    }
    //---------------------------------------------------------------------------
    void VulkanProgram::unloadImpl()
    {
        vkDestroyShaderModule( mDevice->mDevice, mShaderModule, 0 );
        mShaderModule = VK_NULL_HANDLE;
    }
    //-----------------------------------------------------------------------
    static VkShaderStageFlagBits get( GpuProgramType programType )
    {
        switch( programType )
        {
        // clang-format off
        case GPT_VERTEX_PROGRAM:    return VK_SHADER_STAGE_VERTEX_BIT;
        case GPT_FRAGMENT_PROGRAM:  return VK_SHADER_STAGE_FRAGMENT_BIT;
        case GPT_GEOMETRY_PROGRAM:  return VK_SHADER_STAGE_GEOMETRY_BIT;
        case GPT_HULL_PROGRAM:      return VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT;
        case GPT_DOMAIN_PROGRAM:    return VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT;
        case GPT_COMPUTE_PROGRAM:   return VK_SHADER_STAGE_COMPUTE_BIT;
        case GPT_MESH_PROGRAM:      return VK_SHADER_STAGE_MESH_BIT_NV;
        case GPT_TASK_PROGRAM:      return VK_SHADER_STAGE_TASK_BIT_NV;
            // clang-format on
        }
        return VK_SHADER_STAGE_FRAGMENT_BIT;
    }
    VkPipelineShaderStageCreateInfo VulkanProgram::getPipelineShaderStageCi() const
    {
        VkPipelineShaderStageCreateInfo ret = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
        ret.stage = get( mType );
        ret.module = mShaderModule;
        ret.pName = "main";
        return ret;
    }
    //-----------------------------------------------------------------------
    const String &VulkanProgram::getLanguage( void ) const
    {
        static const String language = "spirv";
        return language;
    }
    //-----------------------------------------------------------------------
    GpuProgramParametersSharedPtr VulkanProgram::createParameters( void )
    {
        GpuProgramParametersSharedPtr params = GpuProgram::createParameters();
        params->setTransposeMatrices( true );
        return params;
    }
    //-----------------------------------------------------------------------
    VulkanProgramFactory::VulkanProgramFactory( VulkanDevice *device ) :
        mDevice( device )
    {
    }
    //-----------------------------------------------------------------------
    VulkanProgramFactory::~VulkanProgramFactory( void )
    {
    }
    //-----------------------------------------------------------------------
    const String& VulkanProgramFactory::getLanguage(void) const
    {
        static String language = "spirv";
        return language;
    }
    //-----------------------------------------------------------------------
    GpuProgram *VulkanProgramFactory::create( ResourceManager *creator, const String &name,
                                                       ResourceHandle handle, const String &group,
                                                       bool isManual, ManualResourceLoader *loader )
    {
        return OGRE_NEW VulkanProgram(creator, name, handle, group, isManual, loader, mDevice);
    }
}  // namespace Ogre
