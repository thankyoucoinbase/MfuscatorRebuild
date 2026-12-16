// Rewrites libil2cpp/vm/GlobalMetadata.cpp to load the encrypted metadata layout.
#include "Mfuscator.h"

#include <iterator>
#include <regex>
#include <sstream>

namespace mf {

// Each of these was a separate S_O wrapper function in the original (0x18000BC50..0x18000BE00).
static const char* StrWinmmDll()              { return MF_SO("S_O(\"winmm.dll\")"); }                 // 0x18000BC50
static const char* StrWininetDll()            { return MF_SO("S_O(\"wininet.dll\")"); }               // 0x18000BC80
static const char* StrWinhttpDll()            { return MF_SO("S_O(\"winhttp.dll\")"); }               // 0x18000BCB0
static const char* StrCloseRawHeaderSize()    { return MF_SO(", &rawHeaderSize);\n"); }               // 0x18000BCE0
static const char* StrStructStatBuffer()      { return MF_SO("struct stat buffer;\n"); }              // 0x18000BD10
static const char* StrSOCloseRawHeaderSize()  { return MF_SO("\"), &rawHeaderSize);\n"); }            // 0x18000BD40
static const char* StrLoadMetadataFileCast()  { return MF_SO("s_GlobalMetadata = vm::MetadataLoader::LoadMetadataFile((const char*)"); } // 0x18000BD70
static const char* StrMselDecryptCast()       { return MF_SO("uint8_t* rawHeader = (uint8_t*)MSEL_Decrypt((const void*)rawEncHeader, encHeaderSize, (const char*)"); } // 0x18000BDA0
static const char* StrMselDecryptSO()         { return MF_SO("uint8_t* rawHeader = (uint8_t*)MSEL_Decrypt((const void*)rawEncHeader, encHeaderSize, (const char*)S_O(\""); } // 0x18000BDD0
static const char* StrMelonLoader()           { return MF_SO("MelonLoader"); }                        // 0x18000BE00

// regex_replace through an output iterator with a std::string format (0x1800062C0).
static void RegexReplaceInto(std::string& text, const std::regex& re, const std::string& format)
{
    std::string out;
    std::regex_replace(std::back_inserter(out), text.begin(), text.end(), re, format);
    text = std::move(out);
}

// 0x18001E930
void PatchGlobalMetadataCpp(std::string& text, const std::string& encKey, bool experimental)
{
    // 1. Metadata file name.
    std::string loadLine;
    if (experimental) {
        std::string tail = "\"));";
        loadLine = std::string(MF_SO("s_GlobalMetadata = vm::MetadataLoader::LoadMetadataFile((const char*)S_O(\"")) + g_GlobalMetadataDatName + tail;
    } else {
        std::string name = GenUniqueIdentifier();
        loadLine = GenXorByteArrayCode(name, g_GlobalMetadataDatName);
        std::string tail = ");";
        loadLine += std::string(StrLoadMetadataFileCast()) + name + tail;
    }
    {
        std::string original = std::string(MF_SO("s_GlobalMetadata = vm::MetadataLoader::LoadMetadataFile(\"")) + g_GlobalMetadataDatName + "\");";
        size_t pos = text.find(original, 0);
        if (pos != std::string::npos)
            text.replace(pos, original.size(), loadLine);
    }

    // 2. MSuEncLib include.
    {
        std::string format = std::string(MF_SO("#include \"vm/")) + g_MSuEncLibHName + "\"\n$1";
        std::regex re(MF_SO("(#include \"GlobalMetadataFileInternals\\.h\")"), std::regex::ECMAScript);
        text = std::regex_replace(text, re, format);
    }

    // 3. Encrypted-header loader (ostringstream 0x18001EFFA..0x18001F542).
    std::ostringstream loader;
    loader << MF_SO("int32_t fileSize = -(*(int32_t*)s_GlobalMetadata) - 192943;\n");
    loader << MF_SO("uint8_t* encHeaderSizePos = (uint8_t*)s_GlobalMetadata + fileSize;\n");
    loader << MF_SO("encHeaderSizePos -= 36; encHeaderSizePos += 32;\n");
    loader << MF_SO("int32_t encHeaderSize = (*(int32_t*)encHeaderSizePos) + 402004 - 133;\n");
    loader << MF_SO("uint8_t* rawEncHeader = (uint8_t*)malloc(encHeaderSize);\n");
    loader << MF_SO("memcpy(rawEncHeader, (uint8_t*)s_GlobalMetadata + 15 - 11, encHeaderSize);\n");
    loader << MF_SO("size_t rawHeaderSize;\n");
    if (experimental) {
        loader << StrMselDecryptSO() << encKey << StrSOCloseRawHeaderSize();
    } else {
        std::string keyName = GenUniqueIdentifier();
        loader << GenXorByteArrayCode(keyName, encKey);
        loader << StrMselDecryptCast() << keyName << StrCloseRawHeaderSize();
    }
    loader << MF_SO("uint8_t tempByte = rawHeader[rawHeaderSize - 1]; rawHeader[rawHeaderSize - 1] = rawHeader[0]; rawHeader[0] = tempByte;\n");
    loader << MF_SO("free(rawEncHeader);\n");
    loader << MF_SO("rawHeader[9] ^= 39; rawHeader[5] ^= 89;\n");
    loader << MF_SO("s_GlobalMetadataHeader = (const ") << g_MetadataHeaderStructName << MF_SO("*)rawHeader;\n");
    loader << MF_SO("stringLiteralData_M = (uint8_t*)malloc(s_GlobalMetadataHeader->stringLiteralDataSize);\n");
    loader << MF_SO("strings_M = (uint8_t*)malloc(s_GlobalMetadataHeader->stringSize);\n");
    loader << MF_SO("memcpy(stringLiteralData_M, (uint8_t*)s_GlobalMetadata + s_GlobalMetadataHeader->stringLiteralDataOffset, s_GlobalMetadataHeader->stringLiteralDataSize);\n");
    loader << MF_SO("memcpy(strings_M, (uint8_t*)s_GlobalMetadata + s_GlobalMetadataHeader->stringOffset, s_GlobalMetadataHeader->stringSize);\n");
    loader << MF_SO("for (int32_t i = 0; i < s_GlobalMetadataHeader->stringLiteralDataSize; i++) stringLiteralData_M[i] ^= 4 + -i + 9;\n");
    loader << MF_SO("for (int32_t i = 0; i < s_GlobalMetadataHeader->stringSize; i++) strings_M[i] ^= 95 + i;\n");
    {
        std::string loaderText = loader.str();
        // Suffix and prefix share one source line, as in the original (same S_O key 0xD385D54713E1DBF3).
        std::string suffix = MF_SO("*)s_GlobalMetadata;"); std::string prefix = MF_SO("s_GlobalMetadataHeader = (const ");
        ReplaceFirst(text, prefix + g_MetadataHeaderStructName + suffix, loaderText);
    }

    // 4. Decoded string buffers.
    {
        std::string format = MF_SO("$1\nuint8_t* stringLiteralData_M;\nuint8_t* strings_M;"); std::regex re(MF_SO("(void *\\* *s_GlobalMetadata;)"), std::regex::ECMAScript);
        text = std::regex_replace(text, re, format);
    }
    // 5. String literal data accessor.
    {
        std::string format = MF_SO("(const char*)stringLiteralData_M"); std::regex re(MF_SO("\\(const *char\\*\\) *s_GlobalMetadata *\\+ *s_GlobalMetadataHeader->stringLiteralDataOffset"), std::regex::ECMAScript);
        text = std::regex_replace(text, re, format);
    }
    // 6. String accessor.
    {
        std::string format = MF_SO("return ((const char*)((const char*)strings_M)) + index;"); std::regex re(MF_SO("return *MetadataOffset *< *const *char\\* *> *\\( *s_GlobalMetadata *, *s_GlobalMetadataHeader->stringOffset *, *index *\\) *;"), std::regex::ECMAScript);
        text = std::regex_replace(text, re, format);
    }
    // 7. Free the buffers on unload.
    {
        std::string format = MF_SO("$1\nfree(stringLiteralData_M);\nfree(strings_M);"); std::regex re(MF_SO("(vm::MetadataLoader::UnloadMetadataFile *\\( *s_GlobalMetadata *\\) *;)"), std::regex::ECMAScript);
        text = std::regex_replace(text, re, format);
    }
    // 8. Strip asserts.
    {
        std::regex re(MF_SO("IL2CPP_ASSERT\\(.*\\);"), std::regex::ECMAScript);
        text = std::regex_replace(text, re, "");
    }
    {
        std::regex re(MF_SO("Assert\\(.*\\);"), std::regex::ECMAScript);
        text = std::regex_replace(text, re, "");
    }
    // 9. Offset bias.
    {
        std::string format = MF_SO("($1 + 484)"); std::regex re(MF_SO("(s_GlobalMetadataHeader->[A-z]+Offset)(?=[ ,)])"), std::regex::ECMAScript);
        text = std::regex_replace(text, re, format);
    }

    // 10. Anti-tamper (experimental only).
    if (experimental) {
        {
            std::string format = MF_SO("$1\n#include <fstream>\n#include <sys/stat.h>");
            std::regex re(MF_SO("(#include \"GlobalMetadataFileInternals\\.h\")"), std::regex::ECMAScript);
            text = std::regex_replace(text, re, format);
        }

        std::vector<std::string> probes;
        probes.push_back(std::string(MF_SO("S_O(\"version.dll\")")));
        probes.push_back(std::string(MF_SO("S_O(\"dobby.dll\")")));
        probes.push_back(std::string(StrWinhttpDll()));
        probes.push_back(std::string(StrWinmmDll()));
        probes.push_back(std::string(StrWininetDll()));
        std::string melonName = GenUniqueIdentifier();
        probes.push_back(melonName);

        std::ostringstream guard;
        guard << StrStructStatBuffer();
        guard << GenXorByteArrayCode(melonName, std::string(StrMelonLoader()));

        guard << "if (";
        size_t index = 0;
        for (const std::string& probe : probes) {
            guard << MF_SO("(stat((const char*)") << probe << MF_SO(", &buffer) == 0)");
            if (index != probes.size() - 1)
                guard << " || ";
            ++index;
        }
        guard << ") {\n";
        guard << MF_SO("\treturn true;\n");
        guard << "}\n";

        guard << "if (";
        index = 0;
        for (const std::string& probe : probes) {
            guard << MF_SO("!(stat((const char*)") << probe << MF_SO(", &buffer) == 0)");
            if (index != probes.size() - 1)
                guard << " && ";
            ++index;
        }
        guard << ") {\n";
        guard << MF_SO("\tProcessIl2CppTypeDefinitions(InitializeTypeHandle, InitializeGenericParameterHandle);\n");
        guard << "}";

        std::string guardText = guard.str();
        ReplaceFirst(text, "ProcessIl2CppTypeDefinitions(InitializeTypeHandle, InitializeGenericParameterHandle);", guardText);
    }

    // 11. Il2CppImageGlobalMetadata fields: shuffle, then 1..2 junk rounds.
    std::vector<std::string> decls = {
        MF_SO("TypeDefinitionIndex typeStart;"),
        MF_SO("TypeDefinitionIndex exportedTypeStart;"),
        MF_SO("CustomAttributeIndex customAttributeStart;"),
        MF_SO("const Il2CppImage* image;"),
        MF_SO("MethodIndex entryPointIndex;"),
    };
    ShuffleDeclarations(text, decls);
    InsertJunkDeclarations(text, decls,
                           { "TypeDefinitionIndex", "const Il2CppImage*", "MethodIndex", "CustomAttributeIndex" },
                           1, 2, true);

    // 12. Static globals: shuffle, then exactly 2 junk rounds.
    decls = {
        MF_SO("static Il2CppClass** s_TypeInfoTable = NULL;"),
        MF_SO("static Il2CppImageGlobalMetadata* s_MetadataImagesTable = NULL;"),
        MF_SO("static const Il2CppGlobalMetadataHeader* s_GlobalMetadataHeader;"),
        MF_SO("static void* s_GlobalMetadata;"),
        MF_SO("static const Il2CppGenericMethod** s_GenericMethodTable = NULL;"),
        MF_SO("static const MethodInfo** s_MethodInfoDefinitionTable = NULL;"),
        MF_SO("static Il2CppClass** s_TypeInfoDefinitionTable = NULL;"),
        MF_SO("static int32_t s_MetadataImagesCount = 0;"),
        MF_SO("static Il2CppString** s_StringLiteralTable = NULL;"),
    };
    ShuffleDeclarations(text, decls);
    InsertJunkDeclarations(text, decls,
                           {
                               MF_SO("static const Il2CppGlobalMetadataHeader*"),
                               MF_SO("static void*"),
                               MF_SO("static const Il2CppGenericMethod**"),
                               MF_SO("static Il2CppString**"),
                           },
                           2, 2, true);

    // 13. Minify.
    MinifyCppSource(text);

    // 14. Signature marker.
    {
        std::string marked = MF_SO("/* https://youtu.be/OCsMKypvmB0 */ bool il2cpp::vm::GlobalMetadata::Initialize(int32_t* imagesCount, int32_t* assembliesCount)");
        std::string signature = MF_SO("bool il2cpp::vm::GlobalMetadata::Initialize(int32_t* imagesCount, int32_t* assembliesCount)");
        size_t pos = text.find(signature, 0);
        if (pos != std::string::npos)
            text.replace(pos, signature.size(), marked);
    }

    // 15. S_O header after minify (experimental only), so it stays multi-line.
    if (experimental) {
        std::string format = std::string("$1\n") + g_StringObfHeaderSource;
        std::regex re(MF_SO("(#include \"GlobalMetadataFileInternals\\.h\")"), std::regex::ECMAScript);
        RegexReplaceInto(text, re, format);
    }
}

} // namespace mf
