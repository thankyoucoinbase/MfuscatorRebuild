// The seven C exports. No exception handling: C++ exceptions leave the DLL, as in the original.
// <windows.h> is not included here: GetVersion deliberately reuses the kernel32 export name.
#include "Mfuscator.h"

#include <cstring>
#include <new>

#define MF_EXPORT extern "C" __declspec(dllexport)

// 0x180037530: strings built in the order encKey, editorPath
MF_EXPORT void Prepare(const char* editorPath, const char* encKey, bool experimental)
{
    std::string key(encKey);
    std::string editor(editorPath);
    mf::PrepareImpl(editor, key, experimental);
}

// 0x180037380: strings built in the order encKey, editorPath, metadataPath
MF_EXPORT void Modify(const char* metadataPath, const char* editorPath, const char* encKey)
{
    std::string key(encKey);
    std::string editor(editorPath);
    std::string metadata(metadataPath);
    mf::ModifyImpl(metadata, editor, key);
}

// 0x180037660
MF_EXPORT bool Restore(const char* editorPath)
{
    std::string editor(editorPath);
    return mf::RestoreImpl(editor);
}

// 0x1800372E0: caller owns the 6-byte buffer and frees it with FreeVersionStr
MF_EXPORT char* GetVersion()
{
    std::string version = "1.1.9";
    char* buffer = static_cast<char*>(::operator new(6));
    std::memset(buffer, 0, 6);
    std::strcpy(buffer, version.c_str());
    return buffer;
}

// 0x1800372D0
MF_EXPORT void FreeVersionStr(char* buffer)
{
    ::operator delete(buffer);
}

// 0x180001790
MF_EXPORT void SetDebugCallback(mf::DebugCallback callback)
{
    mf::g_DebugCallback = callback;
}

// 0x180001780
MF_EXPORT void ResetDebugCallback()
{
    mf::g_DebugCallback = nullptr;
}
