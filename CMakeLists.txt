cmake_minimum_required(VERSION 3.20)
project(Mfuscator LANGUAGES C CXX)

# The original: x64 MSVC (linker 14.40), static CRT/STL, no PDB path, 7 C exports.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

file(GLOB MF_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/Source/Native/Src/*.cpp)

add_library(Mfuscator SHARED
    ${MF_SOURCES}
    ${CMAKE_SOURCE_DIR}/Source/Native/ThirdParty/MSuEncLib.cpp)
target_include_directories(Mfuscator PRIVATE
    ${CMAKE_SOURCE_DIR}/Source/Native/Include
    ${CMAKE_SOURCE_DIR}/Source/Native/Generated)
target_compile_definitions(Mfuscator PRIVATE UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS
    _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING)
# /constexpr:steps: S_O encrypts the 5 KB payload literals at compile time.
target_compile_options(Mfuscator PRIVATE /W3 /EHsc /utf-8 /permissive- /constexpr:steps10000000 /GS /guard:cf)
target_link_options(Mfuscator PRIVATE /GUARD:CF)
