// Emits C++ that rebuilds a string from a XOR-encoded byte array at runtime.
#include "Mfuscator.h"

#include <sstream>

namespace mf {

// 0x18001D1C0. Encoding: enc[i] = (plain + '\0')[i] ^ (uint8)(i + K - IDX), then enc[IDX] and
// enc[0] are swapped. The emitted code undoes the swap, then XORs with K + (I - IDX).
std::string GenXorByteArrayCode(const std::string& name, const std::string& plain)
{
    if (!IsAsciiString(plain)) {
        LogError("A non-ASCII string slipped through somewhere");
        return std::string();
    }

    std::vector<char> source(plain.begin(), plain.end());
    source.push_back('\0');
    std::vector<unsigned char> encoded(source.size());

    int key = RandIntRange(1, 0x7FFFFFFF);
    int swapIndex = RandIntRange(0, static_cast<int>(encoded.size()));
    for (size_t i = 0; i < encoded.size(); ++i)
        encoded[i] = static_cast<unsigned char>(source[i] ^ static_cast<char>(i + (key - swapIndex)));
    unsigned char first = encoded[swapIndex];
    encoded[swapIndex] = encoded[0];
    encoded[0] = first;

    std::string tmpName = GenUniqueIdentifier();
    std::string lenName = GenUniqueIdentifier();
    std::string idxName = GenUniqueIdentifier();

    // Bytes go through ostream::operator<<(int) (num_put long, decimal), joined by ", ".
    std::ostringstream bytes;
    for (size_t i = 0; i < encoded.size(); ++i) {
        bytes << static_cast<int>(encoded[i]);
        if (i != encoded.size() - 1)
            bytes << ", ";
    }
    std::string byteList = bytes.str();

    return StringFormat(std::string(MF_SO("unsigned char %s[] = { %s };\nunsigned char %s = %s[%i];\n%s[%i] = %s[0];\n%s[0] = %s;\nint %s = sizeof(%s) / sizeof(unsigned char);\nfor (int %s = 0; %s < %s; %s++) {\n\t%s[%s] ^= %i + (%s - %i);\n}\n")),
                        name.c_str(), byteList.c_str(),
                        tmpName.c_str(), name.c_str(), swapIndex,
                        name.c_str(), swapIndex, name.c_str(),
                        name.c_str(), tmpName.c_str(),
                        lenName.c_str(), name.c_str(),
                        idxName.c_str(), idxName.c_str(), lenName.c_str(), idxName.c_str(),
                        name.c_str(), idxName.c_str(), key, idxName.c_str(), swapIndex);
}

} // namespace mf
