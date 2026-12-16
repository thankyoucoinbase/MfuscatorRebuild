// Pre-build patching of the Unity editor's libil2cpp sources.
#include "Mfuscator.h"

#include <iterator>
#include <regex>

namespace mf {

// 0x180025020
void PrepareImpl(const std::string& editorPath, const std::string& encKey, bool experimental)
{
    std::string vmPath = editorPath + g_PathSep + g_VmRelPath;
    if (!FsExists(vmPath)) {
        LogError(MF_SO("Wrong/invalid editor path (11)"));
        return;
    }

    std::string globalMetadataPath = vmPath + g_PathSep + g_GlobalMetadataCppName;
    std::string internalsPath = vmPath + g_PathSep + g_GMFileInternalsHName;
    std::string apiFunctionsPath = vmPath + "/../il2cpp-api-functions.h";
    std::string apiCppPath = vmPath + "/../il2cpp-api.cpp";
    if (!FsExists(globalMetadataPath) || !FsExists(internalsPath) || !FsExists(apiFunctionsPath) || !FsExists(apiCppPath)) {
        LogError(MF_SO("Wrong/invalid editor path (12)"));
        return;
    }

    // First run only: back up the pristine sources and drop MSuEncLib into vm/. With a partial set
    // of backups all four copies are still attempted, including onto existing ones.
    if (!(FsExists(globalMetadataPath + g_BackupSuffix) && FsExists(internalsPath + g_BackupSuffix)
          && FsExists(apiFunctionsPath + g_BackupSuffix) && FsExists(apiCppPath + g_BackupSuffix))) {
        FsCopyFile(globalMetadataPath, globalMetadataPath + g_BackupSuffix);
        FsCopyFile(internalsPath, internalsPath + g_BackupSuffix);
        FsCopyFile(apiFunctionsPath, apiFunctionsPath + g_BackupSuffix);
        FsCopyFile(apiCppPath, apiCppPath + g_BackupSuffix);
        WriteTextFile(vmPath + g_PathSep + g_MSuEncLibHName, g_MSuEncLibHSource);
        WriteTextFile(vmPath + g_PathSep + g_MSuEncLibCppName, g_MSuEncLibCppSource);
    }

    // Both files are always regenerated from the backups.
    std::string globalMetadata = ReadTextFile(globalMetadataPath + g_BackupSuffix);
    PatchGlobalMetadataCpp(globalMetadata, encKey, experimental);
    WriteTextFile(globalMetadataPath, globalMetadata);

    std::string internals = ReadTextFile(internalsPath + g_BackupSuffix);
    PatchMetadataHeaderStruct(internals, experimental);
    WriteTextFile(internalsPath, internals);

    // Rename the il2cpp_domain_get_assemblies export. substr throws if the key is shorter than 6.
    std::string exportName = std::string("a") + encKey.substr(6, 5) + "_wasting_your_life";

    {
        std::string text = ReadTextFile(apiFunctionsPath + g_BackupSuffix);
        std::regex re(MF_SO("il2cpp_domain_get_assemblies(?![A-z0-9_])"), std::regex::ECMAScript);
        std::string out;
        std::regex_replace(std::back_inserter(out), text.begin(), text.end(), re, exportName);
        text = std::move(out);
        WriteTextFile(apiFunctionsPath, text);
    }
    {
        std::string text = ReadTextFile(apiCppPath + g_BackupSuffix);
        std::regex re(MF_SO("il2cpp_domain_get_assemblies(?![A-z0-9_])"), std::regex::ECMAScript);
        std::string out;
        std::regex_replace(std::back_inserter(out), text.begin(), text.end(), re, exportName);
        text = std::move(out);
        WriteTextFile(apiCppPath, text);
    }
}

} // namespace mf
