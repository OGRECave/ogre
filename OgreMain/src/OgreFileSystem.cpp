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

#include <sys/stat.h>

#if OGRE_PLATFORM == OGRE_PLATFORM_LINUX || OGRE_PLATFORM == OGRE_PLATFORM_APPLE || \
    OGRE_PLATFORM == OGRE_PLATFORM_APPLE_IOS || \
    OGRE_PLATFORM == OGRE_PLATFORM_ANDROID || \
    OGRE_PLATFORM == OGRE_PLATFORM_EMSCRIPTEN
#   include "OgreSearchOps.h"
#endif

#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32 || OGRE_PLATFORM == OGRE_PLATFORM_WINRT
#  define WIN32_LEAN_AND_MEAN
#  if !defined(NOMINMAX) && defined(_MSC_VER)
#   define NOMINMAX // required to stop windows.h messing up std::min
#  endif
#  include <windows.h>
#  include <direct.h>
#  include <io.h>
#endif

#include "OgreFileSystemLayer.h"
#include "OgreFileSystemUtil.h"

namespace Ogre {

namespace {
    /** Specialisation of the Archive class to allow reading of files from
        filesystem folders / directories.
    */
    class FileSystemArchive : public Archive
    {
    protected:
        /** Utility method to retrieve all files in a directory matching pattern.
        @param pattern
            File pattern.
        @param recursive
            Whether to cascade down directories.
        @param dirs
            Set to @c true if you want the directories to be listed instead of files.
        @param simpleList
            Populated if retrieving a simple list.
        @param detailList
            Populated if retrieving a detailed list.
        */
        void findFiles(const String& pattern, bool recursive, bool dirs,
            StringVector* simpleList, FileInfoList* detailList) const;

        OGRE_AUTO_MUTEX;
    public:
        FileSystemArchive(const String& name, const String& archType, bool readOnly );
        ~FileSystemArchive();

        /// @copydoc Archive::isCaseSensitive
        bool isCaseSensitive(void) const override;

        /// @copydoc Archive::load
        void load() override;
        /// @copydoc Archive::unload
        void unload() override;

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

    bool gIgnoreHidden = true;
}

    //-----------------------------------------------------------------------
    FileSystemArchive::FileSystemArchive(const String& name, const String& archType, bool readOnly )
        : Archive(name, archType)
    {
        // Even failed attempt to write to read only location violates Apple AppStore validation process.
        // And successful writing to some probe file does not prove that whole location with subfolders 
        // is writable. Therefore we accept read only flag from outside and do not try to be too smart.
        mReadOnly = readOnly;
    }
    //-----------------------------------------------------------------------
    bool FileSystemArchive::isCaseSensitive(void) const
    {
        #if OGRE_PLATFORM == OGRE_PLATFORM_WIN32 || OGRE_PLATFORM == OGRE_PLATFORM_WINRT
            return false;
        #else
            return true;
        #endif

    }
    //-----------------------------------------------------------------------
    template <typename CharT>
    static bool is_reserved_dir (const CharT *fn)
    {
        return (fn [0] == CharT('.') && (fn [1] == 0 || (fn [1] == CharT('.') && fn [2] == 0)));
    }
    //-----------------------------------------------------------------------
    static bool is_absolute_path(const char* path)
    {
#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32 || OGRE_PLATFORM == OGRE_PLATFORM_WINRT
        if (isalpha(uchar(path[0])) && path[1] == ':')
            return true;
#endif
        return path[0] == '/' || path[0] == '\\';
    }
    //-----------------------------------------------------------------------
    // Split off the root prefix ("/", a Windows drive "C:/" or a UNC
    // "//server" share root) so it can be preserved verbatim in the
    // resolved path instead of being rebuilt as a plain "/".
    static String split_path(const String& path, StringVector& parts)
    {
        size_t start = 0;
        String prefix;
#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32 || OGRE_PLATFORM == OGRE_PLATFORM_WINRT
        if (path.size() >= 2 && isalpha(uchar(path[0])) && path[1] == ':')
        {
            prefix = path.substr(0, 2);
            start = 2;
            if (start < path.size() && (path[start] == '/' || path[start] == '\\'))
            {
                prefix += '/';
                ++start;
            }
        }
        else
#endif
        if (path.size() >= 2 && (path[0] == '/' || path[0] == '\\') &&
            (path[1] == '/' || path[1] == '\\'))
        {
            prefix = "//";
            start = 2;
        }
        else if (!path.empty() && (path[0] == '/' || path[0] == '\\'))
        {
            prefix = "/";
            start = 1;
        }
        while (start < path.size())
        {
            size_t end = path.find_first_of("/\\", start);
            if (end == String::npos)
                end = path.size();
            if (end > start)
                parts.push_back(path.substr(start, end - start));
            start = end + 1;
        }
        return prefix;
    }
    //-----------------------------------------------------------------------
    // Lexically normalise path components. The first minDepth components
    // are protected: a ".." that would climb above them returns false,
    // unless keepExcess is set (normalising a relative root itself, where
    // leading ".." components are part of the root and are kept).
    static bool normalise_path(StringVector& parts, size_t minDepth,
                               bool keepExcess = false,
                               bool clampExcess = false)
    {
        StringVector normalised;
        for (size_t i = 0; i < parts.size(); ++i)
        {
            const String& part = parts[i];
            if (part == ".")
                continue;
            if (part == "..")
            {
                if (i < minDepth)
                    normalised.push_back(part);
                else if (normalised.size() > minDepth && normalised.back() != "..")
                    normalised.pop_back();
                else if (keepExcess)
                    normalised.push_back(part);
                else if (!clampExcess)
                    return false;
            }
            else
                normalised.push_back(part);
        }
        parts = normalised;
        return true;
    }
    //-----------------------------------------------------------------------
    static bool path_part_equal(const String& a, const String& b)
    {
#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32 || OGRE_PLATFORM == OGRE_PLATFORM_WINRT
        String lowerA = a, lowerB = b;
        StringUtil::toLowerCase(lowerA);
        StringUtil::toLowerCase(lowerB);
        return lowerA == lowerB;
#else
        return a == b;
#endif
    }
    //-----------------------------------------------------------------------
    // Resolve name against the archive root. An empty result means the
    // name escapes the root (via ".." or an absolute path outside it)
    // and must not be touched. Note this is lexical containment only;
    // symlinks inside the root are not resolved.
    static String concatenate_path(const String& base, const String& name)
    {
        if (base.empty())
            return name;

        const bool baseAbsolute = is_absolute_path(base.c_str());
        StringVector baseParts;
        const String basePrefix = split_path(base, baseParts);
        // A relative root may itself start with ".."; keep those. An
        // absolute root clamps ".." at the filesystem root.
        if (!normalise_path(baseParts, 0, !baseAbsolute, baseAbsolute))
            return String();

        StringVector parts;
        if (is_absolute_path(name.c_str()))
        {
            if (!baseAbsolute)
                return String();
            StringVector nameParts;
            const String namePrefix = split_path(name, nameParts);
            if (!path_part_equal(namePrefix, basePrefix))
                return String();
            parts = nameParts;
            if (!normalise_path(parts, 0, false, true) || parts.size() < baseParts.size())
                return String();
            for (size_t i = 0; i < baseParts.size(); ++i)
                if (!path_part_equal(parts[i], baseParts[i]))
                    return String();
        }
        else
        {
            parts = baseParts;
            StringVector nameParts;
            split_path(name, nameParts);
            parts.insert(parts.end(), nameParts.begin(), nameParts.end());
            if (!normalise_path(parts, baseParts.size()))
                return String();
        }

        String result = basePrefix;
        for (size_t i = 0; i < parts.size(); ++i)
        {
            if (i)
                result += '/';
            result += parts[i];
        }
        return result.empty() ? "." : result;
    }
    //-----------------------------------------------------------------------
    void FileSystemArchive::findFiles(const String& pattern, bool recursive, 
        bool dirs, StringVector* simpleList, FileInfoList* detailList) const
    {
        intptr_t lHandle, res;
#if OGRE_FILESYSTEM_USE_WIDECHAR
        struct _wfinddata_t tagData;
#else
        struct _finddata_t tagData;
#endif

        // pattern can contain a directory name, separate it from mask
        size_t pos1 = pattern.rfind ('/');
        size_t pos2 = pattern.rfind ('\\');
        if (pos1 == pattern.npos || ((pos2 != pattern.npos) && (pos1 < pos2)))
            pos1 = pos2;
        String directory;
        if (pos1 != pattern.npos)
            directory = pattern.substr (0, pos1 + 1);

        String full_pattern = concatenate_path(mName, pattern);
        if (full_pattern.empty())
            return;

#if OGRE_FILESYSTEM_USE_WIDECHAR
        lHandle = _wfindfirst(FileSystemUtil::toWide(full_pattern).c_str(), &tagData);
#else
        lHandle = _findfirst(full_pattern.c_str(), &tagData);
#endif
        res = 0;
        while (lHandle != -1 && res != -1)
        {
            if ((dirs == ((tagData.attrib & _A_SUBDIR) != 0)) &&
                ( !gIgnoreHidden || (tagData.attrib & _A_HIDDEN) == 0 ) &&
                (!dirs || !is_reserved_dir (tagData.name)))
            {
                if (simpleList)
                {
#if OGRE_FILESYSTEM_USE_WIDECHAR
                    simpleList->push_back(directory + FileSystemUtil::fromWide(tagData.name));
#else
                    simpleList->push_back(directory + tagData.name);
#endif
                }
                else if (detailList)
                {
                    FileInfo fi;
                    fi.archive = this;
#if OGRE_FILESYSTEM_USE_WIDECHAR
                    fi.filename = directory + FileSystemUtil::fromWide(tagData.name);
                    fi.basename = FileSystemUtil::fromWide(tagData.name);
#else
                    fi.filename = directory + tagData.name;
                    fi.basename = tagData.name;
#endif
                    fi.path = directory;
                    fi.compressedSize = tagData.size;
                    fi.uncompressedSize = tagData.size;
                    detailList->push_back(fi);
                }
            }
#if OGRE_FILESYSTEM_USE_WIDECHAR
            res = _wfindnext( lHandle, &tagData );
#else
            res = _findnext( lHandle, &tagData );
#endif
        }
        // Close if we found any files
        if(lHandle != -1)
            _findclose(lHandle);

        // Now find directories
        if (recursive)
        {
            String base_dir = mName;
            if (!directory.empty ())
            {
                base_dir = concatenate_path(mName, directory);
                if (base_dir.empty())
                    return;
            }
            base_dir.append ("/*");

            // Remove directory name from pattern
            String mask ("/");
            if (pos1 != pattern.npos)
                mask.append (pattern.substr (pos1 + 1));
            else
                mask.append (pattern);

#if OGRE_FILESYSTEM_USE_WIDECHAR
            lHandle = _wfindfirst(FileSystemUtil::toWide(base_dir).c_str(), &tagData);
#else
            lHandle = _findfirst(base_dir.c_str (), &tagData);
#endif
            res = 0;
            while (lHandle != -1 && res != -1)
            {
                if ((tagData.attrib & _A_SUBDIR) &&
                    ( !gIgnoreHidden || (tagData.attrib & _A_HIDDEN) == 0 ) &&
                    !is_reserved_dir (tagData.name))
                {
                    // recurse
                    base_dir = directory;
#if OGRE_FILESYSTEM_USE_WIDECHAR
                    base_dir.append (FileSystemUtil::fromWide(tagData.name)).append (mask);
#else
                    base_dir.append (tagData.name).append (mask);
#endif
                    findFiles(base_dir, recursive, dirs, simpleList, detailList);
                }
#if OGRE_FILESYSTEM_USE_WIDECHAR
                res = _wfindnext( lHandle, &tagData );
#else
                res = _findnext( lHandle, &tagData );
#endif
            }
            // Close if we found any files
            if(lHandle != -1)
                _findclose(lHandle);
        }
    }
    //-----------------------------------------------------------------------
    FileSystemArchive::~FileSystemArchive()
    {
        unload();
    }
    //-----------------------------------------------------------------------
    void FileSystemArchive::load()
    {
        // nothing to do here
    }
    //-----------------------------------------------------------------------
    void FileSystemArchive::unload()
    {
        // nothing to see here, move along
    }
    //-----------------------------------------------------------------------
    DataStreamPtr FileSystemArchive::open(const String& filename, bool readOnly) const
    {
        if (!readOnly && isReadOnly())
        {
            OGRE_EXCEPT(Exception::ERR_INVALIDPARAMS, "Cannot open a file in read-write mode in a read-only archive");
        }

        // Always open in binary mode
        // Also, always include reading
        std::ios::openmode mode = std::ios::in | std::ios::binary;

        if(!readOnly) mode |= std::ios::out;

        return _openFileStream(concatenate_path(mName, filename), mode, filename);
    }
    DataStreamPtr _openFileStream(const String& full_path, std::ios::openmode mode, const String& name)
    {
        // Use filesystem to determine size 
        // (quicker than streaming to the end and back)
        size_t st_size = FileSystemUtil::getFileSize(full_path);

        std::istream* baseStream = 0;
        std::ifstream* roStream = 0;
        std::fstream* rwStream = 0;

        if (mode & std::ios::out)
        {
            rwStream = OGRE_NEW_T(std::fstream, MEMCATEGORY_GENERAL)();
            FileSystemUtil::openInputOutputFile(*rwStream, full_path, mode);
            baseStream = rwStream;
        }
        else
        {
            roStream = OGRE_NEW_T(std::ifstream, MEMCATEGORY_GENERAL)();
            FileSystemUtil::openInputFile(*roStream, full_path, mode);
            baseStream = roStream;
        }


        // Should check ensure open succeeded, in case fail for some reason.
        if (baseStream->fail())
        {
            OGRE_DELETE_T(roStream, basic_ifstream, MEMCATEGORY_GENERAL);
            OGRE_DELETE_T(rwStream, basic_fstream, MEMCATEGORY_GENERAL);
            OGRE_EXCEPT(Exception::ERR_FILE_NOT_FOUND, "Cannot open file: " + full_path);
        }

        /// Construct return stream, tell it to delete on destroy
        FileStreamDataStream* stream = 0;
        const String& streamname = name.empty() ? full_path : name;
        if (rwStream)
        {
            // use the writeable stream
            stream = OGRE_NEW FileStreamDataStream(streamname, rwStream, st_size);
        }
        else
        {
            // read-only stream
            stream = OGRE_NEW FileStreamDataStream(streamname, roStream, st_size);
        }
        return DataStreamPtr(stream);
    }
    //---------------------------------------------------------------------
    DataStreamPtr FileSystemArchive::create(const String& filename)
    {
        if (isReadOnly())
        {
            OGRE_EXCEPT(Exception::ERR_INVALIDPARAMS, "Cannot create a file in a read-only archive");
        }

        String full_path = concatenate_path(mName, filename);

        // Always open in binary mode
        // Also, always include reading
        std::ios::openmode mode = std::ios::out | std::ios::binary;
        std::fstream* rwStream = OGRE_NEW_T(std::fstream, MEMCATEGORY_GENERAL)();
        FileSystemUtil::openInputOutputFile(*rwStream, full_path, mode);

        // Should check ensure open succeeded, in case fail for some reason.
        if (rwStream->fail())
        {
            OGRE_DELETE_T(rwStream, basic_fstream, MEMCATEGORY_GENERAL);
            OGRE_EXCEPT(Exception::ERR_FILE_NOT_FOUND, "Cannot open file: " + filename);
        }

        /// Construct return stream, tell it to delete on destroy
        FileStreamDataStream* stream = OGRE_NEW FileStreamDataStream(filename,
                rwStream, 0, true);

        return DataStreamPtr(stream);
    }
    //---------------------------------------------------------------------
    void FileSystemArchive::remove(const String& filename)
    {
        if (isReadOnly())
        {
            OGRE_EXCEPT(Exception::ERR_INVALIDPARAMS, "Cannot remove a file from a read-only archive");
        }
        String full_path = concatenate_path(mName, filename);
        // Never remove the archive root itself ("" , "." or a name
        // resolving back to it), and never touch an escaping name.
        if (full_path.empty() ||
            path_part_equal(full_path, concatenate_path(mName, "")))
            return;
        FileSystemLayer::removeFile(full_path);
    }
    //-----------------------------------------------------------------------
    StringVectorPtr FileSystemArchive::list(bool recursive, bool dirs) const
    {
        // directory change requires locking due to saved returns
        auto ret = std::make_shared<StringVector>();

        findFiles("*", recursive, dirs, ret.get(), 0);

        return ret;
    }
    //-----------------------------------------------------------------------
    FileInfoListPtr FileSystemArchive::listFileInfo(bool recursive, bool dirs) const
    {
        auto ret = std::make_shared<FileInfoList>();

        findFiles("*", recursive, dirs, 0, ret.get());

        return ret;
    }
    //-----------------------------------------------------------------------
    StringVectorPtr FileSystemArchive::find(const String& pattern,
                                            bool recursive, bool dirs) const
    {
        auto ret = std::make_shared<StringVector>();

        findFiles(pattern, recursive, dirs, ret.get(), 0);

        return ret;

    }
    //-----------------------------------------------------------------------
    FileInfoListPtr FileSystemArchive::findFileInfo(const String& pattern, 
        bool recursive, bool dirs) const
    {
        auto ret = std::make_shared<FileInfoList>();

        findFiles(pattern, recursive, dirs, 0, ret.get());

        return ret;
    }
    //-----------------------------------------------------------------------
    bool FileSystemArchive::exists(const String& filename) const
    {
        if (filename.empty())
            return false;

        // concatenate_path returns empty for names escaping the archive
        // root, including absolute paths outside it
        String full_path = concatenate_path(mName, filename);

        return !full_path.empty() && FileSystemLayer::fileExists(full_path);
    }
    //---------------------------------------------------------------------
    time_t FileSystemArchive::getModifiedTime(const String& filename) const
    {
        String full_path = concatenate_path(mName, filename);

        return FileSystemUtil::getFileModifiedTime(full_path);
    }
    //-----------------------------------------------------------------------
    const String& FileSystemArchiveFactory::getType(void) const
    {
        static String name = "FileSystem";
        return name;
    }

    Archive *FileSystemArchiveFactory::createInstance( const String& name, bool readOnly )
    {
        return OGRE_NEW FileSystemArchive(name, getType(), readOnly);
    }

    void FileSystemArchiveFactory::setIgnoreHidden(bool ignore)
    {
        gIgnoreHidden = ignore;
    }

    bool FileSystemArchiveFactory::getIgnoreHidden()
    {
        return gIgnoreHidden;
    }
    //-----------------------------------------------------------------------
    namespace FileSystemUtil {

#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32 || OGRE_PLATFORM == OGRE_PLATFORM_WINRT
    std::wstring toWide(const String& path)
    {
        const UINT codepage = OGRE_FILESYSTEM_USE_WIDECHAR ? CP_UTF8 : CP_ACP;
        const int length = ::MultiByteToWideChar(codepage, 0, path.c_str(), (int)path.size(), NULL, 0);
        if (length <= 0)
            return std::wstring();

        std::wstring ret;
        ret.resize(length);
        if (0 == ::MultiByteToWideChar(codepage, 0, path.c_str(), (int)path.size(), &ret[0], length))
            return std::wstring();
        return ret;
    }
    //-----------------------------------------------------------------------
    String fromWide(const std::wstring& wide)
    {
        const UINT codepage = OGRE_FILESYSTEM_USE_WIDECHAR ? CP_UTF8 : CP_ACP;
        const int length = ::WideCharToMultiByte(codepage, 0, wide.c_str(), (int)wide.size(), NULL, 0, NULL, NULL);
        if (length <= 0)
            return String();

        String ret;
        ret.resize(length);
        if (0 == ::WideCharToMultiByte(codepage, 0, wide.c_str(), (int)wide.size(), &ret[0], length, NULL, NULL))
            return String();
        return ret;
    }
#endif
    //-----------------------------------------------------------------------
    size_t getFileSize(const String& path)
    {
#if OGRE_FILESYSTEM_USE_WIDECHAR
        struct _stat64i32 tagStat;
        if (_wstat(toWide(path).c_str(), &tagStat) != 0)
            return 0;
#else
        struct stat tagStat;
        if (stat(path.c_str(), &tagStat) != 0)
            return 0;
#endif
        return tagStat.st_size;
    }
    //-----------------------------------------------------------------------
    time_t getFileModifiedTime(const String& path)
    {
#if OGRE_FILESYSTEM_USE_WIDECHAR
        struct _stat64i32 tagStat;
        if (_wstat(toWide(path).c_str(), &tagStat) != 0)
            return 0;
#else
        struct stat tagStat;
        if (stat(path.c_str(), &tagStat) != 0)
            return 0;
#endif
        return tagStat.st_mtime;
    }

    } // namespace FileSystemUtil
}
