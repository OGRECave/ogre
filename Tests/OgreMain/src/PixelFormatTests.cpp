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
#include "PixelFormatTests.h"
#include <cstdlib>
#include <iomanip>
#include "OgreBitwise.h"
#include "OgreException.h"


// Register the test suite

//--------------------------------------------------------------------------
void PixelFormatTests::SetUp()
{    
    mSize = 4096;
    mRandomData = new uint8[mSize];
    mTemp = new uint8[mSize];
    mTemp2 = new uint8[mSize];

    // Generate reproducible random data
    srand(0);
    for(unsigned int x=0; x<(unsigned int)mSize; x++)
        mRandomData[x] = (uint8)rand();
}
//--------------------------------------------------------------------------
void PixelFormatTests::TearDown()
{
    delete [] mRandomData;
    delete [] mTemp;
    delete [] mTemp2;
}
//--------------------------------------------------------------------------
TEST_F(PixelFormatTests,IntegerPackUnpack)
{
    ColourValue src(1./1023, 512./1023, 0, 1./3);

    // naive implementation
    const uint16 ir = static_cast<uint16>( Math::saturate( src.r ) * 1023.0f + 0.5f );
    const uint16 ig = static_cast<uint16>( Math::saturate( src.g ) * 1023.0f + 0.5f );
    const uint16 ib = static_cast<uint16>( Math::saturate( src.b ) * 1023.0f + 0.5f );
    const uint16 ia = static_cast<uint16>( Math::saturate( src.a ) * 3.0f + 0.5f );
    uint32 ref = (ia << 30u) | (ir << 20u) | (ig << 10u) | (ib);

    uint32 packed;
    PixelUtil::packColour(src, PF_A2R10G10B10, &packed);

    EXPECT_EQ(packed, ref);

    ColourValue dst;
    PixelUtil::unpackColour(dst, PF_A2R10G10B10, &packed);

    EXPECT_EQ(src, dst);
}
//--------------------------------------------------------------------------
TEST_F(PixelFormatTests,FloatPackUnpack)
{
    // Float32
    ColourValue src{0.99999f, -0.9999f, 1.49999f, 1.99999f};
    float r,g,b,a;
    PixelUtil::unpackColour(&r, &g, &b, &a, PF_FLOAT32_RGBA, src.ptr());
    EXPECT_EQ(src, ColourValue(r, g, b, a));

    // Float16
    ColourValue  ref{1.0f, -1.0f, 1.5f, 2.0f}; // conversion to float16 should round to nearest
    uint16 data2[4];
    ColourValue  dst;

    PixelUtil::bulkPixelConversion(src.ptr(), PF_FLOAT32_RGBA, data2, PF_FLOAT16_RGBA, 1);
    PixelUtil::bulkPixelConversion(data2, PF_FLOAT16_RGBA, dst.ptr(), PF_FLOAT32_RGBA, 1);

    EXPECT_EQ(dst, ref);
}
//--------------------------------------------------------------------------
TEST_F(PixelFormatTests,FloatGRChannelOrder)
{
    // red is the first channel in memory, as in PF_SHORT_GR and RG16F/RG32F
    ColourValue src(0.25, 0.75, 0, 1);

    float data32[2];
    PixelUtil::packColour(src, PF_FLOAT32_GR, data32);
    EXPECT_EQ(data32[0], 0.25f);
    EXPECT_EQ(data32[1], 0.75f);

    uint16 data16[2];
    PixelUtil::packColour(src, PF_FLOAT16_GR, data16);
    EXPECT_EQ(Bitwise::halfToFloat(data16[0]), 0.25f);
    EXPECT_EQ(Bitwise::halfToFloat(data16[1]), 0.75f);

    ColourValue dst;
    PixelUtil::unpackColour(dst, PF_FLOAT32_GR, data32);
    EXPECT_EQ(dst, src);
    PixelUtil::unpackColour(dst, PF_FLOAT16_GR, data16);
    EXPECT_EQ(dst, src);
}
//--------------------------------------------------------------------------
TEST_F(PixelFormatTests,WideFormatsNotPacked)
{
    // more than 32 bits per pixel, must not be silently skipped
    uint16 data[4] = {};
    ColourValue dst;
    EXPECT_THROW(PixelUtil::packColour(ColourValue::White, PF_R16G16B16A16_SNORM, data), UnimplementedException);
    EXPECT_THROW(PixelUtil::unpackColour(dst, PF_R16G16B16A16_SNORM, data), UnimplementedException);
}
//--------------------------------------------------------------------------
TEST_F(PixelFormatTests,DepthPackUnpack)
{
    // depth formats hold the same data as their colour counterparts
    ColourValue dst;

    uint16 depth16 = 0x8000;
    PixelUtil::unpackColour(dst, PF_DEPTH16, &depth16);
    EXPECT_FLOAT_EQ(dst.r, 32768.0f / 65535);
    PixelUtil::packColour(ColourValue(0.25, 0.25, 0.25), PF_DEPTH16, &depth16);
    EXPECT_EQ(depth16, 0x4000);

    float depth32f = 0.25f;
    PixelUtil::unpackColour(dst, PF_DEPTH32F, &depth32f);
    EXPECT_EQ(dst, ColourValue(0.25, 0.25, 0.25));
    PixelUtil::packColour(ColourValue(0.75, 0.75, 0.75), PF_DEPTH32F, &depth32f);
    EXPECT_EQ(depth32f, 0.75f);

    uint16 src16[2] = {1000, 65535}, dst16[2];
    PixelUtil::bulkPixelConversion(src16, PF_DEPTH16, dst16, PF_L16, 2);
    EXPECT_EQ(dst16[0], src16[0]);
    EXPECT_EQ(dst16[1], src16[1]);

    float src32f[2] = {0.5f, 1.0f}, dst32f[2];
    PixelUtil::bulkPixelConversion(src32f, PF_DEPTH32F, dst32f, PF_FLOAT32_R, 2);
    EXPECT_EQ(dst32f[0], src32f[0]);
    EXPECT_EQ(dst32f[1], src32f[1]);
}
//--------------------------------------------------------------------------
TEST_F(PixelFormatTests,DepthIntegerPackUnpack)
{
    ColourValue dst;

    uint32 depth32 = 0x80000000;
    PixelUtil::unpackColour(dst, PF_DEPTH32, &depth32);
    EXPECT_EQ(dst, ColourValue(0.5, 0.5, 0.5));
    PixelUtil::packColour(ColourValue(0.25, 0.25, 0.25), PF_DEPTH32, &depth32);
    EXPECT_EQ(depth32, 0x40000000u);
    PixelUtil::packColour(ColourValue::White, PF_DEPTH32, &depth32);
    EXPECT_EQ(depth32, 0xFFFFFFFFu);
    PixelUtil::unpackColour(dst, PF_DEPTH32, &depth32);
    EXPECT_EQ(dst, ColourValue::White);

    // depth in the upper 24 bits, as GL_UNSIGNED_INT_24_8; stencil is ignored
    uint32 depth24 = 0x800000AB;
    PixelUtil::unpackColour(dst, PF_DEPTH24_STENCIL8, &depth24);
    EXPECT_FLOAT_EQ(dst.r, 8388608.0f / 16777215);
    EXPECT_EQ(dst.a, 1.0f);
    PixelUtil::packColour(ColourValue(0.25, 0.25, 0.25), PF_DEPTH24_STENCIL8, &depth24);
    EXPECT_EQ(depth24, 0x40000000u);
}
//--------------------------------------------------------------------------
// Pure 32 bit float precision brute force pixel conversion; for comparison
static void naiveBulkPixelConversion(const PixelBox &src, const PixelBox &dst)
{
    uint8 *srcptr = src.data;
    uint8 *dstptr = dst.data;
    size_t srcPixelSize = PixelUtil::getNumElemBytes(src.format);
    size_t dstPixelSize = PixelUtil::getNumElemBytes(dst.format);

    // Calculate pitches+skips in bytes
    unsigned long srcRowSkipBytes = src.getRowSkip()*srcPixelSize;
    unsigned long srcSliceSkipBytes = src.getSliceSkip()*srcPixelSize;

    unsigned long dstRowSkipBytes = dst.getRowSkip()*dstPixelSize;
    unsigned long dstSliceSkipBytes = dst.getSliceSkip()*dstPixelSize;

    // The brute force fallback
    float r,g,b,a;
    for(size_t z=src.front; z<src.back; z++)
    {
        for(size_t y=src.top; y<src.bottom; y++)
        {
            for(size_t x=src.left; x<src.right; x++)
            {
                PixelUtil::unpackColour(&r, &g, &b, &a, src.format, srcptr);
                PixelUtil::packColour(r, g, b, a, dst.format, dstptr);
                srcptr += srcPixelSize;
                dstptr += dstPixelSize;
            }
            srcptr += srcRowSkipBytes;
            dstptr += dstRowSkipBytes;
        }
        srcptr += srcSliceSkipBytes;
        dstptr += dstSliceSkipBytes;
    }
}
//--------------------------------------------------------------------------
void PixelFormatTests::setupBoxes(PixelFormat srcFormat, PixelFormat dstFormat)
{
    unsigned int width = (mSize-4) / PixelUtil::getNumElemBytes(srcFormat);
    unsigned int width2 = (mSize-4) / PixelUtil::getNumElemBytes(dstFormat);
    if(width > width2)
        width = width2;

    mSrc = PixelBox(width, 1, 1, srcFormat, mRandomData);
    mDst1 = PixelBox(width, 1, 1, dstFormat, mTemp);
    mDst2 = PixelBox(width, 1, 1, dstFormat, mTemp2);
}
//--------------------------------------------------------------------------
void PixelFormatTests::testCase(PixelFormat srcFormat, PixelFormat dstFormat)
{
    setupBoxes(srcFormat, dstFormat);
    // Check end of buffer
    unsigned long eob = mDst1.getWidth()*PixelUtil::getNumElemBytes(dstFormat);
    mTemp[eob] = (unsigned char)0x56;
    mTemp[eob+1] = (unsigned char)0x23;

    //std::cerr << "["+PixelUtil::getFormatName(srcFormat)+"->"+PixelUtil::getFormatName(dstFormat)+"]" << " " << eob << std::endl;

    // Do pack/unpacking with both naive and optimized version
    PixelUtil::bulkPixelConversion(mSrc, mDst1);
    naiveBulkPixelConversion(mSrc, mDst2);

    EXPECT_EQ(mTemp[eob], (unsigned char)0x56);
    EXPECT_EQ(mTemp[eob+1], (unsigned char)0x23);

    std::stringstream s;
    int x;
    s << "src=";
    for(x=0; x<16; x++)
        s << std::hex << std::setw(2) << std::setfill('0') << (unsigned int) mRandomData[x];
    s << " dst=";
    for(x=0; x<16; x++)
        s << std::hex << std::setw(2) << std::setfill('0') << (unsigned int) mTemp[x];
    s << " dstRef=";
    for(x=0; x<16; x++)
        s << std::hex << std::setw(2) << std::setfill('0') << (unsigned int) mTemp2[x];
    s << " ";

    // Compare result
    StringStream msg;
    msg << "Conversion mismatch [" << PixelUtil::getFormatName(srcFormat) << 
        "->" << PixelUtil::getFormatName(dstFormat) << "] " << s.str();
    EXPECT_TRUE(memcmp(mDst1.data, mDst2.data, eob) == 0) << msg.str().c_str();
}
//--------------------------------------------------------------------------
TEST_F(PixelFormatTests,BulkConversion)
{
    // Self match
    testCase(PF_A8R8G8B8, PF_A8R8G8B8);

    // Optimized
    testCase(PF_A8R8G8B8,PF_A8B8G8R8);
    testCase(PF_A8R8G8B8,PF_B8G8R8A8);
    testCase(PF_A8R8G8B8,PF_R8G8B8A8);
    testCase(PF_A8B8G8R8,PF_A8R8G8B8);
    testCase(PF_A8B8G8R8,PF_B8G8R8A8);
    testCase(PF_A8B8G8R8,PF_R8G8B8A8);
    testCase(PF_B8G8R8A8,PF_A8R8G8B8);
    testCase(PF_B8G8R8A8,PF_A8B8G8R8);
    testCase(PF_B8G8R8A8,PF_R8G8B8A8);
    testCase(PF_R8G8B8A8,PF_A8R8G8B8);
    testCase(PF_R8G8B8A8,PF_A8B8G8R8);
    testCase(PF_R8G8B8A8,PF_B8G8R8A8);

    testCase(PF_A8B8G8R8, PF_R8);
    testCase(PF_R8, PF_A8B8G8R8);
    testCase(PF_A8R8G8B8, PF_R8);
    testCase(PF_R8, PF_A8R8G8B8);
    testCase(PF_B8G8R8A8, PF_R8);
    testCase(PF_R8, PF_B8G8R8A8);

    testCase(PF_A8B8G8R8, PF_L8);
    testCase(PF_L8, PF_A8B8G8R8);
    testCase(PF_A8R8G8B8, PF_L8);
    testCase(PF_L8, PF_A8R8G8B8);
    testCase(PF_B8G8R8A8, PF_L8);
    testCase(PF_L8, PF_B8G8R8A8);
    testCase(PF_L8, PF_L16);
    testCase(PF_L16, PF_L8);
    testCase(PF_R8G8B8, PF_B8G8R8);
    testCase(PF_B8G8R8, PF_R8G8B8);
    testCase(PF_B8G8R8, PF_R8G8B8);
    testCase(PF_R8G8B8, PF_B8G8R8);
    testCase(PF_R8G8B8, PF_A8R8G8B8);
    testCase(PF_B8G8R8, PF_A8R8G8B8);
    testCase(PF_R8G8B8, PF_A8B8G8R8);
    testCase(PF_B8G8R8, PF_A8B8G8R8);
    testCase(PF_R8G8B8, PF_B8G8R8A8);
    testCase(PF_B8G8R8, PF_B8G8R8A8);
    testCase(PF_A8R8G8B8, PF_R8G8B8);
    testCase(PF_A8R8G8B8, PF_B8G8R8);
    testCase(PF_X8R8G8B8, PF_A8R8G8B8);
    testCase(PF_X8R8G8B8, PF_A8B8G8R8);
    testCase(PF_X8R8G8B8, PF_B8G8R8A8);
    testCase(PF_X8R8G8B8, PF_R8G8B8A8);
    testCase(PF_X8B8G8R8, PF_A8R8G8B8);
    testCase(PF_X8B8G8R8, PF_A8B8G8R8);
    testCase(PF_X8B8G8R8, PF_B8G8R8A8);
    testCase(PF_X8B8G8R8, PF_R8G8B8A8);
}
//--------------------------------------------------------------------------

