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
#include "OgreStableHeaders.h"

#if OGRE_NO_ZIP_ARCHIVE == 0
#define MINIZ_NO_STDIO
#include <miniz.h>
#include "OgreFileSystemUtil.h"

namespace Ogre {
namespace {
    /// mz_zip_reader_init read callback, backed by an Ogre DataStream
    static size_t readZipStream(void* opaque, mz_uint64 fileOfs, void* buf, size_t n)
    {
        auto* stream = static_cast<DataStream*>(opaque);
        // offsets come from the archive and may point outside of it, e.g. a
        // zip64 local header offset that was never validated
        if (fileOfs >= stream->size())
            return 0;
        stream->seek(static_cast<size_t>(fileOfs));
        return stream->read(buf, n);
    }

    /// Maximum uncompressed size of a single zip entry in bytes.
    /// Can be overridden with the OGRE_ZIP_MAX_ENTRY_SIZE environment variable.
    static size_t getMaxZipEntrySize()
    {
        const size_t defaultSize = size_t(512) << 20; // 512 MiB
#if OGRE_PLATFORM != OGRE_PLATFORM_WINRT
        if (const char* val = getenv("OGRE_ZIP_MAX_ENTRY_SIZE"))
            return StringConverter::parseSizeT(val, defaultSize);
#endif
        return defaultSize;
    }

    class ZipArchive : public Archive
    {
    protected:
        /// Handle to root zip file
        mutable mz_zip_archive mZipArchive;
        DataStreamPtr mStream;
        /// File list, cached because the central directory is only scanned here
        FileInfoList mFileList;
        OGRE_AUTO_MUTEX;
    public:
        ZipArchive(const String& name, const String& archType, const uint8* externBuf = 0, size_t externBufSz = 0);
        ~ZipArchive();
        /// @copydoc Archive::isCaseSensitive
        bool isCaseSensitive(void) const override { return OGRE_RESOURCEMANAGER_STRICT != 0; }

        /// @copydoc Archive::load
        void load() override;
        /// @copydoc Archive::unload
        void unload() final override;

        /// @copydoc Archive::open
        DataStreamPtr open(const String& filename, bool readOnly = true) const override;

        /// @copydoc Archive::create
        DataStreamPtr create(const String& filename) override;

        /// @copydoc Archive::remove
        void remove(const String& filename) override;

        /// @copydoc Archive::list
        StringVectorPtr list(bool recursive = true, bool dirs = false) const override;

        /// @copydoc Archive::listFileInfo
        FileInfoListPtr listFileInfo(bool recursive = true, bool dirs = false) const override;

        /// @copydoc Archive::find
        StringVectorPtr find(const String& pattern, bool recursive = true,
            bool dirs = false) const override;

        /// @copydoc Archive::findFileInfo
        FileInfoListPtr findFileInfo(const String& pattern, bool recursive = true,
            bool dirs = false) const override;

        /// @copydoc Archive::exists
        bool exists(const String& filename) const override;

        /// @copydoc Archive::getModifiedTime
        time_t getModifiedTime(const String& filename) const override;
    };
}
    //-----------------------------------------------------------------------
    ZipArchive::ZipArchive(const String& name, const String& archType, const uint8* externBuf, size_t externBufSz)
        : Archive(name, archType), mZipArchive()
    {
        if(externBuf)
            mStream.reset(new MemoryDataStream(const_cast<uint8*>(externBuf), externBufSz));
    }
    //-----------------------------------------------------------------------
    ZipArchive::~ZipArchive()
    {
        unload();
    }
    //-----------------------------------------------------------------------
    void ZipArchive::load()
    {
        OGRE_LOCK_AUTO_MUTEX;
        if (!mZipArchive.m_pState)
        {
            if(!mStream)
                mStream = _openFileStream(mName, std::ios::binary);

            mZipArchive.m_pRead = readZipStream;
            mZipArchive.m_pIO_opaque = mStream.get();

            if (!mz_zip_reader_init(&mZipArchive, mStream->size(), 0))
                OGRE_EXCEPT(Exception::ERR_INVALIDPARAMS,
                            "could not open zip archive " + mName + ": " +
                                mz_zip_get_error_string(mz_zip_get_last_error(&mZipArchive)));

            // Cache names
            mz_uint n = mz_zip_reader_get_num_files(&mZipArchive);
            // ZIP filenames are length prefixed by a 16 bit field
            std::vector<char> nameBuf(MZ_UINT16_MAX + 1);
            for (mz_uint i = 0; i < n; ++i)
            {
                mz_zip_archive_file_stat stat;
                if (!mz_zip_reader_file_stat(&mZipArchive, i, &stat))
                    OGRE_EXCEPT(Exception::ERR_INVALIDPARAMS,
                                "corrupt zip archive " + mName + ": " +
                                    mz_zip_get_error_string(mz_zip_get_last_error(&mZipArchive)));

                if (!mz_zip_reader_get_filename(&mZipArchive, i, nameBuf.data(), nameBuf.size()))
                    OGRE_EXCEPT(Exception::ERR_INVALIDPARAMS,
                                "corrupt zip archive " + mName + ": " +
                                    mz_zip_get_error_string(mz_zip_get_last_error(&mZipArchive)));

                FileInfo info;
                info.archive = this;
                info.filename = nameBuf.data();
                // Get basename / path
                StringUtil::splitFilename(info.filename, info.basename, info.path);

                // Get sizes
                info.uncompressedSize = stat.m_uncomp_size;
                info.compressedSize = stat.m_comp_size;

                // miniz also honours the DOS directory attribute, but zip directories
                // are the entries whose name ends in '/', which is what we strip below
                if (!info.filename.empty() && info.filename.back() == '/')
                {
                    info.filename = info.filename.substr(0, info.filename.length() - 1);
                    StringUtil::splitFilename(info.filename, info.basename, info.path);
                    // Set compressed size to -1 for folders; anyway nobody will check
                    // the compressed size of a folder, and if he does, its useless anyway
                    info.compressedSize = size_t(-1);
                }
#if !OGRE_RESOURCEMANAGER_STRICT
                else
                {
                    info.filename = info.basename;
                }
#endif
                mFileList.push_back(info);
            }
        }
    }
    //-----------------------------------------------------------------------
    void ZipArchive::unload()
    {
        OGRE_LOCK_AUTO_MUTEX;
        if (mZipArchive.m_pState)
        {
            mz_zip_reader_end(&mZipArchive);
            mFileList.clear();
            mStream.reset();
        }
    
    }
    //-----------------------------------------------------------------------
    DataStreamPtr ZipArchive::open(const String& filename, bool readOnly) const
    {
        // zip is not threadsafe
        OGRE_LOCK_AUTO_MUTEX;
        String lookUpFileName = filename;
        mz_uint32 entryIndex = 0;

#if OGRE_RESOURCEMANAGER_STRICT
        bool open = mz_zip_reader_locate_file_v2(&mZipArchive, lookUpFileName.c_str(), NULL,
                                                 MZ_ZIP_FLAG_CASE_SENSITIVE, &entryIndex);
#else
        bool open = mz_zip_reader_locate_file_v2(&mZipArchive, lookUpFileName.c_str(), NULL, 0, &entryIndex);
        if (!open) // Try if we find the file
        {
            String basename, path;
            StringUtil::splitFilename(lookUpFileName, basename, path);
            const FileInfoListPtr fileNfo = findFileInfo(basename, true);
            if (fileNfo->size() == 1) // If there are more files with the same do not open anyone
            {
                Ogre::FileInfo info = fileNfo->at(0);
                lookUpFileName = info.path + info.basename;
                open = mz_zip_reader_locate_file_v2(&mZipArchive, lookUpFileName.c_str(), NULL, 0, &entryIndex);
            }
        }
#endif

        if (!open)
        {
            OGRE_EXCEPT(Exception::ERR_FILE_NOT_FOUND,
                        "could not open '" + lookUpFileName + "' in archive '" + mName + "'");
        }

        mz_zip_archive_file_stat stat;
        if (!mz_zip_reader_file_stat(&mZipArchive, entryIndex, &stat))
        {
            OGRE_EXCEPT(Exception::ERR_FILE_NOT_FOUND,
                        "could not read '" + lookUpFileName + "' in archive '" + mName + "': " +
                            mz_zip_get_error_string(mz_zip_get_last_error(&mZipArchive)));
        }

        const size_t maxEntrySize = getMaxZipEntrySize();
        if (stat.m_uncomp_size > maxEntrySize)
        {
            OGRE_EXCEPT(Exception::ERR_INVALIDPARAMS,
                        "zip entry exceeds maximum uncompressed size of " +
                            StringConverter::toString(maxEntrySize) + " bytes: '" + lookUpFileName +
                            "' in archive '" + mName + "'");
        }

        // Construct & return stream
        size_t entrySize = stat.m_uncomp_size;
        size_t compSize  = stat.m_comp_size;
        if ((entrySize > 0 && compSize == 0) || compSize > mStream->size())
        {
            OGRE_EXCEPT(Exception::ERR_INVALIDPARAMS,
                        "zip entry has invalid compressed size: '" + lookUpFileName +
                            "' in archive '" + mName + "'");
        }
        auto ret = std::make_shared<MemoryDataStream>(lookUpFileName, entrySize, true, true);

        if (!mz_zip_reader_extract_to_mem_no_alloc(&mZipArchive, entryIndex, ret->getPtr(), ret->size(), 0,
                                                   NULL, 0))
        {
            OGRE_EXCEPT(Exception::ERR_FILE_NOT_FOUND,
                        "could not read '" + lookUpFileName + "' in archive '" + mName + "'");
        }

        return ret;
    }
    //---------------------------------------------------------------------
    DataStreamPtr ZipArchive::create(const String& filename)
    {
        OGRE_EXCEPT(Exception::ERR_NOT_IMPLEMENTED, "Modification of zipped archives is not implemented");
    }
    //---------------------------------------------------------------------
    void ZipArchive::remove(const String& filename)
    {
        OGRE_EXCEPT(Exception::ERR_NOT_IMPLEMENTED, "Modification of zipped archives is not implemented");
    }
    //-----------------------------------------------------------------------
    StringVectorPtr ZipArchive::list(bool recursive, bool dirs) const
    {
        OGRE_LOCK_AUTO_MUTEX;
        auto ret = std::make_shared<StringVector>();

        for (auto& f : mFileList)
            if ((dirs == (f.compressedSize == size_t (-1))) &&
                (recursive || f.path.empty()))
                ret->push_back(f.filename);

        return ret;
    }
    //-----------------------------------------------------------------------
    FileInfoListPtr ZipArchive::listFileInfo(bool recursive, bool dirs) const
    {
        OGRE_LOCK_AUTO_MUTEX;
        auto ret = std::make_shared<FileInfoList>();
        for (auto& f : mFileList)
            if ((dirs == (f.compressedSize == size_t (-1))) &&
                (recursive || f.path.empty()))
                ret->push_back(f);

        return ret;
    }
    //-----------------------------------------------------------------------
    StringVectorPtr ZipArchive::find(const String& pattern, bool recursive, bool dirs) const
    {
        OGRE_LOCK_AUTO_MUTEX;
        auto ret = std::make_shared<StringVector>();
        // If pattern contains a directory name, do a full match
        bool full_match = (pattern.find ('/') != String::npos) ||
                          (pattern.find ('\\') != String::npos);
        // this "flattens" the zip, so "*txt" will find all txt files, even in subdirs
        bool wildCard = pattern.find('*') != String::npos;
            
        for (auto& f : mFileList)
            if ((dirs == (f.compressedSize == size_t (-1))) &&
                (recursive || full_match || wildCard || f.path.empty()))
                // Check basename matches pattern
                if (StringUtil::match(full_match ? f.filename : f.basename, pattern, isCaseSensitive()))
                    ret->push_back(f.filename);

        return ret;
    }
    //-----------------------------------------------------------------------
    FileInfoListPtr ZipArchive::findFileInfo(const String& pattern, 
        bool recursive, bool dirs) const
    {
        OGRE_LOCK_AUTO_MUTEX;
        auto ret = std::make_shared<FileInfoList>();
        // If pattern contains a directory name, do a full match
        bool full_match = (pattern.find ('/') != String::npos) ||
                          (pattern.find ('\\') != String::npos);
        // this "flattens" the zip, so "*txt" will find all txt files, even in subdirs
        bool wildCard = pattern.find('*') != String::npos;

        for (auto& f : mFileList)
            if ((dirs == (f.compressedSize == size_t (-1))) &&
                (recursive || full_match || wildCard || f.path.empty()))
                // Check name matches pattern
                if (StringUtil::match(full_match ? f.filename : f.basename, pattern, isCaseSensitive()))
                    ret->push_back(f);

        return ret;
    }
    //-----------------------------------------------------------------------
    bool ZipArchive::exists(const String& filename) const
    {       
        OGRE_LOCK_AUTO_MUTEX;
        String cleanName = filename;
#if !OGRE_RESOURCEMANAGER_STRICT
        if(filename.rfind('/') != String::npos)
        {
            StringVector tokens = StringUtil::split(filename, "/");
            cleanName = tokens[tokens.size() - 1];
        }
#endif

        return std::find_if(mFileList.begin(), mFileList.end(), [&cleanName](const Ogre::FileInfo& fi) {
                   return fi.filename == cleanName;
               }) != mFileList.end();
    }
    //---------------------------------------------------------------------
    time_t ZipArchive::getModifiedTime(const String& filename) const
    {
        // Zziplib doesn't yet support getting the modification time of individual files
        // so just check the mod time of the zip itself
        return FileSystemUtil::getFileModifiedTime(mName);
    }
    //-----------------------------------------------------------------------
    //  ZipArchiveFactory
    //-----------------------------------------------------------------------
    Archive *ZipArchiveFactory::createInstance( const String& name, bool readOnly )
    {
        if(!readOnly)
            return NULL;

        return OGRE_NEW ZipArchive(name, getType());
    }
    //-----------------------------------------------------------------------
    const String& ZipArchiveFactory::getType(void) const
    {
        static String name = "Zip";
        return name;
    }
    //-----------------------------------------------------------------------
    //-----------------------------------------------------------------------
    //  EmbeddedZipArchiveFactory
    //-----------------------------------------------------------------------
    //-----------------------------------------------------------------------
    /// a struct to hold embedded file data
    struct EmbeddedFileData
    {
        const uint8 * fileData;
        size_t fileSize;
        size_t curPos;
        bool isFileOpened;
        EmbeddedZipArchiveFactory::DecryptEmbeddedZipFileFunc decryptFunc;
    };
    //-----------------------------------------------------------------------
    /// A type for a map between the file names to file index
    typedef std::map<String, EmbeddedFileData> EmbbedFileDataList;

    namespace {
    /// A static list to store the embedded files data
    EmbbedFileDataList *gEmbeddedFileDataList;
    } // namespace {
    //-----------------------------------------------------------------------
    EmbeddedZipArchiveFactory::EmbeddedZipArchiveFactory() {}
    EmbeddedZipArchiveFactory::~EmbeddedZipArchiveFactory() {}
    //-----------------------------------------------------------------------
    Archive *EmbeddedZipArchiveFactory::createInstance( const String& name, bool readOnly )
    {
        auto it = gEmbeddedFileDataList->find(name);
        if(it == gEmbeddedFileDataList->end())
            return NULL;

        // TODO: decryptFunc

        return new ZipArchive(name, getType(), it->second.fileData, it->second.fileSize);
    }
    void EmbeddedZipArchiveFactory::destroyInstance(Archive* ptr)
    {
        removeEmbbeddedFile(ptr->getName());
        ZipArchiveFactory::destroyInstance(ptr);
    }
    //-----------------------------------------------------------------------
    const String& EmbeddedZipArchiveFactory::getType(void) const
    {
        static String name = "EmbeddedZip";
        return name;
    }
    //-----------------------------------------------------------------------
    void EmbeddedZipArchiveFactory::addEmbbeddedFile(const String& name, const uint8 * fileData, 
                                        size_t fileSize, DecryptEmbeddedZipFileFunc decryptFunc)
    {
        static bool needToInit = true;
        if(needToInit)
        {
            needToInit = false;

            // we can't be sure when global variables get initialized
            // meaning it is possible our list has not been init when this
            // function is being called. The solution is to use local
            // static members in this function an init the pointers for the
            // global here. We know for use that the local static variables
            // are create in this stage.
            static EmbbedFileDataList sEmbbedFileDataList;
            gEmbeddedFileDataList = &sEmbbedFileDataList;
        }

        EmbeddedFileData newEmbeddedFileData;
        newEmbeddedFileData.curPos = 0;
        newEmbeddedFileData.isFileOpened = false;
        newEmbeddedFileData.fileData = fileData;
        newEmbeddedFileData.fileSize = fileSize;
        newEmbeddedFileData.decryptFunc = decryptFunc;
        gEmbeddedFileDataList->emplace(name, newEmbeddedFileData);
    }
    //-----------------------------------------------------------------------
    void EmbeddedZipArchiveFactory::removeEmbbeddedFile( const String& name )
    {
        gEmbeddedFileDataList->erase(name);
    }
}

#endif
