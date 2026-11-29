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

#include "OgreVulkanRenderPassDescriptor.h"

#include "OgreVulkanDevice.h"
#include "OgreVulkanRenderSystem.h"
#include "OgreVulkanTextureGpu.h"
#include "OgreVulkanTextureGpuWindow.h"
#include "OgreVulkanWindow.h"

#include "OgreVulkanMappings.h"
#include "OgreVulkanUtils.h"

#include "OgreMath.h"

namespace Ogre
{
    VulkanRenderPassDescriptor::VulkanRenderPassDescriptor( VulkanQueue *graphicsQueue,
                                                            VulkanRenderSystem *renderSystem ) :
        mSharedFboItor( renderSystem->_getFrameBufferDescMap().end() ),
        mTargetWidth( 0u ),
        mTargetHeight( 0u ),
        mQueue( graphicsQueue ),
        mRenderSystem( renderSystem ),
        mPendingClear( 0 )
    {
        memset( mClearValues, 0, sizeof( mClearValues ) );
    }
    //-----------------------------------------------------------------------------------
    VulkanRenderPassDescriptor::~VulkanRenderPassDescriptor() { releaseFbo(); }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::calculateSharedKey( void )
    {
        uint32 hash = FastHash((const char*)mColour, mNumColourEntries * sizeof(mColour[0]));
        hash = HashCombine(hash, mDepth);
        hash = HashCombine(hash, mSlice);

        VulkanFrameBufferDescMap &frameBufferDescMap = mRenderSystem->_getFrameBufferDescMap();
        VulkanFrameBufferDescMap::iterator newItor = frameBufferDescMap.find( hash );

        if( newItor == frameBufferDescMap.end() )
        {
            VulkanFrameBufferDescValue value;
            value.refCount = 0;
            frameBufferDescMap[hash] = value;
            newItor = frameBufferDescMap.find(hash);
        }

        ++newItor->second.refCount;

        releaseFbo();

        mSharedFboItor = newItor;
    }
    //-----------------------------------------------------------------------------------
    VkClearColorValue VulkanRenderPassDescriptor::getClearColour( const ColourValue &clearColour,
                                                                  PixelFormatGpu pixelFormat )
    {
        const bool isInteger = PixelUtil::isInteger( pixelFormat );
        const bool isSigned = false;//PixelUtil::isSigned( pixelFormat );
        VkClearColorValue retVal;
        if( !isInteger )
        {
            for( size_t i = 0u; i < 4u; ++i )
                retVal.float32[i] = static_cast<float>( clearColour[i] );
        }
        else
        {
            if( !isSigned )
            {
                for( size_t i = 0u; i < 4u; ++i )
                    retVal.uint32[i] = static_cast<uint32>( clearColour[i] );
            }
            else
            {
                for( size_t i = 0u; i < 4u; ++i )
                    retVal.int32[i] = static_cast<int32>( clearColour[i] );
            }
        }
        return retVal;
    }
    //-----------------------------------------------------------------------------------
    /**
    @brief VulkanRenderPassDescriptor::setupColourAttachment
        This will setup:
            attachments[currAttachmIdx]
            colourAttachRefs[vkIdx]
            resolveAttachRefs[vkIdx]
            fboDesc.mImageViews[currAttachmIdx]
            fboDesc.mWindowImageViews

        Except mWindowImageViews, all the other variables are *always* written to.
    @param idx [in]
        idx to mColour[idx]
    @param fboDesc [in/out]
    @param attachments [out]
        A pointer to setup VkAttachmentDescription
    @param currAttachmIdx [in/out]
        A value to index attachments[currAttachmIdx]
    @param colourAttachRefs [out]
        A pointer to setup VkAttachmentReference
    @param resolveAttachRefs [out]
        A pointer to setup VkAttachmentReference
    @param vkIdx [in]
        A value to index both colourAttachRefs[vkIdx] & resolveAttachRefs[vkIdx]
        Very often idx == vkIdx except when we skip a colour entry due to being PFG_NULL
    @param resolveTex
        False if we're setting up the main target
        True if we're setting up the resolve target
    */
    void VulkanRenderPassDescriptor::setupColourAttachment(
        const size_t idx, VulkanFrameBufferDescValue &fboDesc, VkAttachmentDescription *attachments,
        uint32 &currAttachmIdx, VkAttachmentReference *colourAttachRefs,
        VkAttachmentReference *resolveAttachRefs, const size_t vkIdx, const bool bResolveTex )
    {
        VulkanTextureGpu* colour = mColour[idx];

        if (!colour->getMsaaTextureName() && bResolveTex)
        {
            // There's no resolve texture to setup
            resolveAttachRefs[vkIdx].attachment = VK_ATTACHMENT_UNUSED;
            resolveAttachRefs[vkIdx].layout = VK_IMAGE_LAYOUT_UNDEFINED;
            return;
        }

        VkImage texName = 0;
        VulkanTextureGpu *texture = colour;

        if( !bResolveTex && texture->getMsaaTextureName())
        {
            texName = texture->getMsaaTextureName();
        }
        else
        {
            texName = texture->getFinalTextureName();
        }

        VkAttachmentDescription &attachment = attachments[currAttachmIdx];
        attachment.format = VulkanMappings::get( texture->getFormat(), texture->isHardwareGammaEnabled() );
        // FSAA 0 means no multisampling as well
        attachment.samples =
            bResolveTex ? VK_SAMPLE_COUNT_1_BIT : VkSampleCountFlagBits(std::max(colour->getFSAA(), 1u));
        attachment.loadOp = bResolveTex ? VK_ATTACHMENT_LOAD_OP_DONT_CARE : VK_ATTACHMENT_LOAD_OP_CLEAR;// TODO colour.loadAction );
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE; // TODO colour.storeAction
        attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        if( !bResolveTex )
        {
            attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; // TODO VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            if (texture->isRenderWindowSpecific() && !texture->isMultisample())
            {
                attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
            }
            else if(!texture->isMultisample())
            {
                attachment.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            }
            else
            {
                attachment.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            }
        }
        else
        {
            attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            if (texture->isRenderWindowSpecific())
                attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
            else
                // the resolved texture is sampled afterwards, like a single sampled one
                attachment.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }

        const uint8 mipLevel = 0;//bResolveTex ? colour.resolveMipLevel : colour.mipLevel;
        //mSlice = bResolveTex ? colour.resolveSlice : colour.slice;

        if( !texture->isRenderWindowSpecific() || ( texture->isMultisample() && !bResolveTex ) )
        {
            fboDesc.mImageViews[currAttachmIdx] = texture->_createView(mipLevel, 1, mSlice, 1u, texName);
        }
        else
        {
            fboDesc.mImageViews[currAttachmIdx] = 0;  // Set to null (will be set later, 1 for each FBO)
            auto textureVulkan = dynamic_cast<VulkanTextureGpuWindow*>(texture);

            OGRE_ASSERT_LOW(fboDesc.mWindowImageViews.empty() && "Only one window can be used as target");
            fboDesc.mWindowImageViews = textureVulkan->getWindow()->getSwapchainImageViews();
        }

        if( bResolveTex )
        {
            resolveAttachRefs[vkIdx].attachment = currAttachmIdx;
            resolveAttachRefs[vkIdx].layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            ++currAttachmIdx;
        }
        else
        {
            colourAttachRefs[vkIdx].attachment = currAttachmIdx;
            colourAttachRefs[vkIdx].layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            ++currAttachmIdx;

            // Now repeat with the resolve texture (if applies)
            setupColourAttachment( idx, fboDesc, attachments, currAttachmIdx, colourAttachRefs,
                                   resolveAttachRefs, vkIdx, true );
        }
    }
    //-----------------------------------------------------------------------------------
    VkImageView VulkanRenderPassDescriptor::setupDepthAttachment( VkAttachmentDescription &attachment )
    {
        attachment.format = VulkanMappings::get( mDepth->getFormat() );
        attachment.samples = VkSampleCountFlagBits(std::max(mDepth->getFSAA(), 1u));
        // the load operations are set per render pass variant, see getRenderPassVariant
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        // a later render pass may load the depth again (e.g. several compositor target passes)
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        if( VulkanMappings::getImageAspect( mDepth->getFormat() ) & VK_IMAGE_ASPECT_STENCIL_BIT )
        {
            attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;
        }
        else
        {
            attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        }

        attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        if(mNumColourEntries == 0)
        {
            // assume depth will be read
            attachment.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
        else
        {
            attachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        }

        VulkanTextureGpu *texture = mDepth;
        VkImage texName =
            texture->getMsaaTextureName() ? texture->getMsaaTextureName() : texture->getFinalTextureName();
        // mSlice is the layer (or cube face) of the render target. The depth buffer of a colour
        // target has a single layer; only a depth target is rendered at that slice.
        const uint16 slice = mNumColourEntries == 0 ? mSlice : 0;
        return texture->_createView(0, 1, slice, 1, texName);
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::setupFbo( VulkanFrameBufferDescValue &fboDesc )
    {
        if( fboDesc.mRenderPass )
            return;  // Already initialized

        uint32 attachmentIdx = 0u;
        uint32 numColourAttachments = 0u;
        uint32 windowAttachmentIdx = std::numeric_limits<uint32>::max();
        bool usesResolveAttachments = false;
        uint32 layers = 1;

        // 1 per MRT
        // 1 per MRT MSAA resolve
        // 1 for Depth buffer
        // 1 for Stencil buffer
        VkAttachmentDescription attachments[OGRE_MAX_MULTIPLE_RENDER_TARGETS * 2u + 2u] = {};

        VkAttachmentReference colourAttachRefs[OGRE_MAX_MULTIPLE_RENDER_TARGETS];
        VkAttachmentReference resolveAttachRefs[OGRE_MAX_MULTIPLE_RENDER_TARGETS];
        VkAttachmentReference depthAttachRef = {};

        for( size_t i = 0; i < mNumColourEntries; ++i )
        {

            if( mColour[i]->getFormat() == PF_UNKNOWN )
                continue;

            if (mColour[i]->getUsage() & TU_TARGET_ALL_LAYERS)
                layers = mColour[i]->getNumLayers();

            OGRE_ASSERT_HIGH( dynamic_cast<VulkanTextureGpu *>( mColour[i] ) );
            VulkanTextureGpu *textureVulkan = static_cast<VulkanTextureGpu *>( mColour[i] );

            if( textureVulkan->isRenderWindowSpecific() )
            {
                windowAttachmentIdx = attachmentIdx;
                // use the resolve texture idx
                if (textureVulkan->getMsaaTextureName())
                    windowAttachmentIdx++;
            }

            if( numColourAttachments == 0 )
                fboDesc.mColourAttachmentIdx = attachmentIdx;
            setupColourAttachment( i, fboDesc, attachments, attachmentIdx, colourAttachRefs,
                                   resolveAttachRefs, numColourAttachments, false );
            if( resolveAttachRefs[numColourAttachments].attachment != VK_ATTACHMENT_UNUSED )
                usesResolveAttachments = true;
            ++numColourAttachments;
        }

        if( mDepth )
        {
            fboDesc.mDepthAttachmentIdx = attachmentIdx;
            fboDesc.mImageViews[attachmentIdx] = setupDepthAttachment( attachments[attachmentIdx] );
            depthAttachRef.attachment = attachmentIdx;
            if(0)// mDepth.readOnly )
                depthAttachRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
            else
                depthAttachRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            ++attachmentIdx;

            if (mDepth->getUsage() & TU_TARGET_ALL_LAYERS)
                layers = mDepth->getNumLayers();
        }

        fboDesc.mNumImageViews = attachmentIdx;

        // Subpass dependencies: they order the layout transitions and load operations after the
        // earlier work on these images, and the later reads after this pass.
        VkAccessFlags attachmentWrites = 0;
        VkAccessFlags attachmentAccess = 0;
        if (numColourAttachments)
        {
            attachmentWrites |= VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
            attachmentAccess |= VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        }
        if (mDepth)
        {
            attachmentWrites |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            attachmentAccess |=
                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        }
        // the textures are also sampled, and written as storage images by compute
        // (_dispatchCompute), in any shader stage
        const VkAccessFlags shaderAccess = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
        const VkPipelineStageFlags supportedStages = mQueue->mOwnerDevice->mSupportedStages;
        const VkPipelineStageFlags attachmentStages =
            VulkanQueue::deriveStageFromTextureAccessFlags(attachmentAccess) & supportedStages;

        VkSubpassDependency* dependencies = fboDesc.mDependencies;
        // Earlier attachment writes, and earlier shader reads and storage writes of these textures
        // (write after read, write after write), including compute.
        // For a window, COLOR_ATTACHMENT_OUTPUT in the source stages chains this dependency to the
        // wait on the image acquire semaphore (which waits at that stage), so the transition from
        // UNDEFINED happens only after the presentation engine is done reading the image.
        dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
        dependencies[0].dstSubpass = 0;
        dependencies[0].srcStageMask =
            VulkanQueue::deriveStageFromTextureAccessFlags(attachmentAccess | shaderAccess) & supportedStages;
        dependencies[0].dstStageMask = attachmentStages;
        dependencies[0].srcAccessMask = attachmentWrites | VK_ACCESS_SHADER_WRITE_BIT;
        dependencies[0].dstAccessMask = attachmentAccess;
        dependencies[0].dependencyFlags = 0;

        // Later uses of the rendered textures: sampling and storage access in any shader stage
        // (including compute), copies (readback, mipmaps)
        const VkAccessFlags laterAccess = shaderAccess | VK_ACCESS_TRANSFER_READ_BIT;
        dependencies[1].srcSubpass = 0;
        dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
        dependencies[1].srcStageMask = attachmentStages;
        dependencies[1].dstStageMask = VulkanQueue::deriveStageFromTextureAccessFlags(laterAccess) & supportedStages;
        dependencies[1].srcAccessMask = attachmentWrites;
        dependencies[1].dstAccessMask = laterAccess;
        dependencies[1].dependencyFlags = 0;

        for (uint32 i = 0; i < 2u; i++)
            OgreAssert(dependencies[i].srcStageMask && dependencies[i].dstStageMask,
                       "subpass dependency without stages");

        memcpy( fboDesc.mAttachmentDescs, attachments, sizeof( attachments ) );
        memcpy( fboDesc.mColourAttachRefs, colourAttachRefs, sizeof( colourAttachRefs ) );
        memcpy( fboDesc.mResolveAttachRefs, resolveAttachRefs, sizeof( resolveAttachRefs ) );
        fboDesc.mDepthAttachRef = depthAttachRef;
        fboDesc.mNumColourAttachments = numColourAttachments;
        fboDesc.mUsesResolveAttachments = usesResolveAttachments;
        fboDesc.mHasDepthAttachment = mDepth != 0;

        // the canonical render pass: pipelines and framebuffers are created with it
        fboDesc.mRenderPass = getRenderPassVariant( LOAD_CLEAR_ALL );

        VkFramebufferCreateInfo fbCreateInfo = {VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        fbCreateInfo.renderPass = fboDesc.mRenderPass;
        fbCreateInfo.attachmentCount = attachmentIdx;
        fbCreateInfo.pAttachments = fboDesc.mImageViews;
        fbCreateInfo.width = mTargetWidth;
        fbCreateInfo.height = mTargetHeight;
        fbCreateInfo.layers = layers;
        fboDesc.mNumLayers = layers;

        const size_t numFramebuffers = std::max<size_t>( fboDesc.mWindowImageViews.size(), 1u );
        fboDesc.mFramebuffers.resize( numFramebuffers );
        for( size_t i = 0u; i < numFramebuffers; ++i )
        {
            if( !fboDesc.mWindowImageViews.empty() )
                fboDesc.mImageViews[windowAttachmentIdx] = fboDesc.mWindowImageViews[i];
            OGRE_VK_CHECK(vkCreateFramebuffer(mQueue->mDevice, &fbCreateInfo, 0, &fboDesc.mFramebuffers[i]));
            if( !fboDesc.mWindowImageViews.empty() )
                fboDesc.mImageViews[windowAttachmentIdx] = 0;
        }
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::releaseFbo( void )
    {
        VulkanFrameBufferDescMap &frameBufferDescMap = mRenderSystem->_getFrameBufferDescMap();
        if( mSharedFboItor != frameBufferDescMap.end() )
        {
            --mSharedFboItor->second.refCount;
            if( !mSharedFboItor->second.refCount )
            {
                destroyFbo( mQueue, mSharedFboItor->second );
                frameBufferDescMap.erase( mSharedFboItor );
            }
            mSharedFboItor = frameBufferDescMap.end();
        }
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::destroyFbo( VulkanQueue *queue,
                                                 VulkanFrameBufferDescValue &fboDesc )
    {
        //VaoManager *vaoManager = queue->getVaoManager();

        {
            FastArray<VkFramebuffer>::const_iterator itor = fboDesc.mFramebuffers.begin();
            FastArray<VkFramebuffer>::const_iterator endt = fboDesc.mFramebuffers.end();
            while( itor != endt )
                vkDestroyFramebuffer( queue->mDevice, *itor++, 0 );
            fboDesc.mFramebuffers.clear();
        }

        for( size_t i = 0u; i < fboDesc.mNumImageViews; ++i )
        {
            if( fboDesc.mImageViews[i] )
            {
                vkDestroyImageView( queue->mDevice, fboDesc.mImageViews[i], 0 );
                fboDesc.mImageViews[i] = 0;
            }
        }
        fboDesc.mNumImageViews = 0u;

        for( auto& rp : fboDesc.mRenderPassVariants )
        {
            if( rp )
                vkDestroyRenderPass( queue->mDevice, rp, 0 );
            rp = 0;
        }
        fboDesc.mRenderPass = 0;
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::entriesModified( bool createFbo )
    {
        calculateSharedKey();

        TextureGpu *anyTargetTexture = 0;
        const uint8 numColourEntries = mNumColourEntries;
        for( int i = 0; i < numColourEntries && !anyTargetTexture; ++i )
            anyTargetTexture = mColour[i];
        if( !anyTargetTexture )
            anyTargetTexture = mDepth;

        mTargetWidth = 0u;
        mTargetHeight = 0u;
        if( anyTargetTexture )
        {
            mTargetWidth = anyTargetTexture->getWidth();
            mTargetHeight = anyTargetTexture->getHeight();
        }

        if( createFbo )
            setupFbo( mSharedFboItor->second );
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::setClearColour( uint8 idx, const ColourValue &clearColour )
    {
        //RenderPassDescriptor::setClearColour( idx, clearColour );

        size_t attachmentIdx = 0u;
        for( size_t i = 0u; i < idx; ++i )
        {
            ++attachmentIdx;
            if (mColour[i]->getMsaaTextureName())
                ++attachmentIdx;
        }

        mClearValues[attachmentIdx].color =
            getClearColour( clearColour, mColour[idx]->getFormat() );
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::setClearDepth( float clearDepth )
    {
        //RenderPassDescriptor::setClearDepth( clearDepth );
        if( mDepth && mSharedFboItor != mRenderSystem->_getFrameBufferDescMap().end() )
        {
            size_t attachmentIdx = mSharedFboItor->second.mNumImageViews - 1u;
            if( mRenderSystem->isReverseDepthBufferEnabled() )
                clearDepth = 1.0f - clearDepth;
            // VUID-VkClearDepthStencilValue-depth-00022: within [0, 1]; this also turns -0.0 into 0.0
            mClearValues[attachmentIdx].depthStencil.depth = std::min( std::max( 0.0f, clearDepth ), 1.0f );
        }
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::setClearStencil( uint32 clearStencil )
    {
        //RenderPassDescriptor::setClearStencil( clearStencil );
        if (mDepth && mSharedFboItor != mRenderSystem->_getFrameBufferDescMap().end())
        {
            size_t attachmentIdx = mSharedFboItor->second.mNumImageViews - 1u;
            mClearValues[attachmentIdx].depthStencil.stencil = clearStencil;
        }
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::setClearColour( const ColourValue &clearColour )
    {
        const size_t numColourEntries = mNumColourEntries;
        size_t attachmentIdx = 0u;
        for( size_t i = 0u; i < numColourEntries; ++i )
        {
            mClearValues[attachmentIdx].color = getClearColour(clearColour, mColour[i]->getFormat());
            ++attachmentIdx;
            if (mColour[i]->getMsaaTextureName())
                ++attachmentIdx;
        }
    }
    VkRenderPass VulkanRenderPassDescriptor::getRenderPass() const
    {
        return mSharedFboItor->second.mRenderPass;
    }
    //-----------------------------------------------------------------------------------
    VkRenderPass VulkanRenderPassDescriptor::getRenderPassVariant(uint32 loadActions)
    {
        VulkanFrameBufferDescValue& fboDesc = mSharedFboItor->second;
        OGRE_ASSERT_LOW(loadActions < VulkanFrameBufferDescValue::NumRenderPassVariants);
        loadActions &= VulkanFrameBufferDescValue::NumRenderPassVariants - 1u;
        VkRenderPass& renderPass = fboDesc.mRenderPassVariants[loadActions];
        if (renderPass)
            return renderPass;

        VkAttachmentDescription attachments[OGRE_MAX_MULTIPLE_RENDER_TARGETS * 2u + 2u];
        memcpy(attachments, fboDesc.mAttachmentDescs, sizeof(attachments));

        // A loaded attachment must be in the layout the previous render pass left it in, which
        // is the final layout (transitionForLoad ensures this). A cleared or discarded one can
        // start from UNDEFINED. The resolve attachments are always overwritten.
        for (uint32 i = 0; i < fboDesc.mNumColourAttachments; ++i)
        {
            VkAttachmentDescription& colour = attachments[fboDesc.mColourAttachRefs[i].attachment];
            if (loadActions & LOAD_CLEAR_COLOUR)
            {
                colour.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
                colour.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            }
            else if (loadActions & LOAD_DISCARD_COLOUR)
            {
                colour.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
                colour.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            }
            else
            {
                colour.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
                colour.initialLayout = colour.finalLayout;
            }
        }

        if (fboDesc.mHasDepthAttachment)
        {
            VkAttachmentDescription& depth = attachments[fboDesc.mDepthAttachmentIdx];
            bool loadDepth, loadStencil;
            getDepthLoads(loadActions, loadDepth, loadStencil);
            depth.loadOp = loadDepth ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
            if (hasStencil())
                depth.stencilLoadOp = loadStencil ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
            depth.initialLayout = (loadDepth || loadStencil) ? depth.finalLayout : VK_IMAGE_LAYOUT_UNDEFINED;
        }

        VkSubpassDescription subpass = {VK_PIPELINE_BIND_POINT_GRAPHICS};
        subpass.colorAttachmentCount = fboDesc.mNumColourAttachments;
        subpass.pColorAttachments = fboDesc.mColourAttachRefs;
        subpass.pResolveAttachments = fboDesc.mUsesResolveAttachments ? fboDesc.mResolveAttachRefs : 0;
        subpass.pDepthStencilAttachment = fboDesc.mHasDepthAttachment ? &fboDesc.mDepthAttachRef : 0;

        VkRenderPassCreateInfo renderPassCreateInfo = {VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        renderPassCreateInfo.attachmentCount = fboDesc.mNumImageViews;
        renderPassCreateInfo.pAttachments = attachments;
        renderPassCreateInfo.subpassCount = 1u;
        renderPassCreateInfo.pSubpasses = &subpass;
        renderPassCreateInfo.dependencyCount = 2u;
        renderPassCreateInfo.pDependencies = fboDesc.mDependencies;

        OGRE_VK_CHECK(vkCreateRenderPass(mQueue->mDevice, &renderPassCreateInfo, 0, &renderPass));
        return renderPass;
    }
    //-----------------------------------------------------------------------------------
    bool VulkanRenderPassDescriptor::hasStencil() const
    {
        return mDepth && (VulkanMappings::getImageAspect(mDepth->getFormat()) & VK_IMAGE_ASPECT_STENCIL_BIT);
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::getDepthLoads(uint32 loadActions, bool& loadDepth, bool& loadStencil) const
    {
        loadDepth = !(loadActions & LOAD_CLEAR_DEPTH);
        loadStencil = hasStencil() && !(loadActions & LOAD_CLEAR_STENCIL);
    }
    //-----------------------------------------------------------------------------------
    /// The stages and accesses that may have used an image in the given layout
    /// The stages that may have used an image in the given layout, and its writes there
    static void getLayoutUse(VkImageLayout layout, VkPipelineStageFlags supportedStages,
                             VkPipelineStageFlags& stages, VkAccessFlags& writes)
    {
        VkAccessFlags access;
        switch (layout)
        {
        case VK_IMAGE_LAYOUT_UNDEFINED:
            stages = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
            writes = 0;
            return;
        case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
            // sampled in any shader stage, including compute
            access = VK_ACCESS_SHADER_READ_BIT;
            break;
        case VK_IMAGE_LAYOUT_GENERAL:
            // a storage image of compute
            access = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
            break;
        case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
            access = VK_ACCESS_TRANSFER_READ_BIT;
            break;
        case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
            access = VK_ACCESS_TRANSFER_WRITE_BIT;
            break;
        case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
            access = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
            break;
        case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
            access = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            break;
        default:
            stages = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
            writes = VK_ACCESS_MEMORY_WRITE_BIT;
            return;
        }
        stages = VulkanQueue::deriveStageFromTextureAccessFlags(access) & supportedStages;
        // a read only needs the transition to wait for it, without making memory available
        writes = access & (VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT |
                           VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::transitionForLoad(uint32 loadActions)
    {
        // A loaded attachment must be in its final layout (see getRenderPassVariant). This is
        // what the previous render pass left it in, except on its first use or after a copy
        // (textures start in SHADER_READ_ONLY_OPTIMAL or DEPTH_STENCIL_ATTACHMENT_OPTIMAL).
        const VulkanFrameBufferDescValue& fboDesc = mSharedFboItor->second;
        VulkanTextureGpu* textures[2] = {0, 0};
        VkImageLayout layouts[2];
        VkPipelineStageFlags dstStages[2];
        VkAccessFlags dstAccess[2];
        if (!(loadActions & (LOAD_CLEAR_COLOUR | LOAD_DISCARD_COLOUR)) &&
            fboDesc.mColourAttachmentIdx < fboDesc.mNumImageViews && !mColour[0]->isRenderWindowSpecific() &&
            !mColour[0]->getMsaaTextureName())
        {
            textures[0] = mColour[0];
            layouts[0] = fboDesc.mAttachmentDescs[fboDesc.mColourAttachmentIdx].finalLayout;
            dstStages[0] = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            dstAccess[0] = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        }
        bool loadDepth, loadStencil;
        getDepthLoads(loadActions, loadDepth, loadStencil);
        if (fboDesc.mHasDepthAttachment && !mDepth->getMsaaTextureName() && (loadDepth || loadStencil))
        {
            textures[1] = mDepth;
            layouts[1] = fboDesc.mAttachmentDescs[fboDesc.mDepthAttachmentIdx].finalLayout;
            dstStages[1] = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            dstAccess[1] =
                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        }

        for (int i = 0; i < 2; ++i)
        {
            if (!textures[i] || textures[i]->mCurrLayout == layouts[i])
                continue;
            VkPipelineStageFlags srcStages;
            VkImageMemoryBarrier barrier = textures[i]->getImageMemoryBarrier();
            barrier.oldLayout = textures[i]->mCurrLayout;
            barrier.newLayout = layouts[i];
            getLayoutUse(barrier.oldLayout, mQueue->mOwnerDevice->mSupportedStages, srcStages,
                         barrier.srcAccessMask);
            barrier.dstAccessMask = dstAccess[i];
            vkCmdPipelineBarrier(mQueue->mCurrentCmdBuffer, srcStages, dstStages[i], 0, 0, 0, 0, 0, 1u,
                                 &barrier);
            textures[i]->mCurrLayout = layouts[i];
            textures[i]->mNextLayout = layouts[i];
        }
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::addPendingClear(uint32 buffers)
    {
        if (buffers & FBT_COLOUR)
            mPendingClear |= LOAD_CLEAR_COLOUR;
        if (buffers & FBT_DEPTH)
            mPendingClear |= LOAD_CLEAR_DEPTH;
        if (buffers & FBT_STENCIL)
            mPendingClear |= LOAD_CLEAR_STENCIL;
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::clearAttachments(uint32 buffers, const VkRect2D& rect)
    {
        const VulkanFrameBufferDescValue& fboDesc = mSharedFboItor->second;
        VkClearAttachment clears[OGRE_MAX_MULTIPLE_RENDER_TARGETS + 1u];
        uint32 numClears = 0;
        if (buffers & FBT_COLOUR)
        {
            for (uint32 i = 0; i < fboDesc.mNumColourAttachments; ++i)
            {
                clears[numClears].aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                clears[numClears].colorAttachment = i;
                clears[numClears].clearValue = mClearValues[fboDesc.mColourAttachRefs[i].attachment];
                ++numClears;
            }
        }
        if (fboDesc.mHasDepthAttachment)
        {
            const VkImageAspectFlags formatAspects = VulkanMappings::getImageAspect(mDepth->getFormat());
            VkImageAspectFlags aspects = 0;
            if (buffers & FBT_DEPTH)
                aspects |= VK_IMAGE_ASPECT_DEPTH_BIT;
            if (buffers & FBT_STENCIL)
                aspects |= VK_IMAGE_ASPECT_STENCIL_BIT;
            aspects &= formatAspects;
            if (aspects)
            {
                clears[numClears].aspectMask = aspects;
                clears[numClears].colorAttachment = 0;
                clears[numClears].clearValue = mClearValues[fboDesc.mDepthAttachmentIdx];
                ++numClears;
            }
        }

        // unlike glScissor, the rectangle is not clipped: it must lie inside the render area
        // (the whole target)
        const int32 x0 = Math::Clamp<int32>(rect.offset.x, 0, int32(mTargetWidth));
        const int32 y0 = Math::Clamp<int32>(rect.offset.y, 0, int32(mTargetHeight));
        const int32 x1 = Math::Clamp<int32>(rect.offset.x + int32(rect.extent.width), x0, int32(mTargetWidth));
        const int32 y1 = Math::Clamp<int32>(rect.offset.y + int32(rect.extent.height), y0, int32(mTargetHeight));
        if (!numClears || x1 == x0 || y1 == y0)
            return;

        // all layers of a layered target (TU_TARGET_ALL_LAYERS), like the load operations
        VkClearRect clearRect = {{{x0, y0}, {uint32(x1 - x0), uint32(y1 - y0)}}, 0u, fboDesc.mNumLayers};
        vkCmdClearAttachments(mQueue->mCurrentCmdBuffer, numClears, clears, 1u, &clearRect);
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::performLoadActions()
    {
        VkCommandBuffer cmdBuffer = mQueue->mCurrentCmdBuffer;

        const VulkanFrameBufferDescValue &fboDesc = mSharedFboItor->second;

        size_t fboIdx = 0u;
        if( !fboDesc.mWindowImageViews.empty() )
        {
            VulkanTextureGpuWindow* textureVulkan = static_cast<VulkanTextureGpuWindow*>(mColour[0]);
            fboIdx = textureVulkan->getCurrentImageIdx();

            VkSemaphore semaphore = textureVulkan->getImageAcquiredSemaphore();
            if( semaphore )
            {
                // We cannot start executing color attachment commands until the semaphore says so
                mQueue->addWindowToWaitFor( semaphore );
                // first use of the image in this frame: its contents are undefined
                if( !( mPendingClear & LOAD_CLEAR_COLOUR ) )
                    mPendingClear |= LOAD_DISCARD_COLOUR;
            }
        }

        const uint32 loadActions = mPendingClear;
        mPendingClear = 0;
        transitionForLoad( loadActions );

        VkRenderPassBeginInfo passBeginInfo = {VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        passBeginInfo.renderPass = getRenderPassVariant( loadActions );
        passBeginInfo.framebuffer = fboDesc.mFramebuffers[fboIdx];
        passBeginInfo.renderArea.offset.x = 0;
        passBeginInfo.renderArea.offset.y = 0;
        passBeginInfo.renderArea.extent.width = mTargetWidth;
        passBeginInfo.renderArea.extent.height = mTargetHeight;
        passBeginInfo.clearValueCount = sizeof( mClearValues ) / sizeof( mClearValues[0] );
        passBeginInfo.pClearValues = mClearValues;

        vkCmdBeginRenderPass( cmdBuffer, &passBeginInfo, VK_SUBPASS_CONTENTS_INLINE );
    }
    //-----------------------------------------------------------------------------------
    void VulkanRenderPassDescriptor::performStoreActions()
    {
        if( mQueue->getEncoderState() != VulkanQueue::EncoderGraphicsOpen )
            return;

        vkCmdEndRenderPass( mQueue->mCurrentCmdBuffer );

        const VulkanFrameBufferDescValue &fboDesc = mSharedFboItor->second;
        if( fboDesc.mColourAttachmentIdx < fboDesc.mNumImageViews && !mColour[0]->isRenderWindowSpecific() )
        {
            // with an MSAA surface, the texture is the resolve attachment
            const uint32 idx = mColour[0]->getMsaaTextureName() ? fboDesc.mResolveAttachRefs[0].attachment
                                                                : fboDesc.mColourAttachmentIdx;
            const auto layout = fboDesc.mAttachmentDescs[idx].finalLayout;
            mColour[0]->mCurrLayout = layout;
            mColour[0]->mNextLayout = layout;
        }
        if( fboDesc.mHasDepthAttachment && !mDepth->getMsaaTextureName() )
        {
            const auto layout = fboDesc.mAttachmentDescs[fboDesc.mDepthAttachmentIdx].finalLayout;
            mDepth->mCurrLayout = layout;
            mDepth->mNextLayout = layout;
        }

        // End (if exists) the render command encoder tied to this RenderPassDesc.
        // Another encoder will have to be created, and don't let ours linger
        // since mCurrentRenderPassDescriptor probably doesn't even point to 'this'
        mQueue->endAllEncoders( false );
    }
    //-----------------------------------------------------------------------------------
    //-----------------------------------------------------------------------------------
    //-----------------------------------------------------------------------------------
    VulkanFrameBufferDescValue::VulkanFrameBufferDescValue() :
        refCount( 0u ),
        mNumImageViews( 0u ),
        mRenderPass( 0 ),
        mDepthAttachRef(),
        mNumColourAttachments( 0u ),
        mUsesResolveAttachments( false ),
        mHasDepthAttachment( false ),
        mColourAttachmentIdx( std::numeric_limits<uint32>::max() ),
        mDepthAttachmentIdx( std::numeric_limits<uint32>::max() ),
        mNumLayers( 1u )
    {
        memset( mImageViews, 0, sizeof( mImageViews ) );
        memset( mAttachmentDescs, 0, sizeof( mAttachmentDescs ) );
        memset( mDependencies, 0, sizeof( mDependencies ) );
        memset( mRenderPassVariants, 0, sizeof( mRenderPassVariants ) );
    }
}  // namespace Ogre
