// The few JUCE 8.0.4 platform functions that have no WebAssembly version. The web build only reads and
// writes plain files in Emscripten's in-memory file system, so simple versions are enough.
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <dirent.h>
#include <fnmatch.h>
#include <sys/stat.h>

namespace juce
{
bool File::isSymbolicLink() const { return false; }
String File::getNativeLinkedTarget() const { return {}; }

File JUCE_CALLTYPE File::getSpecialLocation (const SpecialLocationType type)
{
    switch (type)
    {
        case tempDirectory: return File ("/tmp");
        case currentExecutableFile:
        case currentApplicationFile:
        case invokedExecutableFile:
        case hostApplicationPath: return File ("/app/arpventcha");
        default: return File ("/home/web");
    }
}

class DirectoryIterator::NativeIterator::Pimpl
{
public:
    Pimpl (const File& directory, const String& wc)
        : parentDir (File::addTrailingSeparator (directory.getFullPathName())), wildCard (wc),
          dir (opendir (directory.getFullPathName().toRawUTF8())) {}
    ~Pimpl() { if (dir != nullptr) closedir (dir); }

    bool next (String& found, bool* isDir, bool* isHidden, int64* fileSize, Time* modTime, Time* creationTime, bool* isReadOnly)
    {
        while (dir != nullptr)
        {
            auto* de = readdir (dir);
            if (de == nullptr) break;
            if (fnmatch (wildCard.toRawUTF8(), de->d_name, FNM_CASEFOLD) != 0) continue;
            found = CharPointer_UTF8 (de->d_name);
            struct stat info {};
            const bool ok = stat ((parentDir + found).toRawUTF8(), &info) == 0;
            if (isDir != nullptr) *isDir = ok && S_ISDIR (info.st_mode);
            if (isHidden != nullptr) *isHidden = found.startsWithChar ('.');
            if (fileSize != nullptr) *fileSize = ok ? (int64) info.st_size : 0;
            if (modTime != nullptr) *modTime = Time (ok ? (int64) info.st_mtime * 1000 : 0);
            if (creationTime != nullptr) *creationTime = Time (ok ? (int64) info.st_ctime * 1000 : 0);
            if (isReadOnly != nullptr) *isReadOnly = false;
            return true;
        }
        return false;
    }

private:
    String parentDir, wildCard;
    DIR* dir;
};

DirectoryIterator::NativeIterator::NativeIterator (const File& d, const String& wc) : pimpl (new Pimpl (d, wc)) {}
DirectoryIterator::NativeIterator::~NativeIterator() {}
bool DirectoryIterator::NativeIterator::next (String& f, bool* d, bool* h, int64* s, Time* m, Time* c, bool* r)
{
    return pimpl->next (f, d, h, s, m, c, r);
}

// No memory mapping: readers fall back to ordinary streams.
void MemoryMappedFile::openInternal (const File&, AccessMode, bool) { address = nullptr; }
MemoryMappedFile::~MemoryMappedFile() {}

// No message loop in the worker: nothing is posted.
bool MessageManager::postMessageToSystemQueue (MessageManager::MessageBase*) { return false; }
} // namespace juce
