# Modify side (owner B): implementation notes

Date: 2026-12-16. Files: `Source/Native/Src/Globals.cpp`, `Log.cpp`, `FileUtil.cpp`, `Modify.cpp`,
`Restore.cpp`, `Exports.cpp`. Tests: `Tests/ModifySide/` (`run_tests.ps1`, `TestMain.cpp`,
`gen_fixture.py`). Ground truth: `Decompiled/Native/Raw/` in the static analysis. The full disassembly
`0x180022D10_Mf_ModifyImpl.asm` was used for ModifyImpl, not the hand rebuild.

## Status

- All six files compile with `Scripts\compile_check.ps1`: 0 errors, 0 warnings.
- `run_tests.ps1` builds one exe from all of `Source/Native/Src` (A's real files included, no
  stubs), `ThirdParty/MSuEncLib.cpp` and `TestMain.cpp`. 32 checks pass. The protected metadata
  from Test 1 inverts byte for byte with `decrypt_metadata.py` (157736 bytes).
- No header changes were needed.

## Per function

### Globals.cpp: initialisers 0x180001000..0x1800015A0
- Definitions follow the initialiser table order (Core.md section 4): alphabet, used-identifier
  vector, MSuEncLib.h/.cpp names, the three payloads, vm path, `global-metadata.dat`, the struct
  name, `GlobalMetadata.cpp`, `GlobalMetadataFileInternals.h`. Within one TU this is also the
  construction order.
- S_O globals are `std::string(MF_SO(...))`, which is strlen-based like `std_string_assign`.
- `global-metadata.dat` and `Il2CppGlobalMetadataHeader` are plain literals.
- Also defined here: `g_PathSep` "/", `g_BackupSuffix` "o", and `g_DebugCallback`
  0x1800B13D0 (zero-initialised).
- **Deviation:** the original's three S_O key runs suggest three source files (Core.md). The S_O
  line numbers, and therefore the keys, differ here. Nothing outside the binary can observe this.

### Log.cpp: 0x1800016F0 / 0x180001720 / 0x180001750
- Each helper calls `cb(msg, type, strlen(msg))` only when the callback is set.
- Types: error 2, info 0, warning 1.

### FileUtil.cpp
- **Path conversion.** Every helper builds a fresh `wstring_convert<codecvt_utf8_utf16<wchar_t>>`
  (0x180009C00) and calls `from_bytes(data, data + size)`.
- **FsExists 0x18001CE30, FsRemove 0x18001CC60, FsRename 0x180027D90, FsCopyFile 0x18001CA00.**
  These use the throwing `std::filesystem` overloads.
  - Copy uses `copy_options::none` (fail if the target exists).
  - Rename is MSVC `__std_fs_rename`, which calls MoveFileExW with flags 3.
- **ReadTextFile 0x180026CA0.**
  1. Default `ifstream`, then `open(wpath)` (mode `in`; on success the state is cleared).
  2. Read everything with `string(istreambuf_iterator, {})`.
  3. Call `close()` explicitly.
- **WriteTextFile 0x18002A2A0.** `ofstream::open(wpath, out)` in text mode, then `write`, then
  `close`.
- **ReadBinaryFile 0x1800267C0.**
  1. Construct `ifstream(wpath, binary)` and clear `skipws`.
  2. `seekg(end)` / `tellg`, then `reserve`.
  3. `vector::insert(begin, istream_iterator<uint8_t>, {})`. This is the push-back-then-rotate
     sequence seen in the binary.
  4. Call `close()`.
- **WriteBinaryFile 0x180029EE0.** `open(wpath, binary|out)` (0x22), then `write`, then `close`.

### Modify.cpp: ModifyImpl 0x180022D10

**Checks, in order:**
1. exists(metadataPath), else (21).
2. `vm = editor + "/" + g_VmRelPath` exists, else (22).
3. `IsAsciiString(encKey)`, else "Invalid encryption key (only ASCII)".
4. `hdr = vm + "/" + GMFileInternalsHName` exists, else (23).
5. `hdr + "o"` exists, else (24).

All messages are S_O; each one is logged with LogError and the function returns.

**Order of the main body:**
1. R1 = `RandIntRange(5000,6000)` rounded up to a multiple of 4.
2. ReadBinaryFile(metadata).
3. `SplitStructFields(ExtractStructBody(ReadTextFile(hdr+"o"), g_MetadataHeaderStructName))`.
4. Pass 1, then the body, then the same three calls on `hdr`, then pass 2.

**Pass 1 (0x1800230C0).**
- `SplitString(line, std::string(" "))`; `type = tok[0]`; `name = tok[1].substr(0, size-1)`.
- When `type == "int32_t"`: `new int32_t` gets the value at `file[pos]` (the read is unchecked,
  as in the original). The 72-byte `{name, type, int32_t*}` record is pushed and `pos` grows by 4.

**Pass 2 (0x1800233A6).**
- Non-int32 fields are skipped.
- Lookup takes the first record with equal name **and** type **and** a non-null value.
- `randomize = !found || v == -1 || name == "sanity" || name == "version"`. Both names are plain
  literals at 0x18008EFF0 / 0x18008EFF8.
- **Random draw.** Each draw makes a fresh `mt19937(random_device())` and a
  `uniform_int_distribution<int>(0, (int)orig.size()-1)`. Draws repeat until the pick has a value
  and the same type. Then `v = pick + 4*k`, with k from a new engine and `uniform<int>(-16, 8)`.
  - The Lemire constants match the binary: range 25 with reject threshold 21, and range 255
    with reject threshold 1.
- **Offset fields.** `ends_with(name, "Offset")` uses `compare(size-6, 6, "Offset")`. When it
  holds, `v += (int32)R1 - (int32)H - 484`. All arithmetic is 32-bit wrapping.
- **Captured fields.** Exact-length compares capture `stringLiteralDataOffset/Size` and
  `stringOffset/Size`.
- **Append.** `v` is appended by `resize(off+4)` followed by a 4-byte store.

**After pass 2:**
- The heap ints are freed.
- Byte tweaks: swap `[0]` with `[last]`, then `[5] ^= 0x59` and `[9] ^= 0x27`.
- `MSEL_Encrypt(raw, len, encKey.c_str(), &encLen)`. The key argument is confirmed at
  0x180023B9F..0x180023BB0: r8 is the SSO-aware data pointer.
- If `(size_t)R1 < encLen`, log "Out of memory", call `free(enc)` and return.

**Output layout:**
- `tailPad = RandIntRange(100,1000)`, rounded up to a multiple of 4.
- `total = B + tailPad + R1 + 4`.
- word0 = `tailPad - total - 192943`.
- `enc` at offset 4, then `free`.
- The filler loop is skipped when `R1 - encLen == 4`; otherwise it is a do/while over
  `R1 - encLen - 4` steps (size_t), each byte in [0,254].
- Then the body, then `encLen - 401871`.
- Then the tail: one dword store per one-byte step.
- XOR loops over `[off+484, off+484+size)` with signed 32-bit bounds and no range check, as in
  the original: `13 - i` for stringLiteralData and `95 + i` for strings.

**Size check (0x180023EF7).** The message is `"Size difference: " + to_string(w) + "-" +
to_string(total)`. `w` comes first: r9 of the first concat is `to_string(rdi = w)`. The overload
at 0x180007CA0 is `to_string(unsigned long long)`. Core.md left the operand order open. The
branch cannot be reached, because `w == total` always holds.

**Write and player binaries:**
- `WriteBinaryFile(metadataPath, out)`.
- `dataDir = metadataPath` with the first `"global-metadata.dat"` (a plain `std::string`)
  replaced by "".
- If `dataDir + "../../../../../jniLibs"` exists, iterate
  `directory_iterator(path(jniLibs))`, which uses the narrow ACP/UTF-8 conversion through
  `__std_fs_code_page` 0x18003DDA4. For each `entry.is_directory()`, call
  `PatchPlayerExportName(entry.path().string() + "/libunity.so")`.
- Then `UnityPlayer.dll`, then `UnityPlayer.so` (both `dataDir + "../../../"`).
- Finally log "Success" (info).

### PatchPlayerExportName 0x180028050
- Steps, in order:
  1. Return when the file does not exist.
  2. `encKey.substr(6, 5)`, which throws `out_of_range` when the key is shorter than 6 characters.
  3. `std::string("a") + part + "_wasting_your_life"`.
  4. ReadBinaryFile.
  5. Build the 29-byte needle (28 characters plus a pushed NUL) and the replacement plus a NUL.
  6. Loop: `std::search`, copy only the replacement bytes, resume at `hit + replacement size`.
  7. Write the file back unconditionally.

### Restore.cpp: RestoreImpl 0x180028690
- Writes no log.
- Steps:
  1. `vm` must exist, else return false.
  2. Build both MSuEncLib paths, then remove each one that exists.
  3. Build GM, INT, `vm + "/../il2cpp-api-functions.h"` and `vm + "/../il2cpp-api.cpp"` (plain
     literals).
  4. Run a short-circuit `exists(x + "o")` over all four; if any is missing, return false.
  5. Four `FsRename(x + "o", x)` calls in the same order.
  6. Return true.

### Exports.cpp
- **Prepare 0x180037530.** Builds the key string before the editor string.
- **Modify 0x180037380.** Builds key, then editor, then metadata.
- **Restore 0x180037660.**
- **GetVersion 0x1800372E0.** `::operator new(6)` zeroed, then strcpy of a plain `"1.1.9"`
  std::string.
- **FreeVersionStr 0x1800372D0.** `::operator delete`.
- **Set/ResetDebugCallback 0x180001790 / 0x180001780.**
- All exports are `extern "C" __declspec(dllexport)`, with no try/catch.
- `<windows.h>` is not included because of the GetVersion name. The test exe links it next to
  kernel32 without a clash.

## Deviations (all in ModifyImpl)

1. **Pre-filler copy (0x180023D62..0x180023D71).**
   - The original does `memcpy(out + w, &byte, encLen)` at every step (r8 = r14 = encLen). It
     copies encLen bytes of stack after the one-byte variable, and only the first byte survives
     the next step.
   - The rebuild stores one byte.
   - The file differs only if `B + 4 + tailPad < encLen - 1`. In that case the original's last
     copy also overruns the heap.
2. **Tail filler (0x180023E6A).** The rebuild still does a dword store per step, but into a
   `total + 3` vector, which is trimmed to `total` before the XORs and the write.
   - In the original, the upper 3 bytes of each dword are stale bytes of the r12d flag word at
     `[rsp+0x44]`. The rebuild uses zeros there.
   - The next step overwrites them, and the last one lands past `total`, so the file is
     identical.
3. **R1 == encLen.** The unsigned count `R1 - encLen - 4` wraps, and the original would overrun
   the heap until it crashes. The rebuild calls `std::abort()` instead. This is unreachable in
   practice: it needs about 1250 int32 header fields.

Data-dependent out-of-bounds accesses are left as the original has them, unchecked: the
header-value reads past a short file, and XOR offsets outside `out`. Valid inputs never trigger
them.

## Uncertainties
- **0x180024329: `entry.is_directory()`.** The binary calls a status helper (0x18002E530, flags 3)
  and throws unless the error is "not found"-like. I took this to be MSVC's inlined
  `directory_entry::is_directory()`. Not verified against the STL source.
- **0x180035930: `replace(pos, 19, "")`.** Five arguments were passed. I assume the effect is the
  same as erase.
- **`uniform_int_distribution` behaviour.** It depends on the MSVC STL having
  `_Rng_from_urng_v2`. The original's inline Lemire code matches it, and VS 14.44 has it.

## Tests (`powershell -File Tests\ModifySide\run_tests.ps1`)

- **Fixture.** Built by `gen_fixture.py` under `Tests/ModifySide/Out/`.
  - The `.ho` is a copy of the stock 2022.3.49f1 header.
  - The `.h` is that header shuffled, with 88 junk int32 fields.
  - The metadata is a synthetic v31 file: a 256-byte header with sections packed after it.
  - Two `jniLibs/<abi>/libunity.so` files, with two needles each.
- **Test 1.** ModifyImpl logs only "Success". R1, the tail pad and encLen are in range, and no
  filler byte is 255. Both libunity.so files are patched. `decrypt_metadata.py --version 31`
  gives a byte-identical file.
- **Test 2.** PatchPlayerExportName:
  - Two needles are replaced by 25 bytes; "ies\0" stays and a needle without a NUL is untouched.
  - An 8-character key gives a 22-byte replacement.
  - A key shorter than 6 characters throws and leaves the file unchanged.
  - A missing binary is a no-op.
- **Test 3.** RestoreImpl:
  - With all backups: returns true, removes the MSuEncLib files, restores the originals and
    consumes the backups.
  - With one backup missing: returns false, still removes the MSuEncLib files and renames
    nothing.
  - With no vm directory: returns false.
  - No log is written in any case.
- **Test 4.** The exact messages for (21), (22), the ASCII check, (23) and (24), each as one
  error-type callback. The metadata file is untouched.
- **Exports.** GetVersion/FreeVersionStr, set/reset of the callback, and the log types 0/1/2.
- **Not covered.** The UnityPlayer.dll/.so relative paths. The function behind them is covered
  by Test 2, but not the paths themselves.
