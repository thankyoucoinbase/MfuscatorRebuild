// String helpers: formatting, splitting, struct extraction and the C++ minifier.
#include "Mfuscator.h"

#include <cstdarg>
#include <cstdio>
#include <iterator>
#include <regex>

namespace mf {

// 0x18001D0A0. The format is a std::string taken by value (the callee destroys it); output is
// capped at 1023 characters by the fixed 1024-byte buffer.
std::string StringFormat(std::string format, ...)
{
    char buffer[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, 1024, format.c_str(), args);
    va_end(args);
    return std::string(buffer);
}

// 0x180021A20
bool IsAsciiString(const std::string& s)
{
    for (unsigned char c : s) {
        if (c > 0x7F)
            return false;
    }
    return true;
}

// 0x180029BD0
std::vector<std::string> SplitString(const std::string& s, const std::string& delim)
{
    std::vector<std::string> parts;
    size_t start = 0;
    size_t pos = s.find(delim, 0);
    while (pos != std::string::npos) {
        parts.push_back(s.substr(start, pos - start));
        start = pos + delim.size();
        pos = s.find(delim, start);
    }
    parts.push_back(s.substr(start));
    return parts;
}

// 0x180027FE0
bool ReplaceFirst(std::string& text, const std::string& from, const std::string& to)
{
    size_t pos = text.find(from, 0);
    if (pos == std::string::npos)
        return false;
    text.replace(pos, from.size(), to);
    return true;
}

// 0x180027270
std::string ExtractStructBody(const std::string& text, const std::string& name)
{
    // Both literals share one source line, as in the original (same S_O key 0x1B15E3FF5FD331B1).
    std::string pattern = std::string(MF_SO("typedef\\s+struct\\s+")) + name + MF_SO("\\s*\\{([^}]+)\\}\\s*") + name + ";";
    std::regex re(pattern, std::regex::ECMAScript);
    std::smatch match;
    if (!std::regex_search(text, match, re)) {
        LogError("Invalid struct");
        return std::string();
    }
    return match[1].str();
}

// 0x18001DA90
std::vector<std::string> SplitStructFields(std::string body)
{
    std::regex re(MF_SO("(\\w+\\s+\\w+;)"), std::regex::ECMAScript);
    std::smatch match;
    std::vector<std::string> fields;
    while (std::regex_search(body, match, re)) {
        fields.push_back(match[1].str());
        body = match.suffix().str();
    }
    return fields;
}

// Steps 1-5 of the minifier write through an output iterator with a std::string format
// (regex_replace 0x1800062C0); steps 6-11 use the string-returning overload with a C string.
static void ReplaceInto(std::string& text, const std::regex& re, const std::string& format)
{
    std::string out;
    std::regex_replace(std::back_inserter(out), text.begin(), text.end(), re, format);
    text = std::move(out);
}

// 0x180021F80
void MinifyCppSource(std::string& text)
{
    std::regex comments("(/\\*([^*]|[\\r\\n]|(\\*+([^*/]|[\\r\\n])))*\\*+/)|(//.*)", std::regex::ECMAScript);
    std::regex spaces(" {2,}", std::regex::ECMAScript);
    std::regex blankLines("\\n{2,}", std::regex::ECMAScript);

    ReplaceInto(text, comments, std::string(""));
    {
        std::regex cr("\\r", std::regex::ECMAScript);
        ReplaceInto(text, cr, std::string("\n"));
    }
    ReplaceInto(text, spaces, std::string(" "));
    ReplaceInto(text, blankLines, std::string("\n"));
    {
        std::regex lineIndent("\\n ", std::regex::ECMAScript);
        ReplaceInto(text, lineIndent, std::string("\n"));
    }
    {
        std::regex escapedNewline("\\\\n", std::regex::ECMAScript);
        text = std::regex_replace(text, escapedNewline, " ");
    }
    {
        std::regex joinLines("^(?!#)(.*)(\\n)", std::regex::ECMAScript);
        text = std::regex_replace(text, joinLines, "$1 ");
    }
    {
        std::regex typedefs("\\s+typedef", std::regex::ECMAScript);
        text = std::regex_replace(text, typedefs, "\ntypedef");
    }
    {
        std::regex hash("#", std::regex::ECMAScript);
        text = std::regex_replace(text, hash, "\n#");
    }
    {
        std::regex trailingSpace(" \\n", std::regex::ECMAScript);
        text = std::regex_replace(text, trailingSpace, "\n");
    }
    text = std::regex_replace(text, blankLines, "\n");
}

} // namespace mf
