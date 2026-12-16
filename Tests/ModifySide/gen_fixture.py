"""Builds the Test 1 fixture for the Modify-side tests.

Out/Editor/Editor/Data/il2cpp/libil2cpp/vm/
    GlobalMetadataFileInternals.ho  copy of the stock header (read-only source)
    GlobalMetadataFileInternals.h   same file, struct body shuffled with junk int32_t fields
Out/Android/unityLibrary/src/main/assets/bin/Data/Managed/Metadata/global-metadata.dat
    synthetic v31 file: 256-byte header, sections packed right after it
Out/Android/unityLibrary/src/main/jniLibs/<abi>/libunity.so   synthetic, two needles each
Out/metadata_original.dat       copy of the plain metadata for the final comparison

Usage: python -I gen_fixture.py <out_dir> <stock GlobalMetadataFileInternals.h>
"""
import os
import random
import re
import shutil
import struct
import sys

STRUCT = "Il2CppGlobalMetadataHeader"
NEEDLE = b"il2cpp_domain_get_assemblies\0"


def struct_fields(text):
    m = re.search(r"typedef\s+struct\s+" + STRUCT + r"\s*\{([^}]+)\}\s*" + STRUCT + ";", text)
    return m, re.findall(r"(\w+\s+\w+;)", m.group(1))


def make_patched_header(text, rng):
    m, fields = struct_fields(text)
    shuffled = fields[:]
    rng.shuffle(shuffled)
    lines = []
    alphabet = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_"
    used = set()
    for f in shuffled:
        lines.append("    " + f)
        for _ in range(3):
            if rng.random() < 0.5:
                while True:
                    ident = "".join(rng.choice(alphabet) for _ in range(rng.randint(9, 16)))
                    if ident not in used:
                        used.add(ident)
                        break
                lines.append("    int32_t " + ident + ";")
    body = "\n" + "\n".join(lines) + "\n"
    return text[:m.start(1)] + body + text[m.end(1):]


def make_metadata(text, rng):
    _, fields = struct_fields(text)
    names = [f.split()[1][:-1] for f in fields if f.split()[0] == "int32_t"]
    header_size = 4 * len(names)
    values = {"sanity": 0xFAB11BAF - (1 << 32), "version": 31}
    pos = header_size
    sections = bytearray()
    pairs = [n[:-len("Offset")] for n in names if n.endswith("Offset")]
    for base in pairs:
        size = 0 if base.startswith("windowsRuntime") else rng.randint(1, 3000) * 4
        if base in ("stringLiteralData", "string"):
            size = rng.randint(2000, 9000)
        values[base + "Offset"] = pos
        values[base + "Size"] = size
        sections += bytes(rng.getrandbits(8) for _ in range(size))
        pos += size
        pad = (-pos) % 4
        sections += b"\0" * pad
        pos += pad
    header = b"".join(struct.pack("<i", values[n]) for n in names)
    return header + bytes(sections)


def make_player_binary(rng, size, needle_at):
    data = bytearray(rng.getrandbits(8) for _ in range(size))
    for at in needle_at:
        data[at:at + len(NEEDLE)] = NEEDLE
    return bytes(data)


def main():
    out = os.path.abspath(sys.argv[1])
    stock_header = sys.argv[2]
    rng = random.Random(20261216)
    if os.path.isdir(out):
        shutil.rmtree(out)
    with open(stock_header, "r", encoding="utf-8", newline="") as f:
        stock = f.read()

    vm = os.path.join(out, "Editor", "Editor", "Data", "il2cpp", "libil2cpp", "vm")
    os.makedirs(vm)
    shutil.copyfile(stock_header, os.path.join(vm, "GlobalMetadataFileInternals.ho"))
    with open(os.path.join(vm, "GlobalMetadataFileInternals.h"), "w", encoding="utf-8", newline="") as f:
        f.write(make_patched_header(stock, rng))

    main_dir = os.path.join(out, "Android", "unityLibrary", "src", "main")
    meta_dir = os.path.join(main_dir, "assets", "bin", "Data", "Managed", "Metadata")
    os.makedirs(meta_dir)
    meta = make_metadata(stock, rng)
    with open(os.path.join(meta_dir, "global-metadata.dat"), "wb") as f:
        f.write(meta)
    with open(os.path.join(out, "metadata_original.dat"), "wb") as f:
        f.write(meta)

    for abi in ("arm64-v8a", "armeabi-v7a"):
        d = os.path.join(main_dir, "jniLibs", abi)
        os.makedirs(d)
        with open(os.path.join(d, "libunity.so"), "wb") as f:
            f.write(make_player_binary(rng, 4096, (1000, 3000)))
    print("fixture:", out, "metadata bytes:", len(meta))


if __name__ == "__main__":
    main()
