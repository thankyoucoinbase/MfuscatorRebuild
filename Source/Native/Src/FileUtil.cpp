// File and filesystem helpers. Every path is a UTF-8 std::string converted to UTF-16 with a fresh
// wstring_convert<codecvt_utf8_utf16<wchar_t>> (ctor 0x180009C00) per call, as in the original.
#include "Mfuscator.h"

#include <codecvt>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <locale>

namespace mf {

namespace {

using Utf8Converter = std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>, wchar_t>;

std::wstring ToWide(Utf8Converter& conv, const std::string& utf8)
{
    return conv.from_bytes(utf8.data(), utf8.data() + utf8.size());
}

} // namespace

// 0x18001CE30
bool FsExists(const std::string& utf8Path)
{
    Utf8Converter conv;
    std::filesystem::path p(ToWide(conv, utf8Path));
    return std::filesystem::exists(p);
}

// 0x18001CA00: copy_options::none, so CopyFileW(fail-if-exists) and filesystem_error if the target exists
void FsCopyFile(const std::string& from, const std::string& to)
{
    Utf8Converter conv;
    std::filesystem::path src(ToWide(conv, from));
    std::filesystem::path dst(ToWide(conv, to));
    std::filesystem::copy_file(src, dst, std::filesystem::copy_options::none);
}

// 0x18001CC60
void FsRemove(const std::string& utf8Path)
{
    Utf8Converter conv;
    std::filesystem::path p(ToWide(conv, utf8Path));
    std::filesystem::remove(p);
}

// 0x180027D90: __std_fs_rename = MoveFileExW(REPLACE_EXISTING | COPY_ALLOWED)
void FsRename(const std::string& from, const std::string& to)
{
    Utf8Converter conv;
    std::filesystem::path src(ToWide(conv, from));
    std::filesystem::path dst(ToWide(conv, to));
    std::filesystem::rename(src, dst);
}

// 0x180026CA0: text mode (in), whole stream through istreambuf_iterator, explicit close
std::string ReadTextFile(const std::string& path)
{
    Utf8Converter conv;
    std::wstring wpath = ToWide(conv, path);
    std::ifstream file;
    file.open(wpath);
    std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    file.close();
    return text;
}

// 0x18002A2A0: text mode (out only, truncates); CRT translates \n to \r\n
void WriteTextFile(const std::string& path, const std::string& text)
{
    Utf8Converter conv;
    std::wstring wpath = ToWide(conv, path);
    std::ofstream file;
    file.open(wpath, std::ios::out);
    file.write(text.c_str(), static_cast<std::streamsize>(text.size()));
    file.close();
}

// 0x1800267C0: binary, skipws cleared, size via seekg/tellg for reserve, then
// vector::insert(begin, istream_iterator<uint8_t>, {}) (formatted >> per byte)
std::vector<uint8_t> ReadBinaryFile(const std::string& path)
{
    Utf8Converter conv;
    std::wstring wpath = ToWide(conv, path);
    std::ifstream file(wpath, std::ios::binary);
    file.unsetf(std::ios::skipws);
    file.seekg(0, std::ios::end);
    std::streampos fileSize = file.tellg();
    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> data;
    data.reserve(static_cast<size_t>(static_cast<std::streamoff>(fileSize)));
    data.insert(data.begin(), std::istream_iterator<uint8_t>(file), std::istream_iterator<uint8_t>());
    file.close();
    return data;
}

// 0x180029EE0: binary | out (truncate)
void WriteBinaryFile(const std::string& path, const std::vector<uint8_t>& data)
{
    Utf8Converter conv;
    std::wstring wpath = ToWide(conv, path);
    std::ofstream file;
    file.open(wpath, std::ios::binary | std::ios::out);
    file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    file.close();
}

} // namespace mf
