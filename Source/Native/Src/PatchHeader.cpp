// Randomizes the Il2CppGlobalMetadataHeader layout in GlobalMetadataFileInternals.h.
#include "Mfuscator.h"
#include "Payloads.inc"

#include <iterator>
#include <regex>

namespace mf {

static void RegexReplaceInPlace(std::string& text, const std::regex& re, const std::string& format)
{
    std::string out;
    std::regex_replace(std::back_inserter(out), text.begin(), text.end(), re, format);
    text = std::move(out);
}

// 0x18001DF80. `experimental` is accepted but never read (rdx is overwritten at 0x18001DFCD).
void PatchMetadataHeaderStruct(std::string& text, bool experimental)
{
    (void)experimental;
    std::vector<std::string> fields = SplitString(std::string(MF_SO(MF_PAYLOAD_METADATA_HEADER_FIELDS)), "-");
    std::string body = ExtractStructBody(text, g_MetadataHeaderStructName);
    std::string shuffled = body;
    ShuffleDeclarations(shuffled, fields);
    InsertJunkDeclarations(shuffled, fields, { "int32_t" }, 3, 3, true);

    size_t pos = text.find(body, 0);
    if (pos != std::string::npos)
        text.replace(pos, body.size(), shuffled);

    {
        std::string format = MF_SO("typedef struct Il2CppGlobalMetadataHeader");
        std::regex re(MF_SO("#pragma\\s*pack\\(.*\\)\\s*typedef\\s*struct\\s*Il2CppGlobalMetadataHeader"), std::regex::ECMAScript);
        RegexReplaceInPlace(text, re, format);
    }
    {
        std::string format = "Il2CppGlobalMetadataHeader;";
        std::regex re(MF_SO("Il2CppGlobalMetadataHeader;\\s*#pragma\\s*pack\\(.*\\)"), std::regex::ECMAScript);
        RegexReplaceInPlace(text, re, format);
    }

    MinifyCppSource(text);
}

} // namespace mf
