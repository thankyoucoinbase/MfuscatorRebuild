"""Checks the outputs of PrepareSideTest.exe (Tests/PrepareSide/Out).

Usage: python -I check_outputs.py <out dir> <unity vm dir>
"""
import os
import re
import subprocess
import sys

OUT = sys.argv[1]
VM = sys.argv[2]
VCVARS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Scripts", "vcvars.cmd")

results = []


def check(name, ok, detail=""):
    results.append((name, bool(ok), detail))


def read(path):
    with open(path, "rb") as f:
        return f.read().decode("utf-8").replace("\r\n", "\n")


def norm(s):
    return re.sub(r"\s+", " ", s).strip()


IDENT = r"[A-Za-z_]+"
XOR_BLOCK = re.compile(
    r"unsigned char (?P<name>" + IDENT + r")\[\] = \{ (?P<bytes>[0-9, ]+) \};\s*"
    r"unsigned char (?P<tmp>" + IDENT + r") = (?P=name)\[(?P<idx>\d+)\];\s*"
    r"(?P=name)\[(?P=idx)\] = (?P=name)\[0\];\s*"
    r"(?P=name)\[0\] = (?P=tmp);\s*"
    r"int (?P<len>" + IDENT + r") = sizeof\((?P=name)\) / sizeof\(unsigned char\);\s*"
    r"for \(int (?P<i>" + IDENT + r") = 0; (?P=i) < (?P=len); (?P=i)\+\+\) \{\s*"
    r"(?P=name)\[(?P=i)\] \^= (?P<k>\d+) \+ \((?P=i) - (?P=idx)\);\s*\}"
)


def decode(m):
    data = [int(x) for x in m.group("bytes").split(",")]
    idx = int(m.group("idx"))
    k = int(m.group("k"))
    data[idx], data[0] = data[0], data[idx]
    out = []
    for i, b in enumerate(data):
        # int arithmetic in the emitted C, truncated to the byte on assignment
        out.append((b ^ ((k + (i - idx)) & 0xFF)) & 0xFF)
    if out[-1] != 0:
        return None
    return bytes(out[:-1]).decode("latin-1")


def ident_ok(s):
    return re.fullmatch(r"[A-Za-z_]{9,16}", s) is not None


key = read(os.path.join(OUT, "key.txt"))
used = [x for x in read(os.path.join(OUT, "identifiers.txt")).split("\n") if x]
check("identifiers: all 9..16 chars of [a-zA-Z_]", all(ident_ok(x) for x in used), f"{len(used)} generated")
check("identifiers: unique", len(set(used)) == len(used))
used_set = set(used)

original_gm = read(os.path.join(VM, "GlobalMetadata.cpp"))
original_hdr = read(os.path.join(VM, "GlobalMetadataFileInternals.h"))

LOADER = [
    "int32_t fileSize = -(*(int32_t*)s_GlobalMetadata) - 192943;",
    "uint8_t* encHeaderSizePos = (uint8_t*)s_GlobalMetadata + fileSize;",
    "encHeaderSizePos -= 36; encHeaderSizePos += 32;",
    "int32_t encHeaderSize = (*(int32_t*)encHeaderSizePos) + 402004 - 133;",
    "uint8_t* rawEncHeader = (uint8_t*)malloc(encHeaderSize);",
    "memcpy(rawEncHeader, (uint8_t*)s_GlobalMetadata + 15 - 11, encHeaderSize);",
    "size_t rawHeaderSize;",
    "@DECRYPT@",
    "uint8_t tempByte = rawHeader[rawHeaderSize - 1]; rawHeader[rawHeaderSize - 1] = rawHeader[0]; rawHeader[0] = tempByte;",
    "free(rawEncHeader);",
    "rawHeader[9] ^= 39; rawHeader[5] ^= 89;",
    "s_GlobalMetadataHeader = (const Il2CppGlobalMetadataHeader*)rawHeader;",
    "stringLiteralData_M = (uint8_t*)malloc(s_GlobalMetadataHeader->stringLiteralDataSize);",
    "strings_M = (uint8_t*)malloc(s_GlobalMetadataHeader->stringSize);",
    "memcpy(stringLiteralData_M, (uint8_t*)s_GlobalMetadata + (s_GlobalMetadataHeader->stringLiteralDataOffset + 484), s_GlobalMetadataHeader->stringLiteralDataSize);",
    "memcpy(strings_M, (uint8_t*)s_GlobalMetadata + (s_GlobalMetadataHeader->stringOffset + 484), s_GlobalMetadataHeader->stringSize);",
    "for (int32_t i = 0; i < s_GlobalMetadataHeader->stringLiteralDataSize; i++) stringLiteralData_M[i] ^= 4 + -i + 9;",
    "for (int32_t i = 0; i < s_GlobalMetadataHeader->stringSize; i++) strings_M[i] ^= 95 + i;",
]
OTHER = [
    '#include "vm/MSuEncLib.h"\n#include "GlobalMetadataFileInternals.h"',
    # Follows whichever static now sits where s_GlobalMetadata was before the shuffle.
    "; uint8_t* stringLiteralData_M; uint8_t* strings_M; static ",
    "return ((const char*)((const char*)strings_M)) + index;",
    "vm::MetadataLoader::UnloadMetadataFile(s_GlobalMetadata); free(stringLiteralData_M); free(strings_M);",
    "/* https://youtu.be/OCsMKypvmB0 */ bool il2cpp::vm::GlobalMetadata::Initialize(int32_t* imagesCount, int32_t* assembliesCount)",
]


def check_gm(label, text, experimental):
    flat = norm(text)
    # Loader block, in order.
    pos = 0
    ordered = True
    for line in LOADER:
        if line == "@DECRYPT@":
            if experimental:
                line = 'uint8_t* rawHeader = (uint8_t*)MSEL_Decrypt((const void*)rawEncHeader, encHeaderSize, (const char*)S_O("%s"), &rawHeaderSize);' % key
            else:
                m = re.search(r"uint8_t\* rawHeader = \(uint8_t\*\)MSEL_Decrypt\(\(const void\*\)rawEncHeader, encHeaderSize, \(const char\*\)(" + IDENT + r"), &rawHeaderSize\);", flat[pos:])
                if not m:
                    ordered = False
                    check(f"{label}: MSEL_Decrypt line", False)
                    continue
                name = m.group(1)
                blocks = {b.group("name"): b for b in XOR_BLOCK.finditer(flat)}
                check(f"{label}: key XOR array decodes to the key", name in blocks and decode(blocks[name]) == key,
                      f"name={name}")
                pos += m.end()
                continue
        i = flat.find(norm(line), pos)
        if i < 0:
            ordered = False
            check(f"{label}: loader line present in order", False, line)
        else:
            pos = i + len(norm(line))
    check(f"{label}: loader block present, in order", ordered)
    check(f"{label}: original header assignment replaced",
          "s_GlobalMetadataHeader = (const Il2CppGlobalMetadataHeader*)s_GlobalMetadata;" not in flat)
    for line in OTHER:
        check(f"{label}: contains {line[:50]!r}", norm(line) in flat)

    # Metadata file name.
    if experimental:
        check(f"{label}: S_O metadata file name",
              'LoadMetadataFile((const char*)S_O("global-metadata.dat"));' in flat)
    else:
        m = re.search(r"s_GlobalMetadata = vm::MetadataLoader::LoadMetadataFile\(\(const char\*\)(" + IDENT + r")\);", flat)
        blocks = {b.group("name"): b for b in XOR_BLOCK.finditer(flat)}
        check(f"{label}: metadata file name XOR array decodes", m is not None and m.group(1) in blocks
              and decode(blocks[m.group(1)]) == "global-metadata.dat")
    check(f"{label}: plain LoadMetadataFile(\"global-metadata.dat\") gone",
          'LoadMetadataFile("global-metadata.dat")' not in flat)

    # Asserts.
    check(f"{label}: IL2CPP_ASSERT removed", "IL2CPP_ASSERT(" not in text)
    check(f"{label}: Assert( removed", re.search(r"\bAssert\(", text) is None)

    # Offset reads.
    reads = list(re.finditer(r"s_GlobalMetadataHeader->(\w+Offset)\b", text))
    bad = [r.group(0) for r in reads
           if not (text[r.start() - 1] == "(" and text.startswith(" + 484)", r.end()))]
    check(f"{label}: every s_GlobalMetadataHeader->xxxOffset read wrapped as (... + 484)", reads and not bad,
          f"{len(reads)} reads, unwrapped: {bad[:5]}")

    # Il2CppImageGlobalMetadata struct.
    m = re.search(r"typedef struct Il2CppImageGlobalMetadata \{(.*?)\} Il2CppImageGlobalMetadata;", text, re.S)
    if m is None:
        m = re.search(r"struct Il2CppImageGlobalMetadata\s*\{(.*?)\};", text, re.S)
    body = m.group(1) if m else ""
    real = ["TypeDefinitionIndex typeStart;", "TypeDefinitionIndex exportedTypeStart;",
            "CustomAttributeIndex customAttributeStart;", "const Il2CppImage* image;", "MethodIndex entryPointIndex;"]
    check(f"{label}: Il2CppImageGlobalMetadata has the 5 real fields once", m and all(body.count(f) == 1 for f in real))
    junk = re.findall(r"(TypeDefinitionIndex|const Il2CppImage\*|MethodIndex|CustomAttributeIndex) (" + IDENT + r");", body)
    junk = [j for j in junk if j[1] not in ("typeStart", "exportedTypeStart", "customAttributeStart", "image", "entryPointIndex")]
    check(f"{label}: Il2CppImageGlobalMetadata junk fields (>=1, generated names)",
          len(junk) >= 1 and all(j[1] in used_set for j in junk), f"{len(junk)} junk")

    # Static globals.
    statics = ["static Il2CppClass** s_TypeInfoTable = NULL;",
               "static Il2CppImageGlobalMetadata* s_MetadataImagesTable = NULL;",
               "static const Il2CppGlobalMetadataHeader* s_GlobalMetadataHeader;",
               "static void* s_GlobalMetadata;",
               "static const Il2CppGenericMethod** s_GenericMethodTable = NULL;",
               "static const MethodInfo** s_MethodInfoDefinitionTable = NULL;",
               "static Il2CppClass** s_TypeInfoDefinitionTable = NULL;",
               "static int32_t s_MetadataImagesCount = 0;",
               "static Il2CppString** s_StringLiteralTable = NULL;"]
    check(f"{label}: 9 static globals present once", all(flat.count(s) == 1 for s in statics))
    sjunk = re.findall(r"(static const Il2CppGlobalMetadataHeader\*|static void\*|static const Il2CppGenericMethod\*\*|static Il2CppString\*\*) (" + IDENT + r");", flat)
    sjunk = [j for j in sjunk if j[1] in used_set]
    check(f"{label}: static junk globals (>=1, generated names)", len(sjunk) >= 1, f"{len(sjunk)} junk")

    # Anti-tamper block.
    has_guard = "struct stat buffer;" in flat
    check(f"{label}: anti-tamper block {'present' if experimental else 'absent'}", has_guard == experimental)
    if experimental:
        m = re.search(r"struct stat buffer; (?P<xor>unsigned char .*?\}) if \((?P<any>.*?)\) \{ return true; \} if \((?P<none>.*?)\) \{ "
                      r"ProcessIl2CppTypeDefinitions\(InitializeTypeHandle, InitializeGenericParameterHandle\); \}", flat)
        check(f"{label}: anti-tamper structure", m is not None)
        if m:
            xb = XOR_BLOCK.search(flat, m.start("xor"))
            check(f"{label}: MelonLoader XOR array decodes", xb is not None and decode(xb) == "MelonLoader")
            probes = ['S_O("version.dll")', 'S_O("dobby.dll")', 'S_O("winhttp.dll")', 'S_O("winmm.dll")',
                      'S_O("wininet.dll")', xb.group("name") if xb else "?"]
            want_any = " || ".join("(stat((const char*)%s, &buffer) == 0)" % p for p in probes)
            want_none = " && ".join("!(stat((const char*)%s, &buffer) == 0)" % p for p in probes)
            check(f"{label}: any-probe condition exact", m.group("any") == want_any)
            check(f"{label}: no-probe condition exact", m.group("none") == want_none)
        check(f"{label}: fstream/stat includes", "#include <fstream>\n#include <sys/stat.h>" in text)
        so_header = read(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Source", "Native", "Payloads", "StringObfuscation.h"))
        check(f"{label}: S_O header inserted after the internals include",
              '#include "GlobalMetadataFileInternals.h"\n' + so_header in text)
    else:
        check(f"{label}: no S_O usage", "S_O(" not in text)

    # Every generated name used in XOR blocks is a tracked identifier.
    names = []
    for b in XOR_BLOCK.finditer(flat):
        names += [b.group("name"), b.group("tmp"), b.group("len"), b.group("i")]
    check(f"{label}: XOR block identifiers are generated and valid",
          names and all(n in used_set and ident_ok(n) for n in names), f"{len(names)} names")
    return flat


gm_normal = read(os.path.join(OUT, "GlobalMetadata.normal.cpp"))
gm_exp = read(os.path.join(OUT, "GlobalMetadata.experimental.cpp"))
check_gm("normal", gm_normal, False)
check_gm("experimental", gm_exp, True)

# Header struct.
hdr = read(os.path.join(OUT, "GlobalMetadataFileInternals.h"))
fields = [f for f in read(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Source", "Native",
                                       "Payloads", "MetadataHeaderFields.txt")).split("-")]
check("header: 64 fields in the embedded list", len(fields) == 64)
m = re.search(r"typedef struct Il2CppGlobalMetadataHeader\s*\{([^}]+)\}\s*Il2CppGlobalMetadataHeader;", hdr)
check("header: struct found", m is not None)
body = m.group(1) if m else ""
decls = re.findall(r"(\w+) (\w+);", body)
real = [f"{t} {n};" for t, n in decls if f"{t} {n};" in fields]
extra = [(t, n) for t, n in decls if f"{t} {n};" not in fields]
check("header: all 64 original fields exactly once", all(body.count(f) == 1 for f in fields) and len(real) == 64)
check("header: junk fields are int32_t with generated names",
      len(extra) >= 1 and all(t == "int32_t" and n in used_set for t, n in extra), f"{len(extra)} junk")
orig_order = re.findall(r"int32_t (\w+);", re.search(r"Il2CppGlobalMetadataHeader\s*\{([^}]+)\}", original_hdr).group(1))
new_order = [n for t, n in decls if f"{t} {n};" in fields]
check("header: real fields reordered", new_order != orig_order)
check("header: no #pragma pack", "#pragma pack" not in hdr)
check("header: minified (no comments)", "//" not in hdr and "/*" not in hdr)

# PrepareImpl on the scratch tree (second run: experimental, from backups).
fake = os.path.join(OUT, "FakeEditor", "Editor", "Data", "il2cpp", "libil2cpp")
check("prepare: backups created", all(os.path.exists(os.path.join(fake, p)) for p in
      ["vm/GlobalMetadata.cppo", "vm/GlobalMetadataFileInternals.ho", "il2cpp-api-functions.ho", "il2cpp-api.cppo"]))
check("prepare: backups pristine", read(os.path.join(fake, "vm", "GlobalMetadata.cppo")) == original_gm)
check("prepare: MSuEncLib.h written", read(os.path.join(fake, "vm", "MSuEncLib.h")) == read(os.path.join(
    os.path.dirname(os.path.abspath(__file__)), "..", "..", "Source", "Native", "Payloads", "MSuEncLib.h")))
check("prepare: MSuEncLib.cpp written", read(os.path.join(fake, "vm", "MSuEncLib.cpp")) == read(os.path.join(
    os.path.dirname(os.path.abspath(__file__)), "..", "..", "Source", "Native", "Payloads", "MSuEncLib.cpp")))
check("prepare: GlobalMetadata.cpp regenerated (experimental run)", "struct stat buffer;" in read(os.path.join(fake, "vm", "GlobalMetadata.cpp")))
new_name = "a" + key[6:11] + "_wasting_your_life"
for f in ["il2cpp-api-functions.h", "il2cpp-api.cpp"]:
    t = read(os.path.join(fake, f))
    o = read(os.path.join(fake, f + "o"))
    n_orig = len(re.findall(r"il2cpp_domain_get_assemblies(?![A-Za-z0-9_\[\\\]^`])", o))
    check(f"prepare: {f} export renamed", t.count(new_name) == n_orig and n_orig > 0
          and re.search(r"il2cpp_domain_get_assemblies(?![A-Za-z0-9_])", t) is None, f"{n_orig} sites -> {new_name}")

# S_O literals in the experimental output decrypt through the emitted header (compiled with cl).
so_header_start = gm_exp.find("#ifdef _MSC_VER\n#define FJOW_FKOW_GMEK")
SO_END = "#define S_O(key) WJFIW_GRIE_FJWIE(key, FOEGK_JEIFJW_JFIEW)\n"
so_header_end = gm_exp.find(SO_END, so_header_start)
literals = sorted(set(re.findall(r'S_O\("((?:[^"\\]|\\.)*)"\)', gm_exp[:so_header_start] + gm_exp[so_header_end + len(SO_END):])))
if so_header_start >= 0 and so_header_end > 0:
    header_text = gm_exp[so_header_start:so_header_end + len("#define S_O(key) WJFIW_GRIE_FJWIE(key, FOEGK_JEIFJW_JFIEW)\n")]
    work = os.path.join(OUT, "SoCheck")
    os.makedirs(work, exist_ok=True)
    src = ["#include <cstdint>", "#include <cstdio>", "#include <cstring>", header_text, "int main() {", "int bad = 0;"]
    for n, lit in enumerate(literals):
        # Expected text is stored XOR 0x5A so the plain literal never lands in the binary.
        enc = ", ".join(str(b ^ 0x5A) for b in lit.encode()) + ", 0x5A"
        src.append('{ static const unsigned char e[] = { %s }; const char* p = (const char*)S_O("%s"); '
                   'size_t i = 0; for (; e[i] != 0x5A; ++i) if ((unsigned char)p[i] != (e[i] ^ 0x5A)) break; '
                   'if (e[i] != 0x5A || p[i] != 0) { std::printf("BAD %d\\n"); ++bad; } else std::printf("OK %d\\n"); }' % (enc, lit, n, n))
    src.append("return bad; }")
    with open(os.path.join(work, "so_check.cpp"), "w", newline="\n") as f:
        f.write("\n".join(src) + "\n")
    exe = os.path.join(work, "so_check.exe")
    if os.path.exists(exe):
        os.remove(exe)
    with open(os.path.join(work, "build.cmd"), "w") as f:
        f.write(f'@echo off\ncall "{VCVARS}" >nul 2>nul\n'
                'cl /nologo /std:c++17 /EHsc /O2 /constexpr:steps10000000 so_check.cpp /Feso_check.exe >build.txt 2>&1\n')
    subprocess.run(["cmd", "/c", os.path.join(os.path.abspath(work), "build.cmd")], cwd=work)
    r = subprocess.run([exe], cwd=work, capture_output=True, text=True) if os.path.exists(exe) else None
    lines = r.stdout.strip().splitlines() if r else []
    oks = [l for l in lines if l.startswith("OK ")]
    # The plain text must not appear in the compiled binary: S_O encrypts it at compile time.
    leaked = []
    if os.path.exists(exe):
        with open(exe, "rb") as f:
            blob = f.read()
        leaked = [lit for lit in literals if lit.encode() + b"\0" in blob and len(lit) > 6]
    check("experimental: S_O-protected names decrypt via the emitted header",
          r is not None and r.returncode == 0 and len(oks) == len(literals) and len(literals) >= 6,
          f"{len(oks)}/{len(literals)}: " + ", ".join(literals))
    check("experimental: S_O literals not stored in plain text", os.path.exists(exe) and not leaked, f"leaked: {leaked}")
else:
    check("experimental: S_O header found", False)

width = max(len(n) for n, _, _ in results)
failed = 0
for name, ok, detail in results:
    print(f"{'PASS' if ok else 'FAIL'}  {name:<{width}}  {detail}")
    failed += 0 if ok else 1
print(f"\n{len(results) - failed}/{len(results)} passed")
sys.exit(1 if failed else 0)
