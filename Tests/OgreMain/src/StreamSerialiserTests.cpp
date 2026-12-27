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
#include <gtest/gtest.h>
#include <limits>
#include "OgreStreamSerialiser.h"
#include "OgreFileSystem.h"
#include "OgreException.h"
#include "OgreVector.h"


using namespace Ogre;

//--------------------------------------------------------------------------
TEST(StreamSerialiserTests,WriteBasic)
{
    FileSystemArchiveFactory factory;
    Archive* arch = factory.createInstance("./", false);
    arch->load();

    String fileName = "testSerialiser.dat";
    Vector3 aTestVector(0.3, 15.2, -12.0);
    String aTestString = "Some text here";
    int aTestValue = 99;
    uint32 chunkID = StreamSerialiser::makeIdentifier("TEST");

    // write the data
    {
        DataStreamPtr stream = arch->create(fileName);

        StreamSerialiser serialiser(stream);

        serialiser.writeChunkBegin(chunkID);

        serialiser.write(&aTestVector);
        serialiser.write(&aTestString);
        serialiser.write(&aTestValue);
        serialiser.writeChunkEnd(chunkID);
    }

    // read it back
    {
        DataStreamPtr stream = arch->open(fileName);

        StreamSerialiser serialiser(stream);

        const StreamSerialiser::Chunk* c = serialiser.readChunkBegin();

        EXPECT_EQ(chunkID, c->id);
        EXPECT_EQ(sizeof(Vector3) + sizeof(int) + aTestString.size() + 4, (size_t)c->length);

        Vector3 inVector;
        String inString;
        int inValue;

        serialiser.read(&inVector);
        serialiser.read(&inString);
        serialiser.read(&inValue);
        serialiser.readChunkEnd(chunkID);
        EXPECT_EQ(0u, serialiser.peekNextChunkID());
        EXPECT_EQ(stream->size(), stream->tell());

        EXPECT_EQ(aTestVector, inVector);
        EXPECT_EQ(aTestString, inString);
        EXPECT_EQ(aTestValue, inValue);
    }

    arch->remove(fileName);

    EXPECT_TRUE(!arch->exists(fileName));

    factory.destroyInstance(arch);
}
//--------------------------------------------------------------------------

TEST(StreamSerialiserTests, PeekRequiresCompleteID)
{
    uint8 bytes[] = {1, 2, 3, 4};
    DataStreamPtr stream(new MemoryDataStream(bytes, sizeof(bytes)));
    StreamSerialiser serialiser(stream, StreamSerialiser::ENDIAN_BIG, false);
    EXPECT_EQ(0x01020304u, serialiser.peekNextChunkID());
    EXPECT_EQ(0u, stream->tell());
    stream->seek(1);
    EXPECT_EQ(0u, serialiser.peekNextChunkID());
    EXPECT_EQ(1u, stream->tell());
}

TEST(MemoryDataStreamTests, SkipAndSeekClampToExtents)
{
    MemoryDataStream stream(64, true, false);
    char buf[16];
    memset(buf, 'A', sizeof(buf));
    stream.write(buf, sizeof(buf));

    // rewinding past the start clamps to the start
    stream.seek(0);
    stream.skip(-100);
    EXPECT_EQ(stream.tell(), 0u);
    EXPECT_EQ(stream.write(buf, sizeof(buf)), sizeof(buf));

    // seeking past the end (including values that would wrap the
    // internal pointer) clamps to the end
    stream.seek(1000000);
    EXPECT_EQ(stream.tell(), 64u);
    EXPECT_TRUE(stream.eof());
    stream.seek(static_cast<size_t>(-50));
    EXPECT_EQ(stream.tell(), 64u);
    EXPECT_TRUE(stream.eof());
    EXPECT_EQ(stream.write(buf, sizeof(buf)), 0u);

    // skipping past the end clamps to the end
    stream.seek(0);
    stream.skip(1000000);
    EXPECT_EQ(stream.tell(), 64u);

    // extreme counts clamp without overflowing the position arithmetic
    stream.seek(16);
    stream.skip(std::numeric_limits<long>::max());
    EXPECT_EQ(stream.tell(), 64u);
    stream.skip(std::numeric_limits<long>::min());
    EXPECT_EQ(stream.tell(), 0u);
}
