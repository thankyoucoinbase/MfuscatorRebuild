// Drives the owner-A prepare-side functions on copies of the Unity 2022.3.49f1 libil2cpp sources.
// Owner-B symbols are replaced by the minimal stand-ins below. Outputs go to Tests/PrepareSide/Out.
// Usage: PrepareSideTest.exe <unity vm dir> <out dir>
#include "Mfuscator.h"
#include "Payloads.inc"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;

// ---------------------------------------------------------------- owner-B stand-ins
namespace mf {
const std::string g_IdentAlphabet = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_";
std::vector<std::string> g_UsedIdentifiers;
const std::string g_MSuEncLibHName = "MSuEncLib.h";
const std::string g_MSuEncLibCppName = "MSuEncLib.cpp";
const std::string g_MSuEncLibHSource = MF_PAYLOAD_MSUENCLIB_H;
const std::string g_MSuEncLibCppSource = MF_PAYLOAD_MSUENCLIB_CPP;
const std::string g_StringObfHeaderSource = MF_PAYLOAD_STRING_OBFUSCATION_H;
const std::string g_VmRelPath = "Editor/Data/il2cpp/libil2cpp/vm";
const std::string g_GlobalMetadataDatName = "global-metadata.dat";
const std::string g_MetadataHeaderStructName = "Il2CppGlobalMetadataHeader";
const std::string g_GlobalMetadataCppName = "GlobalMetadata.cpp";
const std::string g_GMFileInternalsHName = "GlobalMetadataFileInternals.h";
const char* const g_PathSep = "/";
const char* const g_BackupSuffix = "o";

DebugCallback g_DebugCallback = nullptr;
static int g_Errors = 0;
void LogError(const char* msg) { ++g_Errors; std::printf("[error] %s\n", msg); }
void LogInfo(const char* msg) { std::printf("[info] %s\n", msg); }
void LogWarning(const char* msg) { std::printf("[warning] %s\n", msg); }

bool FsExists(const std::string& p) { return fs::exists(fs::u8path(p)); }
void FsCopyFile(const std::string& a, const std::string& b) { fs::copy_file(fs::u8path(a), fs::u8path(b), fs::copy_options::none); }
void FsRemove(const std::string& p) { fs::remove(fs::u8path(p)); }
void FsRename(const std::string& a, const std::string& b) { fs::rename(fs::u8path(a), fs::u8path(b)); }
std::string ReadTextFile(const std::string& p)
{
    std::ifstream in(fs::u8path(p));
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
void WriteTextFile(const std::string& p, const std::string& text)
{
    std::ofstream out(fs::u8path(p));
    out << text;
}
} // namespace mf

static void WriteBinary(const fs::path& p, const std::string& text)
{
    std::ofstream out(p, std::ios::binary);
    out << text;
}

int main(int argc, char** argv)
{
    if (argc != 3) {
        std::printf("usage: PrepareSideTest <unity vm dir> <out dir>\n");
        return 2;
    }
    fs::path vm = fs::u8path(argv[1]);
    fs::path out = fs::u8path(argv[2]);
    fs::create_directories(out);

    // Key in the same shape the C# side produces: 28..60 lowercase hex characters.
    const std::string key = "3f9a1c7e5b2d48a6904e7c1b3d5f6a8e2c4b9d7f1e3a5c";

    std::string gm = mf::ReadTextFile((vm / "GlobalMetadata.cpp").u8string());
    std::string hdr = mf::ReadTextFile((vm / "GlobalMetadataFileInternals.h").u8string());
    if (gm.empty() || hdr.empty()) {
        std::printf("could not read the Unity sources\n");
        return 1;
    }

    std::string normal = gm;
    mf::PatchGlobalMetadataCpp(normal, key, false);
    WriteBinary(out / "GlobalMetadata.normal.cpp", normal);

    std::string experimental = gm;
    mf::PatchGlobalMetadataCpp(experimental, key, true);
    WriteBinary(out / "GlobalMetadata.experimental.cpp", experimental);

    std::string header = hdr;
    mf::PatchMetadataHeaderStruct(header, false);
    WriteBinary(out / "GlobalMetadataFileInternals.h", header);

    // PrepareImpl on a scratch editor tree inside Out, run twice (backup path, then reuse path).
    fs::path editor = out / "FakeEditor";
    fs::remove_all(editor);
    fs::path fakeVm = editor / "Editor/Data/il2cpp/libil2cpp/vm";
    fs::create_directories(fakeVm);
    fs::copy_file(vm / "GlobalMetadata.cpp", fakeVm / "GlobalMetadata.cpp");
    fs::copy_file(vm / "GlobalMetadataFileInternals.h", fakeVm / "GlobalMetadataFileInternals.h");
    fs::copy_file(vm / ".." / "il2cpp-api-functions.h", fakeVm / ".." / "il2cpp-api-functions.h");
    fs::copy_file(vm / ".." / "il2cpp-api.cpp", fakeVm / ".." / "il2cpp-api.cpp");
    mf::PrepareImpl(editor.generic_u8string(), key, false);
    mf::PrepareImpl(editor.generic_u8string(), key, true);
    mf::PrepareImpl((out / "Missing").generic_u8string(), key, false); // logs (11)

    std::string ids;
    for (const std::string& id : mf::g_UsedIdentifiers)
        ids += id + "\n";
    WriteBinary(out / "identifiers.txt", ids);
    WriteBinary(out / "key.txt", key);
    std::printf("errors logged: %d\n", mf::g_Errors);
    return 0;
}
