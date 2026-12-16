// Restore: undo Prepare by renaming the four "o" backups over the patched files. Writes no log.
#include "Mfuscator.h"

namespace mf {

// 0x180028690
bool RestoreImpl(const std::string& editorPath)
{
    // 0x180028737..0x1800287F0
    std::string vm = editorPath + g_PathSep + g_VmRelPath;
    if (!FsExists(vm))
        return false;

    // 0x180028906..0x180028B91: injected runtime files go first, whether or not the backups exist
    std::string encLibH = vm + g_PathSep + g_MSuEncLibHName;
    std::string encLibCpp = vm + g_PathSep + g_MSuEncLibCppName;
    if (FsExists(encLibH))
        FsRemove(encLibH);
    if (FsExists(encLibCpp))
        FsRemove(encLibCpp);

    // 0x180028CDA..0x1800290F6
    std::string globalMetadataCpp = vm + g_PathSep + g_GlobalMetadataCppName;
    std::string fileInternalsH = vm + g_PathSep + g_GMFileInternalsHName;
    std::string apiFunctionsH = vm + "/../il2cpp-api-functions.h";
    std::string apiCpp = vm + "/../il2cpp-api.cpp";

    // 0x180029246..0x18002947D: short-circuit check of the four backups
    if (!(FsExists(globalMetadataCpp + g_BackupSuffix) && FsExists(fileInternalsH + g_BackupSuffix) &&
          FsExists(apiFunctionsH + g_BackupSuffix) && FsExists(apiCpp + g_BackupSuffix)))
        return false;

    // 0x1800294E4..0x180029631
    FsRename(globalMetadataCpp + g_BackupSuffix, globalMetadataCpp);
    FsRename(fileInternalsH + g_BackupSuffix, fileInternalsH);
    FsRename(apiFunctionsH + g_BackupSuffix, apiFunctionsH);
    FsRename(apiCpp + g_BackupSuffix, apiCpp);
    return true;
}

} // namespace mf
