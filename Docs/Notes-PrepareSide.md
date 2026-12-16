# Prepare side (owner A) - notes

Updated 2026-12-16. Scope: TextUtil.cpp, Random.cpp, XorArray.cpp, PatchHeader.cpp,
PatchGlobalMetadata.cpp, Prepare.cpp in `Source/Native/Src`. Authority: `Decompiled/Native/Raw`,
cross-checked in IDA (read-only).

## Header change

- `StringFormat` (0x18001D0A0) is now `std::string StringFormat(std::string format, ...)`.
  The raw code takes the format as a `std::string` by value: the callee frees it at the end.
  Callers that pass `const char*` still compile. `va_start` on a by-value class parameter
  works under MSVC, which is what the original relies on.

## Per function

| Function | Address | Matched | Uncertain / deviation |
|---|---|---|---|
| StringFormat | 0x18001D0A0 | vsnprintf into `char[1024]`, returns `std::string(buf)`; output over 1023 chars is truncated | The original calls `__stdio_common_vsprintf` with option flags; `vsnprintf` gives the same output for these formats |
| IsAsciiString | 0x180021A20 | Every byte must be <= 0x7F; an empty string passes | - |
| SplitString | 0x180029BD0 | find/substr loop, last piece always pushed | - |
| ReplaceFirst | 0x180027FE0 | find, then replace; returns whether a match was found | - |
| ExtractStructBody | 0x180027270 | ECMAScript regex, `m[1]`; plain `"Invalid struct"` error and empty return | Both S_O parts sit on one line, so they share a key, as in the original |
| SplitStructFields | 0x18001DA90 | Body taken by value; `regex_search` + suffix loop | Not called by the prepare path (header fields come from the payload list) |
| MinifyCppSource | 0x180021F80 | 11 regex passes in order. 1-5 write through `back_inserter` with a std::string format; 6-11 use the string-returning overload. All literals are plain | - |
| RandIntRange | 0x180024F10 | Fresh `random_device` -> `mt19937` -> `uniform_int_distribution<int>(lo, hi-1)` | VS2022 14.44 `<random>` uses `_Rng_from_urng_v2` (Lemire), the same scheme as the inlined original |
| GenRandomIdentifier | 0x180037780 | Length bound redrawn from [9,16] before every character; index drawn from [0, alphabet-1], each on a fresh engine | - |
| GenUniqueIdentifier | 0x1800379B0 | Retries until the name is not in `g_UsedIdentifiers`, then appends it | - |
| ShuffleDeclarations | 0x180029960 | Partner drawn per element (may be itself); plain warning on a miss; swap goes through a placeholder | - |
| InsertJunkDeclarations | 0x180021A60 | Rounds = RandIntRange(min, max+1); insert rule `!random \|\| (!inserted && last) \|\| RandIntRange(0,2)==1` | Original quirk kept: `inserted` is cleared once per call (0x180021AC9), not once per round |
| GenXorByteArrayCode | 0x18001D1C0 | K in [1, 0x7FFFFFFE], IDX in [0, n-1]; enc = byte ^ (i+K-IDX); swap [IDX]<->[0]; names in the order TMP, LEN, I; bytes printed as decimal ints joined by `", "`; 21-arg format | - |
| PatchMetadataHeaderStruct | 0x18001DF80 | Field list from the payload split on "-"; shuffle and 3 junk int32_t rounds on a copy of the body; body replaced; both `#pragma pack` lines removed; minify | `experimental` is unused, as in the original |
| PatchGlobalMetadataCpp | 0x18001E930 | Steps 1-15 in the original order: load line, MSuEncLib include, loader ostringstream (both key branches), steps 4-9 regexes, experimental anti-tamper, image-field and static-global shuffle/junk, minify, Initialize marker, experimental S_O header after minify | The ten tiny S_O wrapper functions (0x18000BC50..0x18000BE00) are kept as static helpers. Prefix/suffix pairs that shared a key in the original share a source line |
| PrepareImpl | 0x180025020 | (11)/(12) checks; existence check order; short-circuit backup check; copy order GM, INT, APH, APC, then MSuEncLib .h/.cpp; always regenerates from the `o` backups; export renamed to `"a" + key.substr(6,5) + "_wasting_your_life"` in both API files | `substr` throws `out_of_range` when the key is shorter than 6, as in the original (0x180025EA3). The two regex sites use separate MF_SO lines (separate keys) |

## Literals

- All 88 `MF_SO` literals were checked automatically. Each appears verbatim in
  `NativeAnalysis/Strings/strings.json` or `manual_strings.json`.
- Plain literals follow Verify_Logic.md section C and Hex-Rays inline strings.
  Examples: `"Invalid struct"`, the minifier regexes, `"-"`, `"int32_t"`, `"/../il2cpp-api*.h"`,
  `"_wasting_your_life"`, `" || "`, `" && "`, `"if ("`, `") {\n"`, `"}\n"`, `"}"`.

## Tests (Tests/PrepareSide)

How to run:
- `build.cmd` builds `Build/PrepareSideTest.exe`. It contains the six sources plus test-only
  stand-ins for the owner-B symbols.
- `Build\PrepareSideTest.exe "<Unity 2022.3.49f1 libil2cpp\vm>" Out`. It reads the Unity files
  only and writes everything to `Out/`.
- PrepareImpl runs on a copied fake editor tree in `Out/FakeEditor`.
- `python -I check_outputs.py Out "<vm dir>"`

Result: 62/62 checks pass. They cover:
- Loader lines present and in order.
- The key, `global-metadata.dat` and `MelonLoader` XOR arrays decode (simulated C loop).
- 39/39 `xxxOffset` reads wrapped as `(… + 484)`.
- Asserts removed.
- Struct fields: the 64 header fields appear once each, with int32_t junk and no `#pragma pack`; the 5 image fields and 9 statics each appear once, with junk.
- Anti-tamper conditions match exactly.
- The S_O header is inserted.
- 7/7 S_O literals decrypt. They were compiled with cl against the emitted header and do not appear in plain text in the binary.
- All 621 identifiers are 9..16 chars of `[a-zA-Z_]` and unique.
- PrepareImpl: backups are pristine, MSuEncLib files are written, and the export is renamed.

## Not verified

- Byte-for-byte equality with the original DLL's output. Every run is random, and the DLL is never run.
