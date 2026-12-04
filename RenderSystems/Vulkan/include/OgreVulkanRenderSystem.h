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

#ifndef _OgreVulkanRenderSystem_H_
#define _OgreVulkanRenderSystem_H_

#include "OgreVulkanPrerequisites.h"

#include "OgreRenderSystem.h"
#include "OgreVulkanProgram.h"

#include "OgreVulkanRenderPassDescriptor.h"

namespace Ogre
{
    class VulkanHardwareBufferManager;

    /** \addtogroup RenderSystems RenderSystems
    *  @{
    */
    /** \defgroup Vulkan Vulkan
    * Implementation of Vulkan as a rendering system.
    *  @{
    */

    #define USE_VALIDATION_LAYERS 0

    class _OgreVulkanExport VulkanRenderSystem : public RenderSystem
    {
        friend class VulkanSampler;
        friend class VulkanTextureGpu;

        /** The contents of a descriptor set: the descriptors written to it, by binding

            The key of the descriptor set caches. The hash only picks the bucket; keys are compared
            in full, as two different sets may have the same hash.
        */
        struct DescriptorSetKey
        {
            struct Entry
            {
                uint32 binding;
                VkDescriptorImageInfo image;   ///< for image descriptors, zero otherwise
                VkDescriptorBufferInfo buffer; ///< for buffer descriptors, zero otherwise
            };
            /// enough for the graphics and the compute descriptor set layouts
            static const size_t MaxEntries = 2 + 3 * OGRE_MAX_TEXTURE_LAYERS;
            std::array<Entry, MaxEntries> entries;
            uint32 numEntries = 0;
            /// hash of the entries, computed by assign
            uint32 hash = 0;

            /// sets the key to the descriptors these writes write
            void assign( const VkWriteDescriptorSet *writes, size_t count );
            bool operator==( const DescriptorSetKey &o ) const;
        };
        struct DescriptorSetKeyHash
        {
            size_t operator()( const DescriptorSetKey &k ) const { return k.hash; }
        };

        /// descriptor set and pipeline layout shared by all graphics or all compute pipelines
        struct DescriptorSetProfile
        {
            std::vector<VkDescriptorSetLayoutBinding> bindings;
            std::vector<VkDescriptorPoolSize> poolSizes;
            std::vector<VkWriteDescriptorSet> writes;
            VkDescriptorSetLayout layout;
            VkPipelineLayout pipelineLayout;
            /// descriptor sets created while recording the current frame, keyed on their contents
            std::unordered_map<DescriptorSetKey, VkDescriptorSet, DescriptorSetKeyHash> cache;
            /// one pool per frame in flight; a set is only referenced by the frame that allocated it
            std::vector<std::shared_ptr<VulkanDescriptorPool>> pools;
            /// frame index the pools and the cache were last reset for, 0xFF before the first frame
            uint8 poolsFrameIdx = 0xFF;

            /// Returns the cached set with these contents. The cache and the pool of frameIdx are
            /// reset first if that frame index is being reused. Returns VK_NULL_HANDLE on a miss.
            VkDescriptorSet acquire( const DescriptorSetKey &key, uint8 frameIdx,
                                     VulkanDevice *device );
            /// Allocates a set from the current frame's pool
            VkDescriptorSet allocate();
            void insert( const DescriptorSetKey &key, VkDescriptorSet set ) { cache[key] = set; }
            /// Drops the cached sets, e.g. because the buffer they refer to changed
            void invalidate() { cache.clear(); }
            /// Drops the pools and the cached sets. Call before the device is destroyed.
            void clear();
        };

        enum DescriptorSetProfileId
        {
            DSP_GRAPHICS,
            DSP_COMPUTE,
            DSP_COUNT
        };

        bool mInitialized;
        VulkanHardwareBufferManager *mHardwareBufferManager;

        VkBuffer mIndirectBuffer;
        unsigned char *mSwIndirectBufferPtr;

        VulkanProgramFactory *mSPIRVProgramFactory;

        VkInstance mVkInstance;

        std::vector<String> mDevices;

        HardwareBufferPtr mAutoParamsBuffer;
        uint32 mAutoParamsBufferPos;
        /// bytes of the auto params buffer used by each frame in flight
        std::vector<uint32> mAutoParamsBufferUsage;
        /// the frame mAutoParamsBufferUsage was last written for
        uint8 mAutoParamsFrameIdx = 0xFF;

        void resizeAutoParamsBuffer(size_t size);

        VulkanDevice *mActiveDevice;

        VulkanDevice *mDevice;

        VulkanRenderPassDescriptor    *mCurrentRenderPassDescriptor;
        /// the descriptor whose render pass is open (begun), if any
        VulkanRenderPassDescriptor    *mActiveRenderPassDescriptor;

        VulkanFrameBufferDescMap    mFrameBufferDescMap;

        bool mHasValidationLayers;

        PFN_vkCreateDebugReportCallbackEXT CreateDebugReportCallback;
        PFN_vkDestroyDebugReportCallbackEXT DestroyDebugReportCallback;
        VkDebugReportCallbackEXT mDebugReportCallback;

        /// Declared here to avoid constant reallocations
        FastArray<VkImageMemoryBarrier> mImageBarriers;

        void addInstanceDebugCallback( void );

        void flushRootLayout( void );

        // Pipeline State Infos
        VkGraphicsPipelineCreateInfo pipelineCi;
        VkPipelineLayoutCreateInfo pipelineLayoutCi;
        VkPipelineVertexInputStateCreateInfo vertexFormatCi;
        VkPipelineInputAssemblyStateCreateInfo inputAssemblyCi;
        VkPipelineMultisampleStateCreateInfo mssCi;
        VkPipelineRasterizationStateCreateInfo rasterState;
        VkPipelineColorBlendStateCreateInfo blendStateCi;
        std::array<VkPipelineShaderStageCreateInfo, GPT_COUNT> shaderStages;
        VkPipelineShaderStageCreateInfo mComputeShaderStage;
        std::array<uint32, GPT_COUNT> mBoundGpuPrograms;

        std::array<DescriptorSetProfile, DSP_COUNT> mDescriptorSetProfiles;
        /// Reused for every descriptor set lookup to avoid initialising a key each time
        DescriptorSetKey mDescriptorSetKey;
        std::array<VkDescriptorBufferInfo, 2> mUBOInfo;
        std::array<uint32, 2> mUBODynOffsets;
        std::array<VkDescriptorImageInfo, OGRE_MAX_TEXTURE_LAYERS> mImageInfos;
        /// images bound for unordered access via TextureUnitState::setUnorderedAccessMipLevel
        std::array<VkDescriptorImageInfo, OGRE_MAX_TEXTURE_LAYERS> mStorageImageInfos;
        std::array<VulkanTextureGpu*, OGRE_MAX_TEXTURE_LAYERS> mStorageTextures;
        /// shared parameters of the compute program, bound as storage buffers
        std::array<VkDescriptorBufferInfo, OGRE_MAX_TEXTURE_LAYERS> mStorageBufferInfos;
        uint32 mNumStorageImageBindings;
        uint32 mNumStorageBufferBindings;

        std::array<VkPipelineColorBlendAttachmentState, OGRE_MAX_MULTIPLE_RENDER_TARGETS> blendStates;

        VkPipelineDepthStencilStateCreateInfo depthStencilStateCi;
        VkViewport mVkViewport;
        VkRect2D   mScissorRect;
        VkPipelineViewportStateCreateInfo viewportStateCi;

        std::unordered_map<uint32, VkRenderPass> mRenderPassCache;
        std::unordered_map<uint32, VkPipeline> mPipelineCache;
        std::unordered_map<uint32, VkPipeline> mComputePipelineCache;

        /// Reused for every draw to avoid allocations
        std::vector<VkVertexInputAttributeDescription> mVertexInputs;
        std::vector<VkVertexInputBindingDescription> mBufferBindings;
        std::vector<VkBuffer> mVertexBuffers;

        /// State bound in the current render pass, to skip redundant binds
        std::vector<VkBuffer> mBoundVertexBuffers;
        VkBuffer mBoundIndexBuffer;
        VkIndexType mBoundIndexType;
        VkPipeline mBoundPipeline;
        VkDescriptorSet mBoundDescriptorSet;
        std::array<uint32, 2> mBoundUBODynOffsets;
        VkViewport mBoundViewport;
        std::array<float, 2> mBoundDepthBias;
        std::array<uint32, 3> mBoundStencilParams;

        /// Dynamic state, i.e. not part of the pipeline objects
        std::array<float, 2> mDepthBias; ///< constant and slope scale factor
        std::array<uint32, 3> mStencilParams; ///< compare mask, write mask and reference
        /// Forget the bound state, so the next draw binds everything
        void resetBoundState();
        /// Bind the descriptor set and auto param offsets, if they changed since the last draw
        void bindDescriptorSet(VkCommandBuffer cmdBuffer);
        /// Record the dynamic pipeline state that changed since the last draw
        void setDynamicState(VkCommandBuffer cmdBuffer);

        // clears the pipeline cache
        void clearPipelineCache();

        void initializeVkInstance( void );
        void enumerateDevices();
        uint32 getSelectedDeviceIdx() const;

        void initGraphicsDescriptorSetProfile( void );
        void initComputeDescriptorSetProfile( void );
        void bindStorageBuffers( const GpuProgramParametersPtr& params );
        void setStorageTexture( size_t unit, VulkanTextureGpu* tex, int mipmapLevel );

        VkDescriptorSet getDescriptorSet();
        VkDescriptorSet getComputeDescriptorSet();
        VkPipeline getPipeline();
        VkPipeline getComputePipeline();
    public:
        VulkanRenderSystem();
        ~VulkanRenderSystem();

        void shutdown( void ) override;

        const String &getName( void ) const override;
        void refreshConfig();
        void initConfigOptions() override;
        void setConfigOption( const String &name, const String &value ) override;

        HardwareOcclusionQuery *createHardwareOcclusionQuery( void ) override;

        RenderSystemCapabilities *createRenderSystemCapabilities( void ) const override;

        void resetAllBindings( void );

        VkInstance getVkInstance( void ) const { return mVkInstance; }

        RenderWindow *_createRenderWindow( const String &name, uint32 width, uint32 height,
                                             bool fullScreen, const NameValuePairList *miscParams = 0 ) override;

        void flushUAVs( void );

        void _setTexture( size_t unit, bool enabled, const TexturePtr& texPtr ) override;

        virtual VulkanFrameBufferDescMap &_getFrameBufferDescMap( void ) { return mFrameBufferDescMap; }

        void _beginFrame( void ) override;
        void _endFrame( void ) override;

        void _render( const RenderOperation &op ) override;
        void _dispatchCompute( const Vector3i &workgroupDim ) override;

        void bindGpuProgram(GpuProgram* prg) override;
        void bindGpuProgramParameters( GpuProgramType gptype,
                                               const GpuProgramParametersPtr& params,
                                               uint16 variabilityMask ) override;

        Real getHorizontalTexelOffset( void ) override;
        Real getVerticalTexelOffset( void ) override;
        Real getMinimumDepthInputValue( void ) override;
        Real getMaximumDepthInputValue( void ) override;

        void beginProfileEvent( const String &eventName ) override;
        void endProfileEvent( void ) override;
        void markProfileEvent( const String &event ) override;

        virtual void initGPUProfiling( void );
        virtual void deinitGPUProfiling( void );
        virtual void beginGPUSampleProfile( const String &name, uint32 *hashCache );
        virtual void endGPUSampleProfile( const String &name );

        void executeRenderPassDescriptorDelayedActions( bool officialCall = true );
        void endRenderPassDescriptor();
        /// begins the render pass of mCurrentRenderPassDescriptor
        void beginRenderPass();
        /// runs a clear that no draw has triggered yet
        void flushPendingClear();

        DepthBuffer *_createDepthBufferFor( RenderTarget* renderTarget) override;

        void notifySwapchainDestroyed();

        VulkanDevice *getVulkanDevice() const { return mDevice; }
        void _notifyDeviceStalled();

        void _notifyActiveEncoderEnded();
        void _notifyActiveComputeEnded( void );

        void _setViewport(Viewport *vp) override;
        void _setRenderTarget(RenderTarget *target) override;
        void clearFrameBuffer(unsigned int buffers, const ColourValue& colour = ColourValue::Black,
                              float depth = 1.0f, unsigned short stencil = 0) override;
        void setScissorTest(bool enabled, const Rect& rect = Rect()) override;
        void setStencilState(const StencilState& state) override;
        void _setPolygonMode(PolygonMode level) override;
        void _convertProjectionMatrix(const Matrix4& matrix, Matrix4& dest, bool) override;
        void _setDepthBias(float constantBias, float slopeScaleBias = 0.0f) override;
        void _setDepthBufferParams(bool depthTest, bool depthWrite, CompareFunction depthFunction) override;
        void _setDepthClamp(bool enable) override;
        void _setCullingMode(CullingMode mode) override;
        void _setAlphaRejectSettings(CompareFunction func, unsigned char value, bool alphaToCoverage) override;
        void setColourBlendState(const ColourBlendState& state) override;
        void _setSampler(size_t texUnit, Sampler& s) override;
        MultiRenderTarget * createMultiRenderTarget(const String & name) override { return NULL; }
    };
    /** @} */
    /** @} */
}  // namespace Ogre

#endif
