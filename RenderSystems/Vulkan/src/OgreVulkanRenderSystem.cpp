/*
-----------------------------------------------------------------------------
This source file is part of OGRE
(Object-oriented Graphics Rendering Engine)
For the latest info, see http://www.ogre3d.org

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

#include "OgreVulkanRenderSystem.h"

#include <numeric>

#include "OgreGpuProgramManager.h"
#include "OgreViewport.h"

#include "OgreVulkanRenderPassDescriptor.h"
#include "OgreVulkanDevice.h"
#include "OgreVulkanMappings.h"
#include "OgreVulkanProgram.h"
#include "OgreVulkanRenderPassDescriptor.h"
#include "OgreVulkanTextureGpuManager.h"
#include "OgreVulkanUtils.h"
#include "OgreVulkanWindow.h"
#include "OgreVulkanHardwareBuffer.h"
#include "OgreVulkanHardwareBufferManager.h"
#include "OgreVulkanTextureGpu.h"
#include "OgreVulkanDescriptorPool.h"

#include "OgreDepthBuffer.h"
#include "OgreRoot.h"

#include "OgreVulkanWindow.h"
#include "OgrePixelFormat.h"

#define VULKAN_MAX_TEXTURE_UNITS 16

// compute descriptor set layout, must match OgreUnifiedCompute.h
#define VULKAN_COMPUTE_IMAGE_BINDING 1
#define VULKAN_MAX_STORAGE_IMAGES 8
#define VULKAN_COMPUTE_TEXTURE_BINDING 9
#define VULKAN_COMPUTE_BUFFER_BINDING 25
#define VULKAN_MAX_STORAGE_BUFFERS 8

namespace Ogre
{
    static const uint32 VERTEX_ATTRIBUTE_INDEX[VES_COUNT] =
    {
        0,  // VES_POSITION - 1
        1,  // VES_BLEND_WEIGHTS - 1
        7,  // VES_BLEND_INDICES - 1
        2,  // VES_NORMAL - 1
        3,  // VES_DIFFUSE - 1
        4,  // VES_SPECULAR - 1
        8,  // VES_TEXTURE_COORDINATES - 1
        //There are up to 8 VES_TEXTURE_COORDINATES. Occupy range [8; 16)
        //Range [14; 16) overlaps with VES_TANGENT & VES_BINORMAL
        //(slot 16 is where const buffers start)
        15,// VES_BINORMAL - 1
        14,  // VES_TANGENT - 1
    };

    static VKAPI_ATTR VkBool32 dbgFunc( VkFlags msgFlags, VkDebugReportObjectTypeEXT objType,
                                            uint64_t srcObject, size_t location, int32_t msgCode,
                                            const char *pLayerPrefix, const char *pMsg, void *pUserData )
    {
        const char* messageType = "INFORMATION";

        if (msgFlags & VK_DEBUG_REPORT_WARNING_BIT_EXT)
            messageType = "WARNING";
        else if (msgFlags & VK_DEBUG_REPORT_PERFORMANCE_WARNING_BIT_EXT)
            messageType = "PERFORMANCE WARNING";
        else if (msgFlags & VK_DEBUG_REPORT_ERROR_BIT_EXT)
            messageType = "ERROR";
        else if (msgFlags & VK_DEBUG_REPORT_DEBUG_BIT_EXT)
            messageType = "DEBUG";

        LogManager::getSingleton().logMessage(
            StringUtil::format("%s: [%s] Code %d : %s", messageType, pLayerPrefix, msgCode, pMsg));

        /*
         * false indicates that layer should not bail-out of an
         * API call that had validation failures. This may mean that the
         * app dies inside the driver due to invalid parameter(s).
         * That's what would happen without validation layers, so we'll
         * keep that behavior here.
         */
        return false;
    }

    //-------------------------------------------------------------------------
    VulkanRenderSystem::VulkanRenderSystem() :
        RenderSystem(),
        mInitialized( false ),
        mHardwareBufferManager( 0 ),
        mIndirectBuffer( 0 ),
        mSPIRVProgramFactory( 0 ),
        mVkInstance( 0 ),
        mActiveDevice( 0 ),
        mDevice( 0 ),
        mCurrentRenderPassDescriptor( 0 ),
        mActiveRenderPassDescriptor( 0 ),
        mHasValidationLayers( false ),
        CreateDebugReportCallback( 0 ),
        DestroyDebugReportCallback( 0 ),
        mDebugReportCallback( 0 ),
        pipelineCi{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO},
        pipelineLayoutCi{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO},
        vertexFormatCi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO},
        inputAssemblyCi{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO},
        mssCi{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO},
        rasterState{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO},
        blendStateCi{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO},
        mUBOInfo{},
        mUBODynOffsets{},
        mImageInfos{},
        mStorageImageInfos{},
        mStorageTextures{},
        mStorageBufferInfos{},
        mNumStorageImageBindings( 0 ),
        mNumStorageBufferBindings( 0 ),
        depthStencilStateCi{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO},
        mVkViewport{},
        mScissorRect{},
        viewportStateCi{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO},
        mDepthBias{},
        mStencilParams{}
    {
        mAutoParamsBufferPos = 0;
        resetBoundState();

        pipelineCi.pVertexInputState = &vertexFormatCi;
        pipelineCi.pInputAssemblyState = &inputAssemblyCi;
        pipelineCi.pRasterizationState = &rasterState;
        pipelineCi.pMultisampleState = &mssCi;
        pipelineCi.pDepthStencilState = &depthStencilStateCi;
        pipelineCi.pColorBlendState = &blendStateCi;
        pipelineCi.pViewportState = &viewportStateCi;
        pipelineCi.pStages = shaderStages.data();
        pipelineCi.stageCount = 2; // vertex+fragment

        inputAssemblyCi.primitiveRestartEnable = false;

        mssCi.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        rasterState.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rasterState.lineWidth = 1.0f;

        blendStateCi.attachmentCount = 1;
        blendStateCi.pAttachments = blendStates.data();

        depthStencilStateCi.minDepthBounds = 0.0f;
        depthStencilStateCi.maxDepthBounds = 1.0f;
        mVkViewport.minDepth = 0.0f;
        mVkViewport.maxDepth = 1.0f;

        viewportStateCi.pViewports = &mVkViewport;
        viewportStateCi.viewportCount = 1u;
        viewportStateCi.scissorCount = 1u;

        // silence validation layer, when unused
        mUBOInfo[0].range = 1;
        mUBOInfo[1].range = 1;

        initGraphicsDescriptorSetProfile();

        if(volkInitialize() != VK_SUCCESS)
        {
            LogManager::getSingleton().logWarning("Vulkan unavailable - loader not found");
            return;
        }

        try {
            initializeVkInstance();
        } catch(const std::exception& e) {
            LogManager::getSingleton().logWarning(e.what());
            return;
        }
        enumerateDevices();
        initConfigOptions();
    }
    void VulkanRenderSystem::enumerateDevices()
    {
        mDevices.clear();

        VkInstance instance = getVkInstance();

        uint32 numDevices = 0u;
        OGRE_VK_CHECK(vkEnumeratePhysicalDevices(instance, &numDevices, NULL));

        if( numDevices == 0u )
        {
            LogManager::getSingleton().logError( "[Vulkan] No Vulkan devices found." );
            return;
        }

        FastArray<VkPhysicalDevice> pd(numDevices);
        OGRE_VK_CHECK(vkEnumeratePhysicalDevices(instance, &numDevices, pd.data()));

        LogManager::getSingleton().logMessage( "[Vulkan] Found devices:" );

        mDevices.reserve( numDevices );
        for( uint32 i = 0u; i < numDevices; ++i )
        {
            VkPhysicalDeviceProperties deviceProps;
            vkGetPhysicalDeviceProperties( pd[i], &deviceProps );

            mDevices.push_back( deviceProps.deviceName );

            LogManager::getSingleton().stream() << " #" << i << " " << deviceProps.deviceName;
        }
    }
    uint32 VulkanRenderSystem::getSelectedDeviceIdx() const
    {
        uint32 deviceIdx = 0u;
        auto itDevice = std::find(mDevices.begin(), mDevices.end(), mOptions.at("Device").currentValue);
        if( itDevice != mDevices.end() )
            deviceIdx = itDevice - mDevices.begin();

        return deviceIdx;
    }
    //-------------------------------------------------------------------------
    VulkanRenderSystem::~VulkanRenderSystem()
    {
        shutdown();

        if( mDebugReportCallback )
        {
            DestroyDebugReportCallback( mVkInstance, mDebugReportCallback, 0 );
            mDebugReportCallback = 0;
        }

        if( mVkInstance )
        {
            vkDestroyInstance( mVkInstance, 0 );
            mVkInstance = 0;
        }
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::shutdown( void )
    {
        if( !mDevice )
            return;

        mDevice->stall();

        // destroys the depth buffers and render targets (incl. windows) like
        // the other render systems do - their Vulkan resources (e.g. the
        // VMA-backed window depth texture) must be released while the device
        // and its allocator are still alive
        RenderSystem::shutdown();

        mAutoParamsBuffer.reset();
        mConstantAttribBuffer.reset();

        OGRE_DELETE mHardwareBufferManager;
        mHardwareBufferManager = 0;

        OGRE_DELETE mTextureManager;
        mTextureManager = 0;

        OGRE_DELETE mSPIRVProgramFactory;
        mSPIRVProgramFactory = 0;

        for(auto& profile : mDescriptorSetProfiles)
        {
            vkDestroyPipelineLayout(mDevice->mDevice, profile.pipelineLayout, 0);
            vkDestroyDescriptorSetLayout(mDevice->mDevice, profile.layout, 0);
            profile.clear();
        }

        for(auto it : mRenderPassCache)
        {
            vkDestroyRenderPass(mDevice->mDevice, it.second, 0);
        }

        clearPipelineCache();

        for(auto it : mComputePipelineCache)
        {
            vkDestroyPipeline(mDevice->mDevice, it.second, 0);
        }
        mComputePipelineCache.clear();

        delete mDevice;
        mDevice = 0;
    }
    void VulkanRenderSystem::clearPipelineCache()
    {
        for(auto it : mPipelineCache)
        {
            vkDestroyPipeline(mDevice->mDevice, it.second, 0);
        }

        mPipelineCache.clear();
        // a new pipeline might get the handle of a destroyed one
        mBoundPipeline = VK_NULL_HANDLE;
    }
    //-------------------------------------------------------------------------
    const String &VulkanRenderSystem::getName( void ) const
    {
        static String strName( "Vulkan Rendering Subsystem" );
        return strName;
    }
    void VulkanRenderSystem::initConfigOptions( void )
    {
        RenderSystem::initConfigOptions();

        ConfigOption optFSAA;
        optFSAA.name = "FSAA";
        optFSAA.immutable = false;
        optFSAA.possibleValues.push_back( "1" );
        optFSAA.possibleValues.push_back( "2" );
        optFSAA.possibleValues.push_back( "4" );
        optFSAA.possibleValues.push_back( "8" );
        optFSAA.possibleValues.push_back( "16" );
        optFSAA.currentValue = optFSAA.possibleValues.front();

        ConfigOption optDevices;
        optDevices.name = "Device";

        for(const auto& d : mDevices)
            optDevices.possibleValues.push_back( d);

        optDevices.currentValue = mDevices.front();
        optDevices.immutable = false;

        mOptions[optDevices.name] = optDevices;
        mOptions[optFSAA.name] = optFSAA;

        ConfigOption opt;
        opt.name = "Reversed Z-Buffer";
        opt.possibleValues = {"No", "Yes"};
        opt.currentValue = opt.possibleValues[0];
        opt.immutable = false;

        mOptions[opt.name] = opt;
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::setConfigOption( const String &name, const String &value )
    {
        ConfigOptionMap::iterator it = mOptions.find( name );

        if( it == mOptions.end() )
        {
            OGRE_EXCEPT( Exception::ERR_INVALIDPARAMS, "Option named " + name + " does not exist.",
                         "VulkanSupport::setConfigOption" );
        }

        it->second.currentValue = value;

        if(name == "Reversed Z-Buffer")
            mIsReverseDepthBufferEnabled = StringConverter::parseBool(value);
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::addInstanceDebugCallback( void )
    {
        CreateDebugReportCallback = (PFN_vkCreateDebugReportCallbackEXT)vkGetInstanceProcAddr(
            mVkInstance, "vkCreateDebugReportCallbackEXT" );
        DestroyDebugReportCallback = (PFN_vkDestroyDebugReportCallbackEXT)vkGetInstanceProcAddr(
            mVkInstance, "vkDestroyDebugReportCallbackEXT" );
        if( !CreateDebugReportCallback )
        {
            LogManager::getSingleton().logMessage(
                "[Vulkan] GetProcAddr: Unable to find vkCreateDebugReportCallbackEXT. "
                "Debug reporting won't be available" );
            return;
        }
        if( !DestroyDebugReportCallback )
        {
            LogManager::getSingleton().logMessage(
                "[Vulkan] GetProcAddr: Unable to find vkDestroyDebugReportCallbackEXT. "
                "Debug reporting won't be available" );
            return;
        }
        // DebugReportMessage =
        //    (PFN_vkDebugReportMessageEXT)vkGetInstanceProcAddr( mVkInstance, "vkDebugReportMessageEXT"
        //    );
        // if( !DebugReportMessage )
        //{
        //    LogManager::getSingleton().logMessage(
        //        "[Vulkan] GetProcAddr: Unable to find DebugReportMessage. "
        //        "Debug reporting won't be available" );
        //}

        VkDebugReportCallbackCreateInfoEXT dbgCreateInfo = {VK_STRUCTURE_TYPE_DEBUG_REPORT_CREATE_INFO_EXT};
        PFN_vkDebugReportCallbackEXT callback;
        callback = dbgFunc;
        dbgCreateInfo.pfnCallback = callback;
        dbgCreateInfo.flags = VK_DEBUG_REPORT_ERROR_BIT_EXT | VK_DEBUG_REPORT_WARNING_BIT_EXT |
                              VK_DEBUG_REPORT_PERFORMANCE_WARNING_BIT_EXT;
        OGRE_VK_CHECK(
            CreateDebugReportCallback( mVkInstance, &dbgCreateInfo, 0, &mDebugReportCallback ));
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::initGraphicsDescriptorSetProfile( void )
    {
        // use a single descriptor set for all shaders
        auto& profile = mDescriptorSetProfiles[DSP_GRAPHICS];
        profile.layout = VK_NULL_HANDLE;
        profile.pipelineLayout = VK_NULL_HANDLE;

        profile.bindings.push_back({0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_ALL_GRAPHICS});
        profile.bindings.push_back({1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_ALL_GRAPHICS});
        for(uint32 i = 0; i < VULKAN_MAX_TEXTURE_UNITS; ++i)
            profile.bindings.push_back({2 + i, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_ALL_GRAPHICS});

        // one descriptor will have at most OGRE_MAX_TEXTURE_LAYERS and one UBO per shader type (for now)
        profile.poolSizes.push_back({VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, GPT_COUNT});
        profile.poolSizes.push_back({VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VULKAN_MAX_TEXTURE_UNITS});

        profile.writes.resize(VULKAN_MAX_TEXTURE_UNITS + 2, {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET});
        profile.writes[0].dstBinding = 0;
        profile.writes[0].descriptorCount = 1;
        profile.writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
        profile.writes[0].pBufferInfo = mUBOInfo.data();

        profile.writes[1].dstBinding = 1;
        profile.writes[1].descriptorCount = 1;
        profile.writes[1].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
        profile.writes[1].pBufferInfo = mUBOInfo.data() + 1;

        for(int i = 0; i < VULKAN_MAX_TEXTURE_UNITS; i++)
        {
            profile.writes[i + 2].dstBinding = 2 + i;
            profile.writes[i + 2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            profile.writes[i + 2].pImageInfo = mImageInfos.data() + i;
            profile.writes[i + 2].descriptorCount = 1;
        }
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::initComputeDescriptorSetProfile( void )
    {
        // compute only has one uniform buffer, but uses storage images and buffers
        auto& profile = mDescriptorSetProfiles[DSP_COMPUTE];
        profile.layout = VK_NULL_HANDLE;
        profile.pipelineLayout = VK_NULL_HANDLE;

        const auto& limits = mDevice->mDeviceProperties.limits;
        mNumStorageImageBindings = std::min<uint32>(VULKAN_MAX_STORAGE_IMAGES, limits.maxPerStageDescriptorStorageImages);
        mNumStorageBufferBindings =
            std::min<uint32>(VULKAN_MAX_STORAGE_BUFFERS, limits.maxPerStageDescriptorStorageBuffers);

        auto addBinding = [&](uint32 binding, VkDescriptorType type) {
            profile.bindings.push_back({binding, type, 1, VK_SHADER_STAGE_COMPUTE_BIT});

            VkWriteDescriptorSet write = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstBinding = binding;
            write.descriptorType = type;
            write.descriptorCount = 1;
            profile.writes.push_back(write);
            return &profile.writes.back();
        };

        // the compute parameters use the same slot as the fragment parameters
        addBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC)->pBufferInfo = mUBOInfo.data() + 1;
        for(uint32 i = 0; i < mNumStorageImageBindings; ++i)
            addBinding(VULKAN_COMPUTE_IMAGE_BINDING + i, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE)->pImageInfo =
                mStorageImageInfos.data() + i;
        for(uint32 i = 0; i < VULKAN_MAX_TEXTURE_UNITS; ++i)
            addBinding(VULKAN_COMPUTE_TEXTURE_BINDING + i, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER)->pImageInfo =
                mImageInfos.data() + i;
        for(uint32 i = 0; i < mNumStorageBufferBindings; ++i)
            addBinding(VULKAN_COMPUTE_BUFFER_BINDING + i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER)->pBufferInfo =
                mStorageBufferInfos.data() + i;

        profile.poolSizes.push_back({VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1});
        profile.poolSizes.push_back({VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, mNumStorageImageBindings});
        profile.poolSizes.push_back({VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VULKAN_MAX_TEXTURE_UNITS});
        profile.poolSizes.push_back({VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, mNumStorageBufferBindings});
    }
    //-------------------------------------------------------------------------
    HardwareOcclusionQuery *VulkanRenderSystem::createHardwareOcclusionQuery( void )
    {
        return 0;  // TODO
    }
    //-------------------------------------------------------------------------
    RenderSystemCapabilities *VulkanRenderSystem::createRenderSystemCapabilities( void ) const
    {
        RenderSystemCapabilities *rsc = new RenderSystemCapabilities();
        rsc->setRenderSystemName( getName() );

        // We would like to save the device properties for the device capabilities limits.
        // These limits are needed for buffers' binding alignments.
        VkPhysicalDeviceProperties *vkProperties =
            const_cast<VkPhysicalDeviceProperties *>( &mActiveDevice->mDeviceProperties );
        vkGetPhysicalDeviceProperties( mActiveDevice->mPhysicalDevice, vkProperties );

        VkPhysicalDeviceProperties &properties = mActiveDevice->mDeviceProperties;

        LogManager::getSingleton().logMessage(
            StringUtil::format("[Vulkan] API Version: %d.%d.%d", VK_VERSION_MAJOR(properties.apiVersion),
                               VK_VERSION_MINOR(properties.apiVersion), VK_VERSION_PATCH(properties.apiVersion)));
        LogManager::getSingleton().logMessage(StringUtil::format("[Vulkan] Vendor ID: %#x", properties.vendorID));
        LogManager::getSingleton().logMessage(StringUtil::format("[Vulkan] Device ID: %#x", properties.deviceID));

        rsc->setDeviceName( properties.deviceName );

        switch( properties.vendorID )
        {
        case 0x10DE:
        {
            rsc->setVendor( GPU_NVIDIA );
            // 10 bits = major version (up to r1023)
            // 8 bits = minor version (up to 255)
            // 8 bits = secondary branch version/build version (up to 255)
            // 6 bits = tertiary branch/build version (up to 63)

            DriverVersion driverVersion;
            driverVersion.major = ( properties.driverVersion >> 22u ) & 0x3ff;
            driverVersion.minor = ( properties.driverVersion >> 14u ) & 0x0ff;
            driverVersion.release = ( properties.driverVersion >> 6u ) & 0x0ff;
            driverVersion.build = ( properties.driverVersion ) & 0x003f;
            rsc->setDriverVersion( driverVersion );
        }
        break;
        case 0x1002:
            rsc->setVendor( GPU_AMD );
            break;
        case 0x8086:
            rsc->setVendor( GPU_INTEL );
            break;
        case 0x13B5:
            rsc->setVendor( GPU_ARM );  // Mali
            break;
        case 0x5143:
            rsc->setVendor( GPU_QUALCOMM );
            break;
        case 0x1010:
            rsc->setVendor( GPU_IMAGINATION_TECHNOLOGIES );  // PowerVR
            break;
        }

        if( rsc->getVendor() != GPU_NVIDIA )
        {
            // Generic version routine that matches SaschaWillems's VulkanCapsViewer
            DriverVersion driverVersion;
            driverVersion.major = ( properties.driverVersion >> 22u ) & 0x3ff;
            driverVersion.minor = ( properties.driverVersion >> 12u ) & 0x3ff;
            driverVersion.release = ( properties.driverVersion ) & 0xfff;
            driverVersion.build = 0;
            rsc->setDriverVersion( driverVersion );
        }

        //if( mActiveDevice->mDeviceFeatures.imageCubeArray )
        //    rsc->setCapability( RSC_TEXTURE_CUBE_MAP_ARRAY );

        if( mActiveDevice->mDeviceFeatures.depthClamp )
            rsc->setCapability( RSC_DEPTH_CLAMP );

        {
            VkFormatProperties props;

            vkGetPhysicalDeviceFormatProperties( mDevice->mPhysicalDevice,
                                                 VulkanMappings::get( PF_DXT1 ), &props );
            if( props.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT )
                rsc->setCapability( RSC_TEXTURE_COMPRESSION_DXT );

            vkGetPhysicalDeviceFormatProperties( mDevice->mPhysicalDevice,
                                                 VulkanMappings::get( PF_BC4_UNORM ), &props );
            if( props.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT )
                rsc->setCapability( RSC_TEXTURE_COMPRESSION_BC4_BC5 );

            vkGetPhysicalDeviceFormatProperties( mDevice->mPhysicalDevice,
                                                 VulkanMappings::get( PF_BC6H_UF16 ), &props );
            if( props.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT )
                rsc->setCapability( RSC_TEXTURE_COMPRESSION_BC6H_BC7 );

            // Vulkan doesn't allow supporting ETC1 without ETC2
            vkGetPhysicalDeviceFormatProperties( mDevice->mPhysicalDevice,
                                                 VulkanMappings::get( PF_ETC2_RGB8 ), &props );
            if( props.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT )
            {
                rsc->setCapability( RSC_TEXTURE_COMPRESSION_ETC1 );
                rsc->setCapability( RSC_TEXTURE_COMPRESSION_ETC2 );
            }

            vkGetPhysicalDeviceFormatProperties(
                mDevice->mPhysicalDevice, VulkanMappings::get( PF_ASTC_RGBA_4X4_LDR ), &props );
            if( props.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT )
                rsc->setCapability( RSC_TEXTURE_COMPRESSION_ASTC );
        }

        const VkPhysicalDeviceLimits &deviceLimits = mDevice->mDeviceProperties.limits;
        //rsc->setMaximumResolutions( deviceLimits.maxImageDimension2D, deviceLimits.maxImageDimension3D,
        //                            deviceLimits.maxImageDimensionCube );
        //rsc->setMaxThreadsPerThreadgroupAxis( deviceLimits.maxComputeWorkGroupSize );
        //rsc->setMaxThreadsPerThreadgroup( deviceLimits.maxComputeWorkGroupInvocations );

        if( mActiveDevice->mDeviceFeatures.samplerAnisotropy && deviceLimits.maxSamplerAnisotropy > 1u )
        {
            rsc->setCapability( RSC_ANISOTROPY );
            rsc->setMaxSupportedAnisotropy( deviceLimits.maxSamplerAnisotropy );
        }

        //rsc->setCapability( RSC_STORE_AND_MULTISAMPLE_RESOLVE );
        //rsc->setCapability( RSC_TEXTURE_GATHER );

        rsc->setCapability( RSC_VERTEX_PROGRAM );
        //rsc->setCapability( RSC_UAV );
        //rsc->setCapability( RSC_TYPED_UAV_LOADS );
        //rsc->setCapability( RSC_EXPLICIT_FSAA_RESOLVE );
        rsc->setCapability( RSC_TEXTURE_1D );

        //rsc->setCapability( RSC_HWSTENCIL );
        rsc->setNumTextureUnits( VULKAN_MAX_TEXTURE_UNITS );
        rsc->setCapability( RSC_TEXTURE_COMPRESSION );
        rsc->setCapability( RSC_32BIT_INDEX );
        rsc->setCapability( RSC_TWO_SIDED_STENCIL );
        rsc->setCapability( RSC_STENCIL_WRAP );
        if( mActiveDevice->mDeviceFeatures.shaderClipDistance )
            rsc->setCapability( RSC_USER_CLIP_PLANES );
        rsc->setCapability( RSC_TEXTURE_3D );
        rsc->setCapability( RSC_NON_POWER_OF_2_TEXTURES );
        rsc->setCapability(RSC_VERTEX_TEXTURE_FETCH);
        rsc->setNonPOW2TexturesLimited( false );
        rsc->setCapability( RSC_HWRENDER_TO_TEXTURE );
        rsc->setCapability( RSC_TEXTURE_FLOAT );
        if( mActiveDevice->mDeviceFeatures.largePoints )
        {
            rsc->setCapability( RSC_POINT_SPRITES );
        }
        rsc->setCapability( RSC_TEXTURE_2D_ARRAY );
        rsc->setCapability( RSC_ALPHA_TO_COVERAGE );
        rsc->setCapability( RSC_HW_GAMMA );
        rsc->setCapability( RSC_VERTEX_BUFFER_INSTANCE_DATA );
        rsc->setCapability(RSC_VERTEX_FORMAT_INT_10_10_10_2);
        rsc->setCapability(RSC_VERTEX_FORMAT_16X3);
        rsc->setMaxPointSize( deviceLimits.pointSizeRange[1] );

        //rsc->setMaximumResolutions( 16384, 4096, 16384 );
        auto maxFloatVectors = deviceLimits.maxUniformBufferRange / (4 * sizeof(float));
        rsc->setVertexProgramConstantFloatCount(maxFloatVectors);
        rsc->setGeometryProgramConstantFloatCount(maxFloatVectors);
        rsc->setFragmentProgramConstantFloatCount(maxFloatVectors);
        rsc->setTessellationHullProgramConstantFloatCount(maxFloatVectors);
        rsc->setTessellationDomainProgramConstantFloatCount(maxFloatVectors);
        rsc->setComputeProgramConstantFloatCount(maxFloatVectors);

        rsc->addShaderProfile( "spirv" );

        if( rsc->getVendor() == GPU_QUALCOMM )
        {
#ifdef OGRE_VK_WORKAROUND_ADRENO_D32_FLOAT
            Workarounds::mAdrenoD32FloatBug = false;
            if( !rsc->getDriverVersion().hasMinVersion( 512, 415 ) )
                Workarounds::mAdrenoD32FloatBug = true;
#endif
#ifdef OGRE_VK_WORKAROUND_ADRENO_5XX_6XX_MINCAPS
            Workarounds::mAdreno5xx6xxMinCaps = false;

            const uint32 c_adreno5xx6xxDeviceIds[] = {
                0x5000400,  // 504
                0x5000500,  // 505
                0x5000600,  // 506
                0x5000800,  // 508
                0x5000900,  // 509
                0x5010000,  // 510
                0x5010200,  // 512
                0x5030002,  // 530
                0x5040001,  // 540

                0x6010000,  // 610
                0x6010200,  // 612
                0x6010501,  // 615
                0x6010600,  // 616
                0x6010800,  // 618
                0x6020001,  // 620
                0x6030001,  // 630
                0x6040001,  // 640
                0x6050002,  // 650
            };

            const size_t numDevIds =
                sizeof( c_adreno5xx6xxDeviceIds ) / sizeof( c_adreno5xx6xxDeviceIds[0] );
            for( size_t i = 0u; i < numDevIds; ++i )
            {
                if( properties.deviceID == c_adreno5xx6xxDeviceIds[i] )
                {
                    Workarounds::mAdreno5xx6xxMinCaps = true;
                    break;
                }
            }
#endif
        }

        return rsc;
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::resetAllBindings( void )
    {

    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::initializeVkInstance( void )
    {
        if( mVkInstance )
            return;

        LogManager::getSingleton().logMessage( "[Vulkan] Initializing VkInstance" );

        uint32 numExtensions = 0u;
        OGRE_VK_CHECK(vkEnumerateInstanceExtensionProperties(0, &numExtensions, 0));

        std::vector<VkExtensionProperties> availableExtensions(numExtensions);
        OGRE_VK_CHECK(vkEnumerateInstanceExtensionProperties(0, &numExtensions, availableExtensions.data()));

        bool debugEnabled = USE_VALIDATION_LAYERS;
        //StringConverter::parse(mOptions.at("Debug Layer").currentValue, debugEnabled);

        // Check supported extensions we may want
        std::vector<const char *> reqInstanceExtensions;
        for( size_t i = 0u; i < numExtensions; ++i )
        {
            const String extensionName = availableExtensions[i].extensionName;
            LogManager::getSingleton().logMessage( "Found instance extension: " + extensionName );

            if (extensionName == VulkanWindow::getRequiredExtensionName())
            {
                reqInstanceExtensions.push_back(VulkanWindow::getRequiredExtensionName());
            }

            if (debugEnabled && extensionName == "VK_EXT_debug_report")
                reqInstanceExtensions.push_back("VK_EXT_debug_report");

#ifdef VK_KHR_portability_enumeration
            // portability (non fully conformant) implementations like MoltenVK are
            // only enumerated when VK_KHR_portability_enumeration is enabled
            if (extensionName == VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME)
                reqInstanceExtensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
#endif
        }

        reqInstanceExtensions.push_back("VK_KHR_surface"); // required for window surface

        // Check supported layers we may want
        uint32 numInstanceLayers = 0u;
        OGRE_VK_CHECK(vkEnumerateInstanceLayerProperties(&numInstanceLayers, 0));

        FastArray<VkLayerProperties> instanceLayerProps(numInstanceLayers);
        OGRE_VK_CHECK(vkEnumerateInstanceLayerProperties(&numInstanceLayers, instanceLayerProps.data()));

        FastArray<const char *> instanceLayers;
        for( size_t i = 0u; i < numInstanceLayers; ++i )
        {
            const String layerName = instanceLayerProps[i].layerName;
            LogManager::getSingleton().logMessage( "Found instance layer: " + layerName );
            if( debugEnabled && layerName == "VK_LAYER_KHRONOS_validation" )
            {
                mHasValidationLayers = true;
                instanceLayers.push_back( "VK_LAYER_KHRONOS_validation" );
            }
        }

        if (debugEnabled && !mHasValidationLayers)
        {
            LogManager::getSingleton().logWarning(
                "Debug Layer requested, but VK_LAYER_KHRONOS_validation layer not present");
        }

        mVkInstance = VulkanDevice::createInstance(reqInstanceExtensions, instanceLayers, dbgFunc);
        volkLoadInstanceOnly(mVkInstance);

        if(mHasValidationLayers)
            addInstanceDebugCallback();
    }
    //-------------------------------------------------------------------------
    RenderWindow *VulkanRenderSystem::_createRenderWindow( const String &name, uint32 width, uint32 height,
                                                     bool fullScreen,
                                                     const NameValuePairList *miscParams )
    {
        RenderSystem::_createRenderWindow(name, width, height, fullScreen, miscParams);

        VulkanWindow *win = OGRE_NEW VulkanWindow( name, width, height, fullScreen );
        attachRenderTarget((Ogre::RenderTarget&) *win);

        if( !mInitialized )
        {
            initializeVkInstance();

            mDevice = new VulkanDevice( mVkInstance, getSelectedDeviceIdx(), this );
            mActiveDevice = mDevice;

            mRealCapabilities = createRenderSystemCapabilities();
            mCurrentCapabilities = mRealCapabilities;

            mSPIRVProgramFactory = OGRE_NEW VulkanProgramFactory( mActiveDevice );
            GpuProgramManager::getSingleton().addFactory( mSPIRVProgramFactory );

            mNativeShadingLanguageVersion = 100;

            bool bCanRestrictImageViewUsage = false;

            FastArray<const char *> deviceExtensions;
            {
                uint32 numExtensions = 0;
                vkEnumerateDeviceExtensionProperties( mDevice->mPhysicalDevice, 0, &numExtensions, 0 );

                std::vector<VkExtensionProperties> availableExtensions(numExtensions);
                vkEnumerateDeviceExtensionProperties( mDevice->mPhysicalDevice, 0, &numExtensions,
                                                      availableExtensions.data() );
                for( size_t i = 0u; i < numExtensions; ++i )
                {
                    const String extensionName = availableExtensions[i].extensionName;
                    LogManager::getSingleton().logMessage( "Found device extension: " + extensionName );

                    if( extensionName == VK_KHR_MAINTENANCE2_EXTENSION_NAME )
                    {
                        deviceExtensions.push_back( VK_KHR_MAINTENANCE2_EXTENSION_NAME );
                        bCanRestrictImageViewUsage = true;
                    }
                    else if( extensionName == VK_EXT_SHADER_SUBGROUP_VOTE_EXTENSION_NAME )
                        deviceExtensions.push_back( VK_EXT_SHADER_SUBGROUP_VOTE_EXTENSION_NAME );
                    else if( extensionName == "VK_KHR_portability_subset" )
                        // required by the spec whenever the implementation
                        // advertises it (e.g. MoltenVK)
                        deviceExtensions.push_back( "VK_KHR_portability_subset" );
                    else if( extensionName == VK_EXT_SHADER_VIEWPORT_INDEX_LAYER_EXTENSION_NAME )
                    {
                        deviceExtensions.push_back( VK_EXT_SHADER_VIEWPORT_INDEX_LAYER_EXTENSION_NAME );
                        mRealCapabilities->setCapability( RSC_VP_RT_INDEX_ANY_SHADER );
                    }
#ifdef VK_EXT_mesh_shader
                    else if( extensionName == VK_EXT_MESH_SHADER_EXTENSION_NAME)
                    {
                        deviceExtensions.push_back( VK_EXT_MESH_SHADER_EXTENSION_NAME );
                        deviceExtensions.push_back( VK_KHR_SPIRV_1_4_EXTENSION_NAME );
                        mRealCapabilities->setCapability(RSC_MESH_PROGRAM);

                        mDescriptorSetProfiles[DSP_GRAPHICS].bindings[0].stageFlags |= VK_SHADER_STAGE_MESH_BIT_NV;
                    }
#endif
                }
            }

            if( !bCanRestrictImageViewUsage )
            {
                LogManager::getSingleton().logMessage(
                    "WARNING: " VK_KHR_MAINTENANCE2_EXTENSION_NAME
                    " not present. We may have to force the driver to do UAV + SRGB operations "
                    "the GPU should support, but it's not guaranteed to work" );
            }

            if( mHasValidationLayers )
                deviceExtensions.push_back( VK_EXT_DEBUG_MARKER_EXTENSION_NAME );

            mDevice->createDevice( deviceExtensions, 0u, 0u );

            mHardwareBufferManager = OGRE_NEW VulkanHardwareBufferManager( mDevice );

            mActiveDevice->initQueues();
            //vaoManager->initDrawIdVertexBuffer();

            mTextureManager = new VulkanTextureGpuManager(this, mDevice, bCanRestrictImageViewUsage);
            mTextureManager->_getWarningTexture(); // preload warning texture, so does not interrupt render pass

            // compute needs to be supported by the queue we are rendering with
            const auto& graphicsQueueProps = mDevice->mQueueProps[mDevice->mGraphicsQueue.getFamilyIdx()];
            if (graphicsQueueProps.queueFlags & VK_QUEUE_COMPUTE_BIT)
                mRealCapabilities->setCapability(RSC_COMPUTE_PROGRAM);

            initComputeDescriptorSetProfile();

            for(auto& profile : mDescriptorSetProfiles)
            {
                VkDescriptorSetLayoutCreateInfo descriptorSetLayoutCi = {
                    VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
                descriptorSetLayoutCi.bindingCount = profile.bindings.size();
                descriptorSetLayoutCi.pBindings = profile.bindings.data();
                OGRE_VK_CHECK(vkCreateDescriptorSetLayout(mActiveDevice->mDevice, &descriptorSetLayoutCi, nullptr,
                                                          &profile.layout));

                pipelineLayoutCi.pSetLayouts = &profile.layout;
                pipelineLayoutCi.setLayoutCount = 1;
                OGRE_VK_CHECK(
                    vkCreatePipelineLayout(mActiveDevice->mDevice, &pipelineLayoutCi, 0, &profile.pipelineLayout));
            }

            // allocate 1.5MB buffer. Holds e.g. 1024 batches of 512 bytes for 3 frames-in-flight
            resizeAutoParamsBuffer(1024 * 512 * 3);

            // what GL gives vertex shader inputs that have no attribute: (0, 0, 0, 1)
            const float constantFloats[4] = {0, 0, 0, 1};
            const int32 constantInts[4] = {0, 0, 0, 1};
            mConstantAttribBuffer = mHardwareBufferManager->createVertexBuffer(16, 2, HBU_CPU_TO_GPU, false);
            mConstantAttribBuffer->writeData(0, 16, constantFloats);
            mConstantAttribBuffer->writeData(16, 16, constantInts);
            mAutoParamsBufferUsage.resize(mActiveDevice->mGraphicsQueue.mNumFramesInFlight);

            resetAllBindings();

            String workaroundsStr;
            //Workarounds::dump( (void *)&workaroundsStr );
            if( !workaroundsStr.empty() )
            {
                workaroundsStr = "Workarounds applied:" + workaroundsStr;
                LogManager::getSingleton().logMessage( workaroundsStr );
            }

            mInitialized = true;
        }

        win->_setDevice( mActiveDevice );
        win->create( name, width, height, fullScreen, miscParams );

        return win;
    }

    void VulkanRenderSystem::resizeAutoParamsBuffer(size_t size)
    {
        size = alignToNextMultiple(size, mDevice->mDeviceProperties.limits.minUniformBufferOffsetAlignment);
        mAutoParamsBuffer = mHardwareBufferManager->createUniformBuffer(size);
        mAutoParamsBufferPos = 0;

        mUBOInfo[0].buffer = static_cast<VulkanHardwareBuffer*>(mAutoParamsBuffer.get())->getVkBuffer();
        mUBOInfo[1].buffer = mUBOInfo[0].buffer;

        // Descriptor sets written so far still refer to the old buffer, which is only released once
        // this frame is done. Their pools can't be reset here, as the command buffer being recorded
        // still references them; they are reset when their frame index comes round again.
        mBoundDescriptorSet = VK_NULL_HANDLE;
        for(auto& profile : mDescriptorSetProfiles)
            profile.invalidate();
    }

    //-------------------------------------------------------------------------
    void VulkanRenderSystem::_notifyDeviceStalled()
    {
        VulkanHardwareBufferManager *hwBufferMgr =
            static_cast<VulkanHardwareBufferManager *>( mHardwareBufferManager );

        hwBufferMgr->_notifyDeviceStalled();
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::_setTexture( size_t unit, bool enabled, const TexturePtr& texPtr )
    {
        mStorageTextures[unit] = NULL;
        mStorageImageInfos[unit].imageView = NULL;

        if( texPtr && enabled)
        {
            VulkanTextureGpu *tex = static_cast<VulkanTextureGpu *>( texPtr.get() );
            mImageInfos[unit].imageView = tex->getDefaultDisplaySrv();
            mImageInfos[unit].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
        else
        {
            mImageInfos[unit].imageView = NULL;
        }
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::setStorageTexture( size_t unit, VulkanTextureGpu* tex, int mipmapLevel )
    {
        OgreAssert(unit < mNumStorageImageBindings, "too many storage images");

        // the unit is used for unordered access instead of sampling
        mImageInfos[unit].imageView = NULL;

        mStorageTextures[unit] = tex;
        mStorageImageInfos[unit].imageView = tex->getStorageView(mipmapLevel);
        mStorageImageInfos[unit].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::_beginFrame( void ) {}
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::_notifyActiveEncoderEnded()
    {
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::_notifyActiveComputeEnded( void )
    {

    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::_endFrame( void )
    {
        endRenderPassDescriptor();
        flushPendingClear();
        //mActiveDevice->commitAndNextCommandBuffer( SubmissionType::EndFrameAndSwap );
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::flushRootLayout( void )
    {
        //VulkanRootLayout *rootLayout = reinterpret_cast<VulkanHlmsPso *>( mPso->rsData )->rootLayout;
        //rootLayout->bind( mDevice, vaoManager, mGlobalTable );
    }

    //-------------------------------------------------------------------------
    VkDescriptorSet VulkanRenderSystem::getDescriptorSet()
    {
        auto& profile = mDescriptorSetProfiles[DSP_GRAPHICS];

        uint32 hash = HashCombine(0, mUBOInfo);

        int numTextures = 0;
        for (; numTextures < VULKAN_MAX_TEXTURE_UNITS; numTextures++)
        {
            if (!mImageInfos[numTextures].imageView)
                break;
            hash = HashCombine(hash, mImageInfos[numTextures]);
        }

        VkDescriptorSet retVal =
            profile.acquire( hash, mActiveDevice->mGraphicsQueue.mCurrentFrameIdx, mDevice );

        if(retVal != VK_NULL_HANDLE)
            return retVal;

        retVal = profile.allocate();

        profile.writes[0].dstSet = retVal;
        profile.writes[1].dstSet = retVal;
        for(int i = 0; i < numTextures; i++)
        {
            profile.writes[i + 2].dstSet = retVal;
        }

        int bindCount = numTextures + 2;
        vkUpdateDescriptorSets(mActiveDevice->mDevice, bindCount, profile.writes.data(), 0, nullptr);

        profile.insert( hash, retVal );

        return retVal;
    }

    VkDescriptorSet VulkanRenderSystem::getComputeDescriptorSet()
    {
        auto& profile = mDescriptorSetProfiles[DSP_COMPUTE];

        // only write the bound resources, which may be interleaved
        uint32 hash = HashCombine(0, mUBOInfo[1]);
        std::vector<VkWriteDescriptorSet> writes;
        for (auto write : profile.writes)
        {
            if (write.pImageInfo && !write.pImageInfo->imageView)
                continue;
            if (write.pBufferInfo && !write.pBufferInfo->buffer)
                continue;

            hash = HashCombine(hash, write.dstBinding);
            if (write.pImageInfo)
                hash = HashCombine(hash, *write.pImageInfo);
            else if (write.dstBinding > 0) // dynamic UBO offset is not part of the set
                hash = HashCombine(hash, *write.pBufferInfo);
            writes.push_back(write);
        }

        VkDescriptorSet retVal =
            profile.acquire( hash, mActiveDevice->mGraphicsQueue.mCurrentFrameIdx, mDevice );

        if(retVal != VK_NULL_HANDLE)
            return retVal;

        retVal = profile.allocate();

        for (auto& write : writes)
            write.dstSet = retVal;

        vkUpdateDescriptorSets(mActiveDevice->mDevice, writes.size(), writes.data(), 0, nullptr);

        profile.insert( hash, retVal );

        return retVal;
    }

    VkPipeline VulkanRenderSystem::getPipeline()
    {
        pipelineCi.renderPass = mCurrentRenderPassDescriptor->getRenderPass();
        pipelineCi.layout = mDescriptorSetProfiles[DSP_GRAPHICS].pipelineLayout;
        mssCi.rasterizationSamples = VkSampleCountFlagBits(std::max(mActiveRenderTarget->getFSAA(), 1u));
        // the factors are dynamic, but enabling the bias is not. Derived depth bias can start at zero.
        rasterState.depthBiasEnable = mDepthBias[0] != 0.0f || mDepthBias[1] != 0.0f || mDerivedDepthBias;

        auto hash = HashCombine(0, pipelineCi.renderPass);
        hash = HashCombine(hash, blendStates[0]);
        hash = HashCombine(hash, rasterState);
        hash = HashCombine(hash, depthStencilStateCi);
        hash = HashCombine(hash, inputAssemblyCi);
        hash = HashCombine(hash, mssCi);

        for(uint32 i = 0; i <vertexFormatCi.vertexAttributeDescriptionCount; i++)
        {
            hash = HashCombine(hash, vertexFormatCi.pVertexAttributeDescriptions[i]);
        }

        for(uint32 i = 0; i < vertexFormatCi.vertexBindingDescriptionCount; i++)
        {
            hash = HashCombine(hash, vertexFormatCi.pVertexBindingDescriptions[i]);
        }

        for(uint32 i= 0; i < pipelineCi.stageCount; i++)
        {
            hash = HashCombine(hash, mBoundGpuPrograms[i]);
        }

        VkPipeline retVal = mPipelineCache[hash];
        if(retVal != VK_NULL_HANDLE)
            return retVal;

        // state set per draw instead of creating a pipeline for each value, see setDynamicState
        const VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_SCISSOR,
                                               VK_DYNAMIC_STATE_VIEWPORT,
                                               VK_DYNAMIC_STATE_DEPTH_BIAS,
                                               VK_DYNAMIC_STATE_STENCIL_COMPARE_MASK,
                                               VK_DYNAMIC_STATE_STENCIL_WRITE_MASK,
                                               VK_DYNAMIC_STATE_STENCIL_REFERENCE};
        VkPipelineDynamicStateCreateInfo dynamicStateCi = {VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dynamicStateCi.dynamicStateCount = sizeof(dynamicStates) / sizeof(dynamicStates[0]);
        dynamicStateCi.pDynamicStates = dynamicStates;
        pipelineCi.pDynamicState = &dynamicStateCi;

        OGRE_VK_CHECK(vkCreateGraphicsPipelines(mActiveDevice->mDevice, 0, 1, &pipelineCi, 0, &retVal));

        mPipelineCache[hash] = retVal;

        return retVal;
    }

    VkPipeline VulkanRenderSystem::getComputePipeline()
    {
        auto hash = mBoundGpuPrograms[GPT_COMPUTE_PROGRAM];

        VkPipeline retVal = mComputePipelineCache[hash];
        if(retVal != VK_NULL_HANDLE)
            return retVal;

        VkComputePipelineCreateInfo computeCi = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
        computeCi.layout = mDescriptorSetProfiles[DSP_COMPUTE].pipelineLayout;
        computeCi.stage = mComputeShaderStage;

        OGRE_VK_CHECK(vkCreateComputePipelines(mActiveDevice->mDevice, 0, 1, &computeCi, 0, &retVal));

        mComputePipelineCache[hash] = retVal;

        return retVal;
    }

    void VulkanRenderSystem::_render( const RenderOperation &op )
    {
        if ((op.useIndexes && op.indexData->indexCount == 0) || op.vertexData->vertexCount == 0)
            return;

        // Call super class.
        RenderSystem::_render( op );

        if(mActiveDevice->mGraphicsQueue.getEncoderState() != VulkanQueue::EncoderGraphicsOpen)
            beginRenderPass();

        mVertexInputs.clear();
        for (auto elem : op.vertexData->vertexDeclaration->getElements())
        {
            VkVertexInputAttributeDescription inputDesc;
            inputDesc.location = VERTEX_ATTRIBUTE_INDEX[elem.getSemantic() - 1];
            // uvN is at TEXCOORD0 + N, also when not all lower indices are present (like GL3+)
            if (elem.getSemantic() == VES_TEXTURE_COORDINATES)
                inputDesc.location += elem.getIndex();

            inputDesc.format = VulkanMappings::get( elem.getType() );
            inputDesc.binding = elem.getSource();
            inputDesc.offset = elem.getOffset();
            if (!op.vertexData->vertexBufferBinding->isBufferBound(inputDesc.binding))
                continue; // skip unbound elements
            mVertexInputs.push_back(inputDesc);
        }

        OgreAssert(!op.vertexData->vertexBufferBinding->hasGaps(), "no gaps allowed");

        mVertexBuffers.clear();
        mBufferBindings.clear();
        for(const auto& it : op.vertexData->vertexBufferBinding->getBindings())
        {
            auto inputRate = it.second->isInstanceData() ? VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX;
            mBufferBindings.push_back({it.first, uint32(it.second->getVertexSize()), inputRate});
            auto b = it.second->_getImpl<VulkanHardwareBuffer>()->getVkBuffer();
            mVertexBuffers.push_back(b);
        }

        // Vertex shader inputs that the declaration does not supply read (0, 0, 0, 1), like the
        // current generic attribute value in GL; Vulkan requires an attribute for each input.
        // They read a constant buffer at a spare binding with a stride of 0.
        static const uint32 CONSTANT_ATTRIB_BINDING = 15;
        bool needsConstantAttribs = false;
        if (mBoundVertexProgram && !mProgramBound[GPT_MESH_PROGRAM])
        {
            for (const auto& input : mBoundVertexProgram->getVertexInputs())
            {
                if (input.baseType == 'd')
                    continue; // 64-bit inputs need a double format; not supported
                for (uint32 location = input.location; location < input.location + input.numLocations; ++location)
                {
                    if (std::any_of(mVertexInputs.begin(), mVertexInputs.end(),
                                    [location](const VkVertexInputAttributeDescription& d)
                                    { return d.location == location; }))
                        continue;
                    VkVertexInputAttributeDescription desc;
                    desc.location = location;
                    desc.binding = CONSTANT_ATTRIB_BINDING;
                    desc.format = input.baseType == 'f'   ? VK_FORMAT_R32G32B32A32_SFLOAT
                                  : input.baseType == 'i' ? VK_FORMAT_R32G32B32A32_SINT
                                                          : VK_FORMAT_R32G32B32A32_UINT;
                    desc.offset = input.baseType == 'f' ? 0 : 16;
                    mVertexInputs.push_back(desc);
                    needsConstantAttribs = true;
                }
            }
        }
        if (needsConstantAttribs)
        {
            OgreAssert(mBufferBindings.empty() || mBufferBindings.back().binding < CONSTANT_ATTRIB_BINDING,
                       "vertex buffer source too high");
            mBufferBindings.push_back({CONSTANT_ATTRIB_BINDING, 0, VK_VERTEX_INPUT_RATE_VERTEX});
        }

        VkDeviceSize offsets[15] = {};

        vertexFormatCi.pVertexAttributeDescriptions = mVertexInputs.data();
        vertexFormatCi.vertexAttributeDescriptionCount = mVertexInputs.size();
        vertexFormatCi.pVertexBindingDescriptions = mBufferBindings.data();
        vertexFormatCi.vertexBindingDescriptionCount = mBufferBindings.size();

        inputAssemblyCi.topology = VulkanMappings::get( op.operationType );

        VkCommandBuffer cmdBuffer = mActiveDevice->mGraphicsQueue.mCurrentCmdBuffer;

        if(!mVertexBuffers.empty() && mVertexBuffers != mBoundVertexBuffers)
        {
            vkCmdBindVertexBuffers(cmdBuffer, 0, mVertexBuffers.size(), mVertexBuffers.data(), offsets);
            mBoundVertexBuffers = mVertexBuffers;
        }

        if (needsConstantAttribs && !mConstantAttribBound)
        {
            VkBuffer b = mConstantAttribBuffer->_getImpl<VulkanHardwareBuffer>()->getVkBuffer();
            vkCmdBindVertexBuffers(cmdBuffer, CONSTANT_ATTRIB_BINDING, 1, &b, offsets);
            mConstantAttribBound = true;
        }

        if(op.useIndexes)
        {
            auto itype = VkIndexType(op.indexData->indexBuffer->getType());
            auto b = op.indexData->indexBuffer->_getImpl<VulkanHardwareBuffer>()->getVkBuffer();
            if (b != mBoundIndexBuffer || itype != mBoundIndexType)
            {
                vkCmdBindIndexBuffer(cmdBuffer, b, 0, itype);
                mBoundIndexBuffer = b;
                mBoundIndexType = itype;
            }
        }

        auto pipeline = getPipeline();
        if (pipeline != mBoundPipeline)
        {
            vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
            mBoundPipeline = pipeline;
        }

        // Render to screen!
        if(mProgramBound[GPT_MESH_PROGRAM])
        {
            bindDescriptorSet(cmdBuffer);
            setDynamicState(cmdBuffer);
#ifdef VK_EXT_mesh_shader
            OgreAssert(op.indexData, "indexData required for mesh shader");
            vkCmdDrawMeshTasksEXT(cmdBuffer, op.indexData->indexCount, 1, 1);
#endif
        }
        else if( op.useIndexes )
        {
            do
            {
                // updatePassIterationRenderState updates the auto params and the derived depth bias
                bindDescriptorSet(cmdBuffer);
                setDynamicState(cmdBuffer);
                vkCmdDrawIndexed(cmdBuffer, (uint32)op.indexData->indexCount, op.numberOfInstances,
                                 (uint32)op.indexData->indexStart, (int32)op.vertexData->vertexStart, 0u);
            } while( updatePassIterationRenderState() );
        }
        else
        {
            do
            {
                // updatePassIterationRenderState updates the auto params and the derived depth bias
                bindDescriptorSet(cmdBuffer);
                setDynamicState(cmdBuffer);
                const uint32 vertexStart = static_cast<uint32>( op.vertexData->vertexStart );
                vkCmdDraw(cmdBuffer, (uint32)op.vertexData->vertexCount, op.numberOfInstances, vertexStart, 0u);
            } while( updatePassIterationRenderState() );
        }
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::_dispatchCompute(const Vector3i& workgroupDim)
    {
        auto& queue = mActiveDevice->mGraphicsQueue;
        // ends the current render pass
        queue.getComputeEncoder();
        VkCommandBuffer cmdBuffer = queue.mCurrentCmdBuffer;

        // storage images must be in general layout during the dispatch
        mImageBarriers.clear();
        for (uint32 i = 0; i < mNumStorageImageBindings; i++)
        {
            auto tex = mStorageTextures[i];
            if (!tex || !mStorageImageInfos[i].imageView)
                continue;

            VkImageMemoryBarrier barrier = tex->getImageMemoryBarrier();
            barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
            barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
            barrier.oldLayout = tex->mCurrLayout;
            barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
            mImageBarriers.push_back(barrier);
        }

        if (!mImageBarriers.empty())
        {
            vkCmdPipelineBarrier(cmdBuffer, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0,
                                 0, 0, 0, 0, mImageBarriers.size(), mImageBarriers.data());
        }

        auto pipeline = getComputePipeline();
        auto descriptorSet = getComputeDescriptorSet();
        vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_COMPUTE,
                                mDescriptorSetProfiles[DSP_COMPUTE].pipelineLayout, 0, 1, &descriptorSet, 1,
                                &mUBODynOffsets[1]);
        vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);

        vkCmdDispatch(cmdBuffer, workgroupDim[0], workgroupDim[1], workgroupDim[2]);

        // make the results available for sampling, which is the layout all other code expects
        for (auto& barrier : mImageBarriers)
        {
            barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
            barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
            barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }

        if (!mImageBarriers.empty())
        {
            vkCmdPipelineBarrier(cmdBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                 VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
                                     VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                 0, 0, 0, 0, 0, mImageBarriers.size(), mImageBarriers.data());
        }

        for (uint32 i = 0; i < mNumStorageImageBindings; i++)
        {
            if (auto tex = mStorageTextures[i])
            {
                tex->mCurrLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                tex->mNextLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            }
        }
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::bindGpuProgram(GpuProgram* prg)
    {
        auto shader = static_cast<VulkanProgram*>(prg);
        mBoundGpuPrograms[prg->getType()] = prg->_getHash();

        // compute is not part of the graphics pipeline and would alias with the fragment stage
        if (prg->getType() == GPT_COMPUTE_PROGRAM)
            mComputeShaderStage = shader->getPipelineShaderStageCi();
        else
            shaderStages[prg->getType() % GPT_PIPELINE_COUNT] = shader->getPipelineShaderStageCi();
        if (prg->getType() == GPT_VERTEX_PROGRAM)
            mBoundVertexProgram = shader;

        RenderSystem::bindGpuProgram(prg);
    }
    void VulkanRenderSystem::bindStorageBuffers(const GpuProgramParametersPtr& params)
    {
        // the shared parameters are bound in the order they are referenced
        mStorageBufferInfos.fill({});

        uint32 slot = 0;
        for (const auto& usage : params->getSharedParameters())
        {
            if (slot == mNumStorageBufferBindings)
            {
                LogManager::getSingleton().logError("Vulkan: too many storage buffers for compute");
                break;
            }

            auto& info = mStorageBufferInfos[slot++];
            const auto& sharedParams = usage.getSharedParams();
            auto bufSize = sharedParams->getConstantList().size();
            if (bufSize == 0)
                continue;

            auto hwBuffer = sharedParams->_getHardwareBuffer();
            if (!hwBuffer || hwBuffer->getSizeInBytes() < bufSize)
            {
                hwBuffer = mHardwareBufferManager->createShaderStorageBuffer(bufSize);
                sharedParams->_setHardwareBuffer(hwBuffer);
            }

            info.buffer = static_cast<VulkanHardwareBuffer*>(hwBuffer.get())->getVkBuffer();
            info.range = VK_WHOLE_SIZE;
        }
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::bindGpuProgramParameters( GpuProgramType gptype,
                                                       const GpuProgramParametersPtr& params,
                                                       uint16 variabilityMask )
    {
        mActiveParameters[gptype] = params;

        if (gptype == GPT_COMPUTE_PROGRAM)
            bindStorageBuffers(params);

        if (variabilityMask & (uint16)GPV_GLOBAL)
        {
            // copy the values of the referenced shared parameter sets, like the other render systems
            params->_updateSharedParams();
        }

        int dstUBO = gptype % GPT_PIPELINE_COUNT;

        auto sizeBytes = params->getConstantList().size();
        if(sizeBytes && dstUBO < 2)
        {
            // A frame index is reused only after its fence signalled, so its previous data is
            // free then. Count per frame, not per render pass: resetting at every render pass
            // let a frame with much data wrap around onto its own, not yet executed, draws.
            const uint8 frameIdx = mActiveDevice->mGraphicsQueue.mCurrentFrameIdx;
            if (frameIdx != mAutoParamsFrameIdx)
            {
                mAutoParamsBufferUsage[frameIdx] = 0;
                mAutoParamsFrameIdx = frameIdx;
            }

            auto step =
                alignToNextMultiple(sizeBytes, mDevice->mDeviceProperties.limits.minUniformBufferOffsetAlignment);
            mUBOInfo[dstUBO].range = sizeBytes;

            if (std::accumulate(mAutoParamsBufferUsage.begin(), mAutoParamsBufferUsage.end(), 0) + step >=
                mAutoParamsBuffer->getSizeInBytes())
            {
                // ran out of UBO memory, allocate a bigger buffer
                resizeAutoParamsBuffer(mAutoParamsBuffer->getSizeInBytes() * 2);
            }

            if((mAutoParamsBufferPos + sizeBytes) >= mAutoParamsBuffer->getSizeInBytes())
                mAutoParamsBufferPos = 0;

            mUBODynOffsets[dstUBO] = mAutoParamsBufferPos;

            mAutoParamsBuffer->writeData(mAutoParamsBufferPos, sizeBytes, params->getConstantList().data());
            mAutoParamsBufferPos += step;
            mAutoParamsBufferUsage[mActiveDevice->mGraphicsQueue.mCurrentFrameIdx] += step;

            if(mAutoParamsBufferPos >= mAutoParamsBuffer->getSizeInBytes())
                mAutoParamsBufferPos = 0;
        }
    }
    //-------------------------------------------------------------------------
    Real VulkanRenderSystem::getHorizontalTexelOffset( void ) { return 0.0f; }
    //-------------------------------------------------------------------------
    Real VulkanRenderSystem::getVerticalTexelOffset( void ) { return 0.0f; }
    //-------------------------------------------------------------------------
    Real VulkanRenderSystem::getMinimumDepthInputValue( void ) { return 0.0f; }
    //-------------------------------------------------------------------------
    Real VulkanRenderSystem::getMaximumDepthInputValue( void ) { return 1.0f; }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::beginProfileEvent(const String& eventName)
    {
        if(vkCmdDebugMarkerBeginEXT)
        {
            VkDebugMarkerMarkerInfoEXT markerInfo = {VK_STRUCTURE_TYPE_DEBUG_MARKER_MARKER_INFO_EXT};
            markerInfo.pMarkerName = eventName.c_str();
            vkCmdDebugMarkerBeginEXT(mActiveDevice->mGraphicsQueue.mCurrentCmdBuffer, &markerInfo);
        }
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::endProfileEvent(void) {
                if(vkCmdDebugMarkerEndEXT)
        {
            vkCmdDebugMarkerEndEXT(mActiveDevice->mGraphicsQueue.mCurrentCmdBuffer);
        }
 }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::markProfileEvent(const String& event) {}
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::initGPUProfiling( void ) {}
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::deinitGPUProfiling( void ) {}
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::beginGPUSampleProfile( const String &name, uint32 *hashCache ) {}
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::endGPUSampleProfile( const String &name ) {}
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::resetBoundState()
    {
        mBoundVertexBuffers.clear();
        mBoundIndexBuffer = VK_NULL_HANDLE;
        mBoundIndexType = VK_INDEX_TYPE_MAX_ENUM;
        mConstantAttribBound = false;
        mBoundPipeline = VK_NULL_HANDLE;
        mBoundDescriptorSet = VK_NULL_HANDLE;
        mBoundUBODynOffsets = {};
        mBoundViewport = {};
        mBoundViewport.width = -1; // invalid, forces setting it
        mBoundDepthBias = {NAN, NAN}; // never equal, forces setting it
        mBoundStencilParams = {~mStencilParams[0], ~mStencilParams[1], ~mStencilParams[2]};
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::bindDescriptorSet(VkCommandBuffer cmdBuffer)
    {
        auto descriptorSet = getDescriptorSet();
        // the dynamic offsets of the auto params usually change with every draw, the set only with the textures
        if (descriptorSet != mBoundDescriptorSet || mUBODynOffsets != mBoundUBODynOffsets)
        {
            vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineCi.layout, 0, 1,
                                    &descriptorSet, 2, mUBODynOffsets.data());
            mBoundDescriptorSet = descriptorSet;
            mBoundUBODynOffsets = mUBODynOffsets;
        }
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::setDynamicState(VkCommandBuffer cmdBuffer)
    {
        if (memcmp(&mVkViewport, &mBoundViewport, sizeof(VkViewport)) != 0)
        {
            vkCmdSetViewport(cmdBuffer, 0, 1, &mVkViewport);
            mBoundViewport = mVkViewport;
        }

        // only effective if enabled in the pipeline, but cheap to track anyway
        if (mDepthBias != mBoundDepthBias)
        {
            vkCmdSetDepthBias(cmdBuffer, mDepthBias[0], 0.0f, mDepthBias[1]);
            mBoundDepthBias = mDepthBias;
        }

        if (mStencilParams[0] != mBoundStencilParams[0])
            vkCmdSetStencilCompareMask(cmdBuffer, VK_STENCIL_FACE_FRONT_AND_BACK, mStencilParams[0]);
        if (mStencilParams[1] != mBoundStencilParams[1])
            vkCmdSetStencilWriteMask(cmdBuffer, VK_STENCIL_FACE_FRONT_AND_BACK, mStencilParams[1]);
        if (mStencilParams[2] != mBoundStencilParams[2])
            vkCmdSetStencilReference(cmdBuffer, VK_STENCIL_FACE_FRONT_AND_BACK, mStencilParams[2]);
        mBoundStencilParams = mStencilParams;
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::executeRenderPassDescriptorDelayedActions( bool officialCall )
    {
        mActiveDevice->mGraphicsQueue.endAllEncoders( false );
        mCurrentRenderPassDescriptor->performLoadActions();
        mActiveRenderPassDescriptor = mCurrentRenderPassDescriptor;
        mActiveDevice->mGraphicsQueue.getGraphicsEncoder();
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::beginRenderPass()
    {
        // ensure scissor is set
        vkCmdSetScissor(mActiveDevice->mGraphicsQueue.mCurrentCmdBuffer, 0u, 1, &mScissorRect);
        executeRenderPassDescriptorDelayedActions();
        // new render pass, possibly in a new command buffer
        resetBoundState();
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::endRenderPassDescriptor()
    {
        if( mActiveRenderPassDescriptor )
        {
            mActiveRenderPassDescriptor->performStoreActions();
            mActiveRenderPassDescriptor = 0;
        }
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::flushPendingClear()
    {
        // a clear without any draw after it: run an empty render pass that only clears
        if (mCurrentRenderPassDescriptor && mCurrentRenderPassDescriptor->hasPendingClear() &&
            mActiveDevice->mGraphicsQueue.getEncoderState() != VulkanQueue::EncoderGraphicsOpen)
        {
            beginRenderPass();
            endRenderPassDescriptor();
        }
    }
    //-------------------------------------------------------------------------

    DepthBuffer *VulkanRenderSystem::_createDepthBufferFor( RenderTarget* )
    {
        return NULL;
    }

    //-------------------------------------------------------------------------
    void VulkanRenderSystem::notifySwapchainDestroyed()
    {
        clearPipelineCache();
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::setColourBlendState(const ColourBlendState& state)
    {
        blendStates[0].blendEnable = state.blendingEnabled();
        blendStates[0].srcColorBlendFactor = VulkanMappings::get(state.sourceFactor);
        blendStates[0].dstColorBlendFactor = VulkanMappings::get(state.destFactor);
        blendStates[0].colorBlendOp = VulkanMappings::get(state.operation);
        blendStates[0].srcAlphaBlendFactor = VulkanMappings::get(state.sourceFactorAlpha);
        blendStates[0].dstAlphaBlendFactor = VulkanMappings::get(state.destFactorAlpha);
        blendStates[0].alphaBlendOp = VulkanMappings::get(state.alphaOperation);
        blendStates[0].colorWriteMask = state.writeA << 3 | state.writeB << 2 | state.writeG << 1 | int(state.writeR);

        for( uint i = 1; i < blendStateCi.attachmentCount; ++i )
            blendStates[i] = blendStates[0];
    }

    void VulkanRenderSystem::_setSampler(size_t texUnit, Sampler& sampler)
    {
        mImageInfos[texUnit].sampler = static_cast<VulkanSampler&>(sampler).bind();
    }

    void VulkanRenderSystem::_setPolygonMode(PolygonMode level)
    {
        rasterState.polygonMode = VulkanMappings::get(level);
    }

    void VulkanRenderSystem::_convertProjectionMatrix(const Matrix4& matrix, Matrix4& dest, bool)
    {
        dest = matrix;

        if (auto win = dynamic_cast<VulkanWindow*>(mActiveRenderTarget))
        {
            int transform = win->getSurfaceTransform();
            if (transform != VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR)
            {
                auto angle = Degree(90) * (transform - 1);
                dest = Matrix4(Quaternion(angle, Vector3::UNIT_Z)) * dest;
            }
        }

        if (mIsReverseDepthBufferEnabled)
        {
            // Convert depth range from [-1,+1] to [1,0]
            dest[2][0] = (dest[2][0] - dest[3][0]) * -0.5f;
            dest[2][1] = (dest[2][1] - dest[3][1]) * -0.5f;
            dest[2][2] = (dest[2][2] - dest[3][2]) * -0.5f;
            dest[2][3] = (dest[2][3] - dest[3][3]) * -0.5f;
        }
        else
        {
            // Convert depth range from [-1,+1] to [0,1]
            dest[2][0] = (dest[2][0] + dest[3][0]) / 2;
            dest[2][1] = (dest[2][1] + dest[3][1]) / 2;
            dest[2][2] = (dest[2][2] + dest[3][2]) / 2;
            dest[2][3] = (dest[2][3] + dest[3][3]) / 2;
        }
    }

    void VulkanRenderSystem::_setCullingMode(CullingMode mode)
    {
        rasterState.cullMode = VulkanMappings::get(mode);
        // flipFrontFace result is inverted due to inverted clip space Y
        rasterState.frontFace = !flipFrontFace() ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE;
    }

    void VulkanRenderSystem::_setDepthBias(float constantBias, float slopeScaleBias)
    {
        mDepthBias = {-constantBias, -slopeScaleBias};

        if(mIsReverseDepthBufferEnabled)
        {
            mDepthBias[0] *= -1;
            mDepthBias[1] *= -1;
        }
    }

    void VulkanRenderSystem::_setDepthClamp(bool enable)
    {
        rasterState.depthClampEnable = enable;
    }

    void VulkanRenderSystem::_setAlphaRejectSettings(CompareFunction func, unsigned char value, bool alphaToCoverage)
    {
        mssCi.alphaToCoverageEnable = (func != CMPF_ALWAYS_PASS) && alphaToCoverage;
    }

    void VulkanRenderSystem::_setDepthBufferParams(bool depthTest, bool depthWrite, CompareFunction func)
    {
        depthStencilStateCi.depthTestEnable = depthTest;
        depthStencilStateCi.depthWriteEnable = depthWrite;

        if (isReverseDepthBufferEnabled())
            func = reverseCompareFunction(func);

        depthStencilStateCi.depthCompareOp = VulkanMappings::get(func);
    }

    void VulkanRenderSystem::setScissorTest(bool enabled, const Rect& rect)
    {
        if (!enabled)
        {
            mScissorRect = {{int32(mVkViewport.x), int32(mVkViewport.y)},
                            {uint32(mVkViewport.width), uint32(mVkViewport.height)}};
        }
        else
        {
            mScissorRect = {{int32(rect.left), int32(rect.top)}, {uint32(rect.width()), uint32(rect.height())}};
        }

        vkCmdSetScissor(mActiveDevice->mGraphicsQueue.mCurrentCmdBuffer, 0u, 1, &mScissorRect);
    }

    void VulkanRenderSystem::setStencilState(const StencilState& state)
    {
        depthStencilStateCi.stencilTestEnable = state.enabled;
        depthStencilStateCi.front.failOp = VulkanMappings::get(state.stencilFailOp);
        depthStencilStateCi.front.passOp = VulkanMappings::get(state.depthStencilPassOp);
        depthStencilStateCi.front.depthFailOp = VulkanMappings::get(state.depthFailOp);
        depthStencilStateCi.front.compareOp = VulkanMappings::get(state.compareOp);

        depthStencilStateCi.back.failOp = VulkanMappings::get(state.stencilFailOp);
        depthStencilStateCi.back.passOp = VulkanMappings::get(state.depthStencilPassOp);
        depthStencilStateCi.back.depthFailOp = VulkanMappings::get(state.depthFailOp);
        depthStencilStateCi.back.compareOp = VulkanMappings::get(state.compareOp);

        // dynamic state, see setDynamicState
        mStencilParams = {state.compareMask, state.writeMask, state.referenceValue};
    }

    void VulkanRenderSystem::_setViewport(Viewport *vp)
    {
        if (!vp)
        {
            mActiveViewport = NULL;
            _setRenderTarget(NULL);
        }
        else if (vp != mActiveViewport || vp->_isUpdated())
        {
            auto target = vp->getTarget();
            _setRenderTarget(target);
            mActiveViewport = vp;

            // Calculate the "lower-left" corner of the viewport
            Rect vpRect = vp->getActualDimensions();
            if (!target->requiresTextureFlipping())
            {
                // Convert "upper-left" corner to "lower-left"
                std::swap(vpRect.top, vpRect.bottom);
                vpRect.top = target->getHeight() - vpRect.top;
                vpRect.bottom = target->getHeight() - vpRect.bottom;
            }

            if (auto win = dynamic_cast<VulkanWindow*>(mActiveRenderTarget))
            {
                if (win->getSurfaceTransform() &
                    (VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR | VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR))
                {
                    std::swap(vpRect.bottom, vpRect.right);
                    std::swap(vpRect.top, vpRect.left);
                }
            }

            mVkViewport.x = vpRect.left;
            mVkViewport.y = vpRect.top;
            mVkViewport.width = vpRect.width();
            mVkViewport.height = vpRect.height();

            setScissorTest(false); // reset scissor

            vp->_clearUpdatedFlag();
        }
    }
    void VulkanRenderSystem::_setRenderTarget(RenderTarget *target)
    {
        mActiveRenderTarget = target;

        if (!target)
            return;

        VulkanRenderPassDescriptor* next = mCurrentRenderPassDescriptor;
        if (auto win = dynamic_cast<VulkanWindow*>(target))
            next = win->getRenderPassDescriptor();
        if (auto rtt = dynamic_cast<VulkanRenderTexture*>(target))
            next = rtt->getRenderPassDescriptor();

        if (next != mCurrentRenderPassDescriptor)
        {
            // finish the previous target: its open render pass and a clear nothing drew after
            endRenderPassDescriptor();
            flushPendingClear();
            mCurrentRenderPassDescriptor = next;
        }
    }
    void VulkanRenderSystem::clearFrameBuffer(unsigned int buffers, const ColourValue& colour, float depth,
                                              unsigned short stencil)
    {
        auto rpd = mCurrentRenderPassDescriptor;
        if (!rpd || !buffers)
            return;

        if (buffers & FBT_COLOUR)
            rpd->setClearColour(colour);
        if (buffers & FBT_DEPTH)
            rpd->setClearDepth(depth);
        if (buffers & FBT_STENCIL)
            rpd->setClearStencil(stencil);

        const bool passOpen = mActiveDevice->mGraphicsQueue.getEncoderState() == VulkanQueue::EncoderGraphicsOpen &&
                              mActiveRenderPassDescriptor == rpd;
        const bool wholeTarget = mActiveRenderTarget && mVkViewport.x == 0 && mVkViewport.y == 0 &&
                                 mVkViewport.width == mActiveRenderTarget->getWidth() &&
                                 mVkViewport.height == mActiveRenderTarget->getHeight();

        if (!passOpen && wholeTarget)
        {
            // cheapest: the load operation of the next render pass clears
            rpd->addPendingClear(buffers);
            return;
        }

        // a clear after draws or of a part of the target (like glClear with a scissor)
        if (!passOpen)
            beginRenderPass();
        VkRect2D rect = {{int32(mVkViewport.x), int32(mVkViewport.y)},
                         {uint32(mVkViewport.width), uint32(mVkViewport.height)}};
        rpd->clearAttachments(buffers, rect);
    }
    //-------------------------------------------------------------------------
    VkDescriptorSet VulkanRenderSystem::DescriptorSetProfile::acquire( uint32 hash, uint8 frameIdx,
                                                                       VulkanDevice *device )
    {
        if( frameIdx != poolsFrameIdx )
        {
            // A set may only be referenced by the frame that allocated it. When a frame index comes
            // round again, VulkanQueue::newCommandBuffer has already waited on the fence of its
            // previous submission, so everything allocated from this pool is safe to reset.
            if( pools.size() <= frameIdx )
                pools.resize( frameIdx + 1u );

            if( pools[frameIdx] )
                pools[frameIdx]->reset();
            else
                pools[frameIdx].reset( new VulkanDescriptorPool( poolSizes, layout, device ) );

            cache.clear();
            poolsFrameIdx = frameIdx;
        }

        auto it = cache.find( hash );
        return it != cache.end() ? it->second : VK_NULL_HANDLE;
    }
    //-------------------------------------------------------------------------
    VkDescriptorSet VulkanRenderSystem::DescriptorSetProfile::allocate()
    {
        return pools[poolsFrameIdx]->allocate();
    }
    //-------------------------------------------------------------------------
    void VulkanRenderSystem::DescriptorSetProfile::clear()
    {
        cache.clear();
        pools.clear();
        poolsFrameIdx = 0xFF;
    }
}  // namespace Ogre
