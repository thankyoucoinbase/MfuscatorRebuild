// Load-time globals of Mfuscator.dll (dynamic initialiser table 0x18008E370..0x18008E3F8).
// Definition order follows the initialiser table, so the in-TU construction order is the same.
#include "Mfuscator.h"
#include "Payloads.inc"

namespace mf {

// 0x1800012C0 -> 0x1800B13E8
const std::string g_IdentAlphabet = MF_SO("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_");
// 0x1800013D0 -> 0x1800B1408 (empty; only registers the atexit destructor)
std::vector<std::string> g_UsedIdentifiers;
// 0x1800011F0 -> 0x1800B1420
const std::string g_MSuEncLibHName = MF_SO("MSuEncLib.h");
// 0x180001090 -> 0x1800B1440
const std::string g_MSuEncLibCppName = MF_SO("MSuEncLib.cpp");
// 0x180001160 -> 0x1800B1460
const std::string g_MSuEncLibHSource = MF_SO(MF_PAYLOAD_MSUENCLIB_H);
// 0x180001000 -> 0x1800B1480
const std::string g_MSuEncLibCppSource = MF_SO(MF_PAYLOAD_MSUENCLIB_CPP);
// 0x180001340 -> 0x1800B14A0
const std::string g_StringObfHeaderSource = MF_SO(MF_PAYLOAD_STRING_OBFUSCATION_H);
// 0x1800015A0 -> 0x1800B14C0
const std::string g_VmRelPath = MF_SO("Editor/Data/il2cpp/libil2cpp/vm");
// 0x180001460 -> 0x1800B14E0 (plain literal, heap string built with strcpy)
const std::string g_GlobalMetadataDatName = "global-metadata.dat";
// 0x180001540 -> 0x1800B1500 (plain literal)
const std::string g_MetadataHeaderStructName = "Il2CppGlobalMetadataHeader";
// 0x1800013E0 -> 0x1800B1520
const std::string g_GlobalMetadataCppName = MF_SO("GlobalMetadata.cpp");
// 0x1800014C0 -> 0x1800B1540
const std::string g_GMFileInternalsHName = MF_SO("GlobalMetadataFileInternals.h");

// off_1800AF008 -> 0x18008E4A4, off_1800AF000 -> 0x18008E4A0 (plain .rdata)
const char* const g_PathSep = "/";
const char* const g_BackupSuffix = "o";

// 0x1800B13D0, zero-initialised .bss; set/cleared by SetDebugCallback / ResetDebugCallback
DebugCallback g_DebugCallback = nullptr;

} // namespace mf
