// Mfuscator 1.1.9 native library, functional rebuild.
// Every declaration names the original function it reproduces (Mfuscator.dll, base 0x180000000).
// Ground truth: the static analysis, Decompiled/Native/Raw/<address>_<name>.(c|asm).
#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

#include "StringObfuscation.h"

// S_O(...) yields a thread_local holder; this gives the decrypted C string, as at every original site.
#define MF_SO(lit) ((const char*)S_O(lit))

namespace mf {

// ---------------------------------------------------------------- Globals.cpp (owner: B)
// Dynamic initializers 0x180001000..0x1800015A0. S_O-encrypted unless noted.
extern const std::string g_IdentAlphabet;            // 0x1800B13E8 "abc..XYZ_"
extern std::vector<std::string> g_UsedIdentifiers;   // 0x1800B1408
extern const std::string g_MSuEncLibHName;           // 0x1800B1420 "MSuEncLib.h"
extern const std::string g_MSuEncLibCppName;         // 0x1800B1440 "MSuEncLib.cpp"
extern const std::string g_MSuEncLibHSource;         // 0x1800B1460 payload
extern const std::string g_MSuEncLibCppSource;       // 0x1800B1480 payload
extern const std::string g_StringObfHeaderSource;    // 0x1800B14A0 payload
extern const std::string g_VmRelPath;                // 0x1800B14C0 "Editor/Data/il2cpp/libil2cpp/vm"
extern const std::string g_GlobalMetadataDatName;    // 0x1800B14E0 "global-metadata.dat" (plain)
extern const std::string g_MetadataHeaderStructName; // 0x1800B1500 "Il2CppGlobalMetadataHeader" (plain)
extern const std::string g_GlobalMetadataCppName;    // 0x1800B1520 "GlobalMetadata.cpp"
extern const std::string g_GMFileInternalsHName;     // 0x1800B1540 "GlobalMetadataFileInternals.h"
extern const char* const g_PathSep;                  // off_1800AF008 -> "/"
extern const char* const g_BackupSuffix;             // off_1800AF000 -> "o"

// ---------------------------------------------------------------- Log.cpp (owner: B)
using DebugCallback = void (*)(const char* message, uint8_t type, size_t size);
extern DebugCallback g_DebugCallback;                // 0x1800B13D0
void LogError(const char* msg);                      // 0x1800016F0, type 2
void LogInfo(const char* msg);                       // 0x180001720, type 0
void LogWarning(const char* msg);                    // 0x180001750, type 1

// ---------------------------------------------------------------- FileUtil.cpp (owner: B)
bool FsExists(const std::string& utf8Path);                            // 0x18001CE30
void FsCopyFile(const std::string& from, const std::string& to);       // 0x18001CA00, copy_options::none
void FsRemove(const std::string& utf8Path);                            // 0x18001CC60
void FsRename(const std::string& from, const std::string& to);         // 0x180027D90
std::string ReadTextFile(const std::string& path);                     // 0x180026CA0, text mode
void WriteTextFile(const std::string& path, const std::string& text);  // 0x18002A2A0, text mode
std::vector<uint8_t> ReadBinaryFile(const std::string& path);          // 0x1800267C0
void WriteBinaryFile(const std::string& path, const std::vector<uint8_t>& data); // 0x180029EE0

// ---------------------------------------------------------------- TextUtil.cpp (owner: A)
std::string StringFormat(std::string format, ...);                                 // 0x18001D0A0, format by value
bool IsAsciiString(const std::string& s);                                          // 0x180021A20
std::vector<std::string> SplitString(const std::string& s, const std::string& delim); // 0x180029BD0
bool ReplaceFirst(std::string& text, const std::string& from, const std::string& to); // 0x180027FE0
std::string ExtractStructBody(const std::string& text, const std::string& name);   // 0x180027270
std::vector<std::string> SplitStructFields(std::string body);                      // 0x18001DA90 (by value)
void MinifyCppSource(std::string& text);                                           // 0x180021F80

// ---------------------------------------------------------------- Random.cpp (owner: A)
int RandIntRange(int lo, int hiExclusive);           // 0x180024F10, fresh mt19937(random_device) per call
std::string GenRandomIdentifier();                   // 0x180037780, 9..16 chars of g_IdentAlphabet
std::string GenUniqueIdentifier();                   // 0x1800379B0, unique within g_UsedIdentifiers
void ShuffleDeclarations(std::string& text, const std::vector<std::string>& decls);  // 0x180029960
void InsertJunkDeclarations(std::string& text, const std::vector<std::string>& anchors,
                            const std::vector<std::string>& types, int minRounds, int maxRounds,
                            bool randomPerLine);                                     // 0x180021A60

// ---------------------------------------------------------------- Prepare*.cpp (owner: A)
std::string GenXorByteArrayCode(const std::string& name, const std::string& plain); // 0x18001D1C0
void PatchMetadataHeaderStruct(std::string& text, bool experimental);               // 0x18001DF80
void PatchGlobalMetadataCpp(std::string& text, const std::string& encKey, bool experimental); // 0x18001E930
void PrepareImpl(const std::string& editorPath, const std::string& encKey, bool experimental); // 0x180025020

// ---------------------------------------------------------------- Modify.cpp / Restore.cpp (owner: B)
void PatchPlayerExportName(const std::string& binaryPath, const std::string& encKey); // 0x180028050
void ModifyImpl(const std::string& metadataPath, const std::string& editorPath,
                const std::string& encKey);                                          // 0x180022D10
bool RestoreImpl(const std::string& editorPath);                                     // 0x180028690

} // namespace mf

// MSuEncLib (ThirdParty, byte-exact payload compiled as-is). Mf_MSEL_Encrypt 0x180037B80 is this code.
#include "../ThirdParty/MSuEncLib.h"
