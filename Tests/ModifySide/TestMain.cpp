// Modify-side tests (owner B). Usage: TestModifySide.exe <out_dir> <enc_key>
// Test 1 runs ModifyImpl on the fixture from gen_fixture.py (the inverse is checked afterwards by
// decrypt_metadata.py); Tests 2-4 build their own files under <out_dir>.
#include "Mfuscator.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

extern "C" char* GetVersion();
extern "C" void FreeVersionStr(char*);
extern "C" void SetDebugCallback(mf::DebugCallback);
extern "C" void ResetDebugCallback();

namespace fs = std::filesystem;

static std::vector<std::pair<std::string, int>> g_Log;
static int g_Failures = 0;

static void Capture(const char* msg, uint8_t type, size_t size)
{
    g_Log.emplace_back(std::string(msg, size), type);
}

static void Check(bool ok, const std::string& what)
{
    std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (!ok)
        ++g_Failures;
}

static std::vector<uint8_t> ReadAll(const fs::path& p)
{
    std::ifstream f(p, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

static void WriteAll(const fs::path& p, const std::vector<uint8_t>& d)
{
    fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary);
    f.write(reinterpret_cast<const char*>(d.data()), static_cast<std::streamsize>(d.size()));
}

static void WriteText(const fs::path& p, const std::string& s)
{
    WriteAll(p, std::vector<uint8_t>(s.begin(), s.end()));
}

static std::string ReadText(const fs::path& p)
{
    std::vector<uint8_t> d = ReadAll(p);
    return std::string(d.begin(), d.end());
}

static const char kNeedle[] = "il2cpp_domain_get_assemblies"; // + NUL = 29 bytes

// Expected result of PatchPlayerExportName, computed independently.
static std::vector<uint8_t> ExpectedPatch(std::vector<uint8_t> d, const std::string& key)
{
    std::string rep = "a" + key.substr(6, 5) + "_wasting_your_life";
    for (size_t i = 0; i + 29 <= d.size();) {
        if (std::memcmp(d.data() + i, kNeedle, 29) == 0) {
            std::memcpy(d.data() + i, rep.c_str(), rep.size() + 1);
            i += rep.size() + 1;
        } else {
            ++i;
        }
    }
    return d;
}

static std::vector<uint8_t> SyntheticBinary(const std::vector<size_t>& needles, const std::vector<size_t>& noNul)
{
    std::vector<uint8_t> d(2048);
    for (size_t i = 0; i < d.size(); ++i)
        d[i] = static_cast<uint8_t>((i * 131 + 7) & 0xFF);
    for (size_t at : needles)
        std::memcpy(d.data() + at, kNeedle, 29);
    for (size_t at : noNul) {
        std::memcpy(d.data() + at, kNeedle, 28);
        d[at + 28] = 'X';
    }
    return d;
}

static void Test1(const fs::path& out, const std::string& key)
{
    std::printf("--- Test 1: ModifyImpl on synthetic v31 metadata\n");
    fs::path editor = out / "Editor";
    fs::path mainDir = out / "Android" / "unityLibrary" / "src" / "main";
    fs::path meta = mainDir / "assets" / "bin" / "Data" / "Managed" / "Metadata" / "global-metadata.dat";
    std::vector<uint8_t> before = ReadAll(meta);
    std::vector<uint8_t> so64 = ReadAll(mainDir / "jniLibs" / "arm64-v8a" / "libunity.so");
    std::vector<uint8_t> so32 = ReadAll(mainDir / "jniLibs" / "armeabi-v7a" / "libunity.so");

    g_Log.clear();
    mf::ModifyImpl(meta.generic_u8string(), editor.generic_u8string(), key);
    Check(g_Log.size() == 1 && g_Log[0].first == "Success" && g_Log[0].second == 0, "Modify logs only Success (info)");

    std::vector<uint8_t> after = ReadAll(meta);
    int32_t s;
    std::memcpy(&s, after.data(), 4);
    int64_t fileSize = -static_cast<int64_t>(s) - 192943;
    int32_t l;
    std::memcpy(&l, after.data() + fileSize - 4, 4);
    int64_t encLen = static_cast<int64_t>(l) + 401871;
    int64_t bodyStart = fileSize - 4 - static_cast<int64_t>(before.size() - 256);
    int64_t tail = static_cast<int64_t>(after.size()) - fileSize;
    Check(bodyStart >= 5000 && bodyStart <= 6000 && bodyStart % 4 == 0, "R1 in [5000,6000], multiple of 4: " + std::to_string(bodyStart));
    Check(tail >= 100 && tail <= 1000 && tail % 4 == 0, "tail pad in [100,1000], multiple of 4: " + std::to_string(tail));
    Check(encLen % 4 == 0 && encLen > 256, "encLen = " + std::to_string(encLen));
    bool fillerOk = true;
    for (int64_t i = 4 + encLen; i < bodyStart; ++i)
        fillerOk = fillerOk && after[static_cast<size_t>(i)] != 255;
    for (int64_t i = fileSize; i < static_cast<int64_t>(after.size()); ++i)
        fillerOk = fillerOk && after[static_cast<size_t>(i)] != 255;
    Check(fillerOk, "filler bytes never 255");

    Check(ReadAll(mainDir / "jniLibs" / "arm64-v8a" / "libunity.so") == ExpectedPatch(so64, key), "arm64-v8a libunity.so patched");
    Check(ReadAll(mainDir / "jniLibs" / "armeabi-v7a" / "libunity.so") == ExpectedPatch(so32, key), "armeabi-v7a libunity.so patched");
}

static void Test2(const fs::path& out)
{
    std::printf("--- Test 2: PatchPlayerExportName\n");
    fs::path bin = out / "Test2" / "UnityPlayer.dll";
    std::vector<uint8_t> orig = SyntheticBinary({100, 1500}, {800});

    WriteAll(bin, orig);
    mf::PatchPlayerExportName(bin.generic_u8string(), "ABCDEFGHIJKLMNOP");
    std::vector<uint8_t> got = ReadAll(bin);
    std::vector<uint8_t> want = orig;
    const char rep[] = "aGHIJK_wasting_your_life"; // 24 + NUL
    std::memcpy(want.data() + 100, rep, 25);
    std::memcpy(want.data() + 1500, rep, 25);
    Check(got == want, "two needles replaced by 25 bytes, trailing 4 needle bytes and the no-NUL copy untouched");
    Check(std::memcmp(got.data() + 125, "ies", 4) == 0, "bytes 25..28 of the match keep \"ies\\0\"");

    WriteAll(bin, orig);
    mf::PatchPlayerExportName(bin.generic_u8string(), "ABCDEFGH");
    got = ReadAll(bin);
    want = orig;
    std::memcpy(want.data() + 100, "aGH_wasting_your_life", 22);
    std::memcpy(want.data() + 1500, "aGH_wasting_your_life", 22);
    Check(got == want, "8-char key: substr(6,5) = \"GH\", 22-byte replacement");

    WriteAll(bin, orig);
    bool threw = false;
    try {
        mf::PatchPlayerExportName(bin.generic_u8string(), "ABCDE");
    } catch (const std::out_of_range&) {
        threw = true;
    }
    Check(threw && ReadAll(bin) == orig, "key shorter than 6 throws out_of_range, file untouched");

    threw = false;
    try {
        mf::PatchPlayerExportName((out / "Test2" / "missing.so").generic_u8string(), "ABCDE");
    } catch (...) {
        threw = true;
    }
    Check(!threw && !fs::exists(out / "Test2" / "missing.so"), "missing binary: returns before the key check, nothing created");
}

static fs::path MakeRestoreRoot(const fs::path& root, bool withBackups)
{
    fs::path vm = root / "Editor" / "Data" / "il2cpp" / "libil2cpp" / "vm";
    fs::create_directories(vm);
    WriteText(vm / "MSuEncLib.h", "h");
    WriteText(vm / "MSuEncLib.cpp", "cpp");
    const fs::path files[] = {vm / "GlobalMetadata.cpp", vm / "GlobalMetadataFileInternals.h",
                              vm.parent_path() / "il2cpp-api-functions.h", vm.parent_path() / "il2cpp-api.cpp"};
    for (const fs::path& f : files) {
        WriteText(f, "patched " + f.filename().string());
        if (withBackups)
            WriteText(f.string() + "o", "original " + f.filename().string());
    }
    return vm;
}

static void Test3(const fs::path& out)
{
    std::printf("--- Test 3: RestoreImpl\n");
    g_Log.clear();
    fs::path root = out / "Test3" / "Full";
    fs::path vm = MakeRestoreRoot(root, true);
    bool ok = mf::RestoreImpl(root.generic_u8string());
    Check(ok, "all backups: returns true");
    Check(!fs::exists(vm / "MSuEncLib.h") && !fs::exists(vm / "MSuEncLib.cpp"), "MSuEncLib.h/.cpp removed");
    Check(ReadText(vm / "GlobalMetadata.cpp") == "original GlobalMetadata.cpp" &&
              ReadText(vm / "GlobalMetadataFileInternals.h") == "original GlobalMetadataFileInternals.h" &&
              ReadText(vm.parent_path() / "il2cpp-api-functions.h") == "original il2cpp-api-functions.h" &&
              ReadText(vm.parent_path() / "il2cpp-api.cpp") == "original il2cpp-api.cpp",
          "four originals restored from backups");
    Check(!fs::exists(vm / "GlobalMetadata.cppo") && !fs::exists(vm.parent_path() / "il2cpp-api.cppo"), "backups consumed by rename");

    root = out / "Test3" / "MissingBackup";
    vm = MakeRestoreRoot(root, true);
    fs::remove(vm.parent_path() / "il2cpp-api.cppo");
    ok = mf::RestoreImpl(root.generic_u8string());
    Check(!ok, "one backup missing: returns false");
    Check(!fs::exists(vm / "MSuEncLib.h") && !fs::exists(vm / "MSuEncLib.cpp"), "MSuEncLib files still removed before the backup check");
    Check(ReadText(vm / "GlobalMetadata.cpp") == "patched GlobalMetadata.cpp" && fs::exists(vm / "GlobalMetadata.cppo"),
          "nothing renamed");

    ok = mf::RestoreImpl((out / "Test3" / "NoEditor").generic_u8string());
    Check(!ok, "no vm directory: returns false");
    Check(g_Log.empty(), "Restore writes no log messages");
}

static void ExpectOnlyError(const std::string& want, const std::string& what)
{
    bool ok = g_Log.size() == 1 && g_Log[0].first == want && g_Log[0].second == 2;
    Check(ok, what + (g_Log.empty() ? std::string(" (no message)") : " -> \"" + g_Log[0].first + "\""));
}

static void Test4(const fs::path& out)
{
    std::printf("--- Test 4: ModifyImpl error paths\n");
    fs::path root = out / "Test4";
    fs::path meta = root / "Metadata" / "global-metadata.dat";
    WriteAll(meta, std::vector<uint8_t>(64, 0));
    fs::path editor = root / "Editor";
    fs::path vm = editor / "Editor" / "Data" / "il2cpp" / "libil2cpp" / "vm";

    g_Log.clear();
    mf::ModifyImpl((root / "nope.dat").generic_u8string(), editor.generic_u8string(), "key12345678");
    ExpectOnlyError("Wrong/invalid editor path (21)", "metadata missing");

    g_Log.clear();
    mf::ModifyImpl(meta.generic_u8string(), editor.generic_u8string(), "key12345678");
    ExpectOnlyError("Wrong/invalid editor path (22)", "vm missing");

    fs::create_directories(vm);
    g_Log.clear();
    mf::ModifyImpl(meta.generic_u8string(), editor.generic_u8string(), "key\xC3\xA9" "12345678");
    ExpectOnlyError("Invalid encryption key (only ASCII)", "non-ASCII key");

    g_Log.clear();
    mf::ModifyImpl(meta.generic_u8string(), editor.generic_u8string(), "key12345678");
    ExpectOnlyError("Wrong/invalid editor path (23)", "patched .h missing");

    WriteText(vm / "GlobalMetadataFileInternals.h", "x");
    g_Log.clear();
    mf::ModifyImpl(meta.generic_u8string(), editor.generic_u8string(), "key12345678");
    ExpectOnlyError("Wrong/invalid editor path (24)", ".ho missing");
    Check(ReadAll(meta) == std::vector<uint8_t>(64, 0), "metadata untouched by the error paths");
}

static void TestExports()
{
    std::printf("--- Exports\n");
    char* v = GetVersion();
    Check(v != nullptr && std::strcmp(v, "1.1.9") == 0, "GetVersion returns \"1.1.9\"");
    FreeVersionStr(v);

    ResetDebugCallback();
    Check(mf::g_DebugCallback == nullptr, "ResetDebugCallback clears the callback");
    g_Log.clear();
    mf::LogError("silent");
    Check(g_Log.empty(), "no callback: nothing delivered");
    SetDebugCallback(&Capture);
    mf::LogInfo("i");
    mf::LogWarning("w");
    mf::LogError("e");
    Check(g_Log.size() == 3 && g_Log[0] == std::make_pair(std::string("i"), 0) &&
              g_Log[1] == std::make_pair(std::string("w"), 1) && g_Log[2] == std::make_pair(std::string("e"), 2),
          "log types 0/1/2 with strlen size");
}

int main(int argc, char** argv)
{
    if (argc < 3) {
        std::printf("usage: TestModifySide <out_dir> <enc_key>\n");
        return 2;
    }
    fs::path out = fs::u8path(argv[1]);
    std::string key = argv[2];
    mf::g_DebugCallback = &Capture;

    TestExports();
    Test1(out, key);
    Test2(out);
    Test3(out);
    Test4(out);

    std::printf("%s: %d failure(s)\n", g_Failures ? "FAILED" : "ALL PASSED", g_Failures);
    return g_Failures ? 1 : 0;
}
