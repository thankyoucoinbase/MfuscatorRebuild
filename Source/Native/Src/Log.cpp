// Debug-callback log helpers. Each forwards (msg, type, strlen(msg)) only when a callback is set.
#include "Mfuscator.h"

#include <cstring>

namespace mf {

// 0x1800016F0
void LogError(const char* msg)
{
    if (g_DebugCallback != nullptr)
        g_DebugCallback(msg, 2, std::strlen(msg));
}

// 0x180001720
void LogInfo(const char* msg)
{
    if (g_DebugCallback != nullptr)
        g_DebugCallback(msg, 0, std::strlen(msg));
}

// 0x180001750
void LogWarning(const char* msg)
{
    if (g_DebugCallback != nullptr)
        g_DebugCallback(msg, 1, std::strlen(msg));
}

} // namespace mf
