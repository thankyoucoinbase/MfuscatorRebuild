// Modify: post-build transform of global-metadata.dat and the player-binary export rename.
// Derived from the full disassembly Raw/0x180022D10_Mf_ModifyImpl.asm; addresses cite it.
#include "Mfuscator.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <random>

namespace mf {

namespace {

// 72-byte element of the original-header table (0x180023200..0x18002327B): name, type, heap int32.
struct HeaderField {
    std::string name;
    std::string type;
    int32_t* value;
};

// 32-bit wrapping add, matching the original's register arithmetic.
int32_t Add32(int32_t a, int32_t b)
{
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

// Fresh mt19937 seeded from random_device on every draw (0x18003E944 + inline seeding loop).
int DrawUniform(int lo, int hi)
{
    std::random_device rd;
    std::mt19937 gen(rd());
    return std::uniform_int_distribution<int>(lo, hi)(gen);
}

} // namespace

// 0x180028050
void PatchPlayerExportName(const std::string& binaryPath, const std::string& encKey)
{
    if (!FsExists(binaryPath))
        return;

    // 0x1800280A4..0x18002817B: "a" + encKey.substr(6, 5) + "_wasting_your_life" (throws if size < 6)
    std::string keyPart = encKey.substr(6, 5);
    std::string replacement = std::string("a") + keyPart + "_wasting_your_life";

    std::vector<uint8_t> data = ReadBinaryFile(binaryPath);

    // 0x180028287..0x18002830C: 28 characters plus a pushed NUL = 29-byte needle
    std::string needleText = "il2cpp_domain_get_assemblies";
    std::vector<uint8_t> needle(needleText.begin(), needleText.end());
    needle.push_back(0);

    // 0x180028319..0x1800283D2: replacement bytes plus a NUL
    std::string replacementCopy = replacement;
    std::vector<uint8_t> patch(replacementCopy.begin(), replacementCopy.end());
    patch.push_back(0);

    // 0x1800283ED..0x18002846E: search, overwrite only the replacement's bytes, resume after them
    auto cur = data.begin();
    while (cur != data.end()) {
        auto hit = std::search(cur, data.end(), needle.begin(), needle.end());
        if (hit == data.end())
            break;
        std::copy(patch.begin(), patch.end(), hit);
        cur = hit + static_cast<std::ptrdiff_t>(patch.size());
    }

    // 0x18002847D: written back even when nothing matched
    WriteBinaryFile(binaryPath, data);
}

// 0x180022D10
void ModifyImpl(const std::string& metadataPath, const std::string& editorPath, const std::string& encKey)
{
    // 0x180022D60
    if (!FsExists(metadataPath)) {
        LogError(MF_SO("Wrong/invalid editor path (21)"));
        return;
    }

    // 0x180022DA4..0x180022E30
    std::string vmDir = editorPath + g_PathSep + g_VmRelPath;
    if (!FsExists(vmDir)) {
        LogError(MF_SO("Wrong/invalid editor path (22)"));
        return;
    }

    // 0x180022E77
    if (!IsAsciiString(encKey)) {
        LogError(MF_SO("Invalid encryption key (only ASCII)"));
        return;
    }

    // 0x180022F2C..0x180022FEE
    std::string hdrPath = vmDir + g_PathSep + g_GMFileInternalsHName;
    if (!FsExists(hdrPath)) {
        LogError(MF_SO("Wrong/invalid editor path (23)"));
        return;
    }
    if (!FsExists(hdrPath + g_BackupSuffix)) {
        LogError(MF_SO("Wrong/invalid editor path (24)"));
        return;
    }

    // 0x180022FF8..0x18002301D: body start, [5000,5999] rounded up to a multiple of 4
    int64_t r1 = RandIntRange(5000, 6000);
    while (r1 & 3)
        ++r1;

    // 0x180023028..0x180023073
    std::vector<uint8_t> file = ReadBinaryFile(metadataPath);
    std::vector<std::string> origLines =
        SplitStructFields(ExtractStructBody(ReadTextFile(hdrPath + g_BackupSuffix), g_MetadataHeaderStructName));

    // 0x1800230C0..0x1800232D0: original header values in original field order. Only int32_t
    // fields consume 4 bytes; the read is unchecked against the file size, as in the original.
    std::vector<HeaderField> orig;
    size_t pos = 0;
    for (const std::string& line : origLines) {
        std::vector<std::string> tok = SplitString(line, std::string(" "));
        std::string type = tok[0];
        std::string name = tok[1].substr(0, tok[1].size() - 1);
        if (type == std::string("int32_t")) {
            int32_t* v = new int32_t;
            std::memcpy(v, file.data() + pos, 4);
            HeaderField rec{name, type, v};
            orig.push_back(rec);
            pos += 4;
        }
    }
    const size_t origHeaderSize = pos;

    // 0x1800232D4..0x18002330C
    std::vector<uint8_t> body(file.data() + origHeaderSize, file.data() + file.size());

    // 0x180023327..0x180023366
    int32_t sldOff = 0, sldSize = 0, strOff = 0, strSize = 0;
    std::vector<std::string> newLines =
        SplitStructFields(ExtractStructBody(ReadTextFile(hdrPath), g_MetadataHeaderStructName));

    // 0x1800233A6..0x180023B34: emit values in the patched (shuffled) order
    std::vector<uint8_t> rawHeader;
    size_t rawLen = 0;
    for (const std::string& line : newLines) {
        std::vector<std::string> tok = SplitString(line, std::string(" "));
        std::string type = tok[0];
        std::string name = tok[1].substr(0, tok[1].size() - 1);
        if (type != std::string("int32_t"))
            continue;

        // 0x1800234E8..0x18002358B: first record with same name and type and a value
        int32_t v = -1;
        bool randomize = true;
        for (const HeaderField& f : orig) {
            if (f.name == name && f.type == type && f.value != nullptr) {
                v = *f.value;
                // 0x180023663..0x18002376F
                randomize = v == -1 || name == std::string("sanity") || name == std::string("version");
                break;
            }
        }

        // 0x1800235C4..0x1800238B0: random original field of the same type, +4*k with k in [-16, 8]
        if (randomize) {
            const HeaderField* pick;
            for (;;) {
                int count = static_cast<int>(orig.size());
                pick = &orig[DrawUniform(0, count - 1)];
                if (pick->value != nullptr && pick->type == type)
                    break;
            }
            v = Add32(*pick->value, DrawUniform(-16, 8) * 4);
        }

        // 0x1800238B3..0x18002399D: "...Offset" fields are shifted to the new body start
        std::string suffix = "Offset";
        if (name.size() >= suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
            v = Add32(v, Add32(Add32(static_cast<int32_t>(r1), -static_cast<int32_t>(origHeaderSize)), -484));

        // 0x18002399F..0x180023A56
        if (name == "stringLiteralDataOffset")
            sldOff = v;
        else if (name == "stringLiteralDataSize")
            sldSize = v;
        else if (name == "stringOffset")
            strOff = v;
        else if (name == "stringSize")
            strSize = v;

        // 0x180023A5A..0x180023AE4
        rawHeader.resize(rawLen + 4);
        std::memcpy(rawHeader.data() + rawLen, &v, 4);
        rawLen += 4;
    }

    // 0x180023B49..0x180023B81
    for (HeaderField& f : orig) {
        if (f.value != nullptr) {
            delete f.value;
            f.value = nullptr;
        }
    }

    // 0x180023B83..0x180023B9A
    uint8_t* rh = rawHeader.data();
    std::swap(rh[0], rh[rawHeader.size() - 1]);
    rh[5] ^= 0x59;
    rh[9] ^= 0x27;

    // 0x180023BBA: Mf_MSEL_Encrypt 0x180037B80 with encKey.c_str()
    size_t encLen;
    uint8_t* enc = static_cast<uint8_t*>(MSEL_Encrypt(rh, rawLen, encKey.c_str(), &encLen));

    // 0x180023BC2
    if (static_cast<size_t>(r1) < encLen) {
        LogError(MF_SO("Out of memory"));
        std::free(enc);
        return;
    }

    // 0x180023C0B..0x180023C3E
    int64_t tailPad = RandIntRange(100, 1000);
    while (tailPad & 3)
        ++tailPad;
    const size_t total = body.size() + static_cast<size_t>(tailPad) + static_cast<size_t>(r1) + 4;

    // 0x180023C42..0x180023C82: zero-filled output. Deviation: 3 spare bytes so the dword store
    // of the last tail-filler step (0x180023E6A) stays inside the allocation; trimmed below.
    std::vector<uint8_t> out(total + 3, 0);
    uint8_t* o = out.data();

    // 0x180023C88
    int32_t word0 = Add32(Add32(static_cast<int32_t>(tailPad), -static_cast<int32_t>(total)), -192943);
    std::memcpy(o, &word0, 4);

    // 0x180023C99..0x180023CB3
    std::memcpy(o + 4, enc, encLen);
    std::free(enc);
    size_t w = encLen + 4;

    // 0x180023CB8..0x180023D8A: filler bytes in [0,254]. The original copies encLen bytes from the
    // one-byte stack variable (memcpy size r14) at every step; only the first byte of each copy
    // survives into the file. Deviation: a one-byte store (see Docs/Notes-ModifySide.md).
    if (static_cast<size_t>(r1) - encLen != 4) {
        size_t i = 0;
        do {
            if (w >= total)
                std::abort(); // R1 == encLen: the original's unsigned count wraps and overruns the heap
            uint8_t b = static_cast<uint8_t>(DrawUniform(0, 254));
            o[w] = b;
            ++w;
            ++i;
        } while (i < static_cast<size_t>(r1) - encLen - 4);
    }

    // 0x180023D94..0x180023DAE
    std::memcpy(o + w, body.data(), body.size());
    w += body.size();

    // 0x180023DB1..0x180023DC1
    int32_t lenWord = Add32(static_cast<int32_t>(encLen), -401871);
    std::memcpy(o + w, &lenWord, 4);
    w += 4;

    // 0x180023DC5..0x180023E74: tail filler, one dword store per one-byte step
    uint32_t tailWord = 0;
    for (int64_t n = tailPad; n != 0; --n) {
        uint8_t b = static_cast<uint8_t>(DrawUniform(0, 254));
        tailWord = (tailWord & 0xFFFFFF00u) | b;
        std::memcpy(o + w, &tailWord, 4);
        ++w;
    }
    out.resize(total);
    o = out.data();

    // 0x180023E7A..0x180023EB8: unchecked signed 32-bit bounds, as in the original
    {
        int32_t i = 0;
        for (int64_t p = Add32(sldOff, 484); p < Add32(Add32(sldSize, 484), sldOff); ++p, ++i)
            o[p] ^= static_cast<uint8_t>(13 - i);
    }
    // 0x180023EBA..0x180023EF5
    {
        int32_t i = 0;
        for (int64_t p = Add32(strOff, 484); p < Add32(Add32(strSize, 484), strOff); ++p, ++i)
            o[p] ^= static_cast<uint8_t>(i + 95);
    }

    // 0x180023EF7..0x180023FB0: "Size difference: " + w + "-" + total (plain literals)
    if (w != total) {
        std::string totalText = std::to_string(total);
        std::string writtenText = std::to_string(w);
        LogError((std::string("Size difference: ") + writtenText + '-' + totalText).c_str());
        return;
    }

    // 0x1800240B0
    WriteBinaryFile(metadataPath, out);

    // 0x1800240BA..0x180024182: directory of the metadata file
    std::string dataDir = metadataPath;
    {
        std::string datName = "global-metadata.dat";
        size_t at = dataDir.find(datName, 0);
        if (at != std::string::npos)
            dataDir.replace(at, 19, std::string());
    }

    // 0x18002422C..0x1800246D2: Android player libraries
    std::string jniLibs = dataDir + "../../../../../jniLibs";
    if (FsExists(jniLibs)) {
        for (const std::filesystem::directory_entry& entry :
             std::filesystem::directory_iterator(std::filesystem::path(jniLibs))) {
            if (entry.is_directory())
                PatchPlayerExportName(entry.path().string() + "/libunity.so", encKey);
        }
    }

    // 0x1800246D7..0x18002493C: Windows and Linux players
    PatchPlayerExportName(dataDir + "../../../UnityPlayer.dll", encKey);
    PatchPlayerExportName(dataDir + "../../../UnityPlayer.so", encKey);

    // 0x1800249B5
    LogInfo(MF_SO("Success"));
}

} // namespace mf
