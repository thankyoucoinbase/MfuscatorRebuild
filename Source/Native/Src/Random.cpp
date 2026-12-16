// Randomness helpers. Every draw builds a fresh std::mt19937 seeded with one std::random_device
// value and maps it through std::uniform_int_distribution (MSVC _Rng_from_urng_v2, Lemire
// multiply with rejection), exactly as the inlined code in each original function does.
#include "Mfuscator.h"

#include <algorithm>
#include <random>

namespace mf {

// Inlined pattern shared by all callers below: uniform in [lo, hi].
static int FreshUniform(int lo, int hi)
{
    std::random_device device;
    std::mt19937 engine(device());
    std::uniform_int_distribution<int> dist(lo, hi);
    return dist(engine);
}

// 0x180024F10. Uniform in [lo, hiExclusive - 1].
int RandIntRange(int lo, int hiExclusive)
{
    return FreshUniform(lo, hiExclusive - 1);
}

// 0x180037780. The length bound is redrawn before every character: the loop stops once
// the current length reaches a fresh uniform value in [9, 16].
std::string GenRandomIdentifier()
{
    std::string ident;
    size_t length = 0;
    while (length < static_cast<size_t>(FreshUniform(9, 16))) {
        int index = FreshUniform(0, static_cast<int>(g_IdentAlphabet.size()) - 1);
        ident.push_back(g_IdentAlphabet[index]);
        ++length;
    }
    return ident;
}

// 0x1800379B0
std::string GenUniqueIdentifier()
{
    std::string ident;
    do {
        ident = GenRandomIdentifier();
    } while (std::find(g_UsedIdentifiers.begin(), g_UsedIdentifiers.end(), ident) != g_UsedIdentifiers.end());
    g_UsedIdentifiers.push_back(ident);
    return ident;
}

// 0x180029960. Swaps each declaration with a random partner (possibly itself) through a
// unique placeholder identifier.
void ShuffleDeclarations(std::string& text, const std::vector<std::string>& decls)
{
    for (const std::string& decl : decls) {
        int index = FreshUniform(0, static_cast<int>(decls.size()) - 1);
        const std::string& partner = decls[index];
        if (text.find(decl, 0) == std::string::npos || text.find(partner, 0) == std::string::npos) {
            LogWarning("Swap()->\"!Contains\" (ignore this)");
            continue;
        }
        std::string placeholder = GenUniqueIdentifier();
        size_t pos = text.find(decl, 0);
        if (pos != std::string::npos)
            text.replace(pos, decl.size(), placeholder);
        ReplaceFirst(text, partner, decl);
        pos = text.find(placeholder, 0);
        if (pos != std::string::npos)
            text.replace(pos, placeholder.size(), partner);
    }
}

// 0x180021A60. `inserted` is cleared once per call (0x180021AC9), not per round: the forced
// insert after the last anchor only happens if no earlier insert happened in this call.
void InsertJunkDeclarations(std::string& text, const std::vector<std::string>& anchors,
                            const std::vector<std::string>& types, int minRounds, int maxRounds,
                            bool randomPerLine)
{
    size_t rounds = static_cast<size_t>(static_cast<int64_t>(RandIntRange(minRounds, maxRounds + 1)));
    bool inserted = false;
    for (size_t round = 0; round < rounds; ++round) {
        for (size_t i = 0; i < anchors.size(); ++i) {
            if (!randomPerLine || (!inserted && i == anchors.size() - 1) || RandIntRange(0, 2) == 1) {
                std::string ident = GenUniqueIdentifier();
                const std::string& type = types[FreshUniform(0, static_cast<int>(types.size()) - 1)];
                std::string junk = type + ' ' + ident + ';';
                ReplaceFirst(text, anchors[i], anchors[i] + '\n' + junk);
                inserted = true;
            }
        }
    }
}

} // namespace mf
