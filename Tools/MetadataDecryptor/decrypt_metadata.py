#!/usr/bin/env python3
"""
Reference inverse of Mfuscator 1.1.9 Modify (Mf_ModifyImpl, Mfuscator.dll 0x180022D10).

Turns a protected global-metadata.dat back into a plain one that stock IL2CPP tooling can read.
Every step cites the native address it inverts; see Reports/Modify.md for the full derivation.

UNTESTED against a real protected file (none was available). The transform logic was checked
only with a synthetic round trip (forward model of Modify -> this script).

Inputs that Modify does not store in the output file and that must be supplied:
  --key              the encKey string passed to Modify. In a shipped game it is compiled into the
                     patched runtime as S_O("<key>") in GlobalMetadata.cpp (see strings 0x18000BDD0).
  --patched-header   the patched GlobalMetadataFileInternals.h written by Prepare (holds the shuffled
                     field order, junk fields included), OR --order-file with one field per line.
  --original-header  optional: the GlobalMetadataFileInternals.h "o" backup / stock Unity header.
                     Default: the v29-style field list Mfuscator itself embeds (payload_18001dfdf.txt).
"""

import argparse
import re
import struct
import sys

# --- constants, all Confirmed in Mf_ModifyImpl and in the injected runtime strings ----------------
SIZEWORD_BIAS = 192943          # 0x180023C8D  sub ecx, 2F1AFh      / runtime "- 192943"
ENCLEN_BIAS = 402004 - 133      # 0x180023DB4  add ecx, FFF9DE31h  / runtime "+ 402004 - 133"
ENC_HEADER_POS = 15 - 11        # 0x180023CA1  memcpy(out + 4, ...) / runtime "s_GlobalMetadata + 15 - 11"
OFFSET_BIAS = 484               # 0x180023998  add eax, FFFFFE1Ch  / 0x180023E85 add ecx, 1E4h; runtime "($1 + 484)"
HDR_XOR = ((5, 89), (9, 39))    # 0x180023B95 / 0x180023B9A         / runtime "rawHeader[9] ^= 39; rawHeader[5] ^= 89;"
DELTA = 0x9E3779B9              # Mf_MSEL_Encrypt 0x180037B80 and MSuEncLib.cpp

# Field list embedded by Mfuscator (payload_18001dfdf.txt). Used as the ORIGINAL order when no
# original header is given. ASSUMPTION: the game was built with a Unity whose stock header matches
# this list (metadata v29-style, 64 int32 fields, 256-byte header).
DEFAULT_ORIGINAL_FIELDS = """
sanity version stringLiteralOffset stringLiteralSize stringLiteralDataOffset stringLiteralDataSize
stringOffset stringSize eventsOffset eventsSize propertiesOffset propertiesSize methodsOffset
methodsSize parameterDefaultValuesOffset parameterDefaultValuesSize fieldDefaultValuesOffset
fieldDefaultValuesSize fieldAndParameterDefaultValueDataOffset fieldAndParameterDefaultValueDataSize
fieldMarshaledSizesOffset fieldMarshaledSizesSize parametersOffset parametersSize fieldsOffset
fieldsSize genericParametersOffset genericParametersSize genericParameterConstraintsOffset
genericParameterConstraintsSize genericContainersOffset genericContainersSize nestedTypesOffset
nestedTypesSize interfacesOffset interfacesSize vtableMethodsOffset vtableMethodsSize
interfaceOffsetsOffset interfaceOffsetsSize typeDefinitionsOffset typeDefinitionsSize imagesOffset
imagesSize assembliesOffset assembliesSize fieldRefsOffset fieldRefsSize referencedAssembliesOffset
referencedAssembliesSize attributeDataOffset attributeDataSize attributeDataRangeOffset
attributeDataRangeSize unresolvedIndirectCallParameterTypesOffset
unresolvedIndirectCallParameterTypesSize unresolvedIndirectCallParameterRangesOffset
unresolvedIndirectCallParameterRangesSize windowsRuntimeTypeNamesOffset windowsRuntimeTypeNamesSize
windowsRuntimeStringsOffset windowsRuntimeStringsSize exportedTypeDefinitionsOffset
exportedTypeDefinitionsSize
""".split()

IL2CPP_SANITY = 0xFAB11BAF  # stock IL2CPP magic; Modify replaced it with a random value (0x18002368C)


def i32(b, off):
    return struct.unpack_from("<i", b, off)[0]


# --- header field parsing: same regexes as Mf_ExtractStructBody / Mf_SplitStructFields ------------
def parse_header_fields(text, struct_name="Il2CppGlobalMetadataHeader"):
    """Return [(type, name)] in declaration order (0x180027270 + 0x18001DA90)."""
    m = re.search(r"typedef\s+struct\s+" + struct_name + r"\s*\{([^}]+)\}\s*" + struct_name + ";", text)
    if not m:
        raise ValueError("Invalid struct: %s not found" % struct_name)
    fields = []
    for decl in re.findall(r"(\w+\s+\w+;)", m.group(1)):
        typ, name = decl.split()           # Modify splits on " " (sub_180029BD0) and drops the ';'
        fields.append((typ, name[:-1]))
    return fields


def int32_names(fields):
    # Modify only emits/reads int32_t declarations (0x180023188, 0x180023477); others are skipped.
    return [n for t, n in fields if t == "int32_t"]


def read_order_file(path):
    names = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.strip().rstrip(";")
            if not line or line.startswith("#"):
                continue
            parts = line.split()
            if len(parts) == 2 and parts[0] != "int32_t":
                continue  # non-int32 declarations are not in the encrypted header
            names.append(parts[-1])
    return names


# --- XXTEA as used by MSEL_Decrypt (runtime) / Mf_MSEL_Encrypt (0x180037B80) ----------------------
def msel_key_words(key):
    k = bytearray(key.encode("ascii")[:16].ljust(16, b"\0"))
    # FIXED_KEY: zero every byte after the first NUL
    nul = next((i for i in range(16) if k[i] == 0), 16)
    for i in range(nul + 1, 16):
        k[i] = 0
    k[3] = k[6]  # Mfuscator tweak: "key[3] = key[6];" (MSuEncLib.cpp, and kw[0] byte 3 = key byte 6 at 0x180037B80)
    return list(struct.unpack("<4I", bytes(k)))


def xxtea_decrypt(data, key):
    if len(data) % 4 or len(data) < 8:
        raise ValueError("encrypted header length %d is not a multiple of 4 / too short" % len(data))
    v = list(struct.unpack("<%dI" % (len(data) // 4), data))
    k = msel_key_words(key)
    n = len(v) - 1
    q = 6 + 52 // (n + 1)
    s = (q * DELTA) & 0xFFFFFFFF
    y = v[0]
    while s:
        e = (s >> 2) & 3
        for p in range(n, 0, -1):
            z = v[p - 1]
            mx = ((((z >> 5) ^ (y << 2)) + ((y >> 3) ^ (z << 4))) ^ ((s ^ y) + (k[(p & 3) ^ e] ^ z))) & 0xFFFFFFFF
            v[p] = (v[p] - mx) & 0xFFFFFFFF
            y = v[p]
        z = v[n]
        mx = ((((z >> 5) ^ (y << 2)) + ((y >> 3) ^ (z << 4))) ^ ((s ^ y) + (k[(0 & 3) ^ e] ^ z))) & 0xFFFFFFFF
        v[0] = (v[0] - mx) & 0xFFFFFFFF
        y = v[0]
        s = (s - DELTA) & 0xFFFFFFFF
    raw = struct.pack("<%dI" % len(v), *v)
    m = v[-1]
    nbytes = 4 * n
    if m < nbytes - 3 or m > nbytes:      # MSEL_ToUByteArray(inc_len=1) length check
        raise ValueError("XXTEA length word %d invalid (wrong key?)" % m)
    return bytearray(raw[:m])


def xxtea_encrypt(data, key):
    """Forward cipher, only used by --self-test."""
    n_words = (len(data) + 3) // 4
    v = list(struct.unpack("<%dI" % n_words, bytes(data).ljust(4 * n_words, b"\0"))) + [len(data)]
    k = msel_key_words(key)
    n = len(v) - 1
    z = v[n]
    s = 0
    for _ in range(6 + 52 // (n + 1)):
        s = (s + DELTA) & 0xFFFFFFFF
        e = (s >> 2) & 3
        for p in range(n):
            y = v[p + 1]
            mx = ((((z >> 5) ^ (y << 2)) + ((y >> 3) ^ (z << 4))) ^ ((s ^ y) + (k[(p & 3) ^ e] ^ z))) & 0xFFFFFFFF
            v[p] = (v[p] + mx) & 0xFFFFFFFF
            z = v[p]
        y = v[0]
        mx = ((((z >> 5) ^ (y << 2)) + ((y >> 3) ^ (z << 4))) ^ ((s ^ y) + (k[(n & 3) ^ e] ^ z))) & 0xFFFFFFFF
        v[n] = (v[n] + mx) & 0xFFFFFFFF
        z = v[n]
    return bytearray(struct.pack("<%dI" % len(v), *v))


# --- the inverse ------------------------------------------------------------------------------------
def decrypt(prot, key, shuffled, original, version, body_start=None, log=print):
    data = bytearray(prot)
    total = len(data)

    # 1. size word at 0 (0x180023C88): v0 = tailPad - total - 192943  ->  fileSize = total - tailPad
    file_size = (-i32(data, 0) - SIZEWORD_BIAS) & 0xFFFFFFFF
    if file_size > 0x7FFFFFFF:
        file_size -= 1 << 32
    if not (8 < file_size <= total):
        raise ValueError("size word gives fileSize=%d for a %d-byte file: not a Mfuscator 1.1.9 file?" % (file_size, total))
    tail_pad = total - file_size
    log("fileSize (without tail padding) = %d, tail padding = %d" % (file_size, tail_pad))

    # 2. encrypted header length (0x180023DB1), stored right before the tail padding;
    #    runtime: encHeaderSizePos = base + fileSize - 36 + 32
    enc_len = i32(data, file_size - 36 + 32) + ENCLEN_BIAS
    if not (8 <= enc_len <= file_size - 8):
        raise ValueError("encHeaderSize=%d out of range" % enc_len)

    # 3. XXTEA decrypt the header copied from offset 15 - 11 = 4 (0x180023CAB)
    raw = xxtea_decrypt(bytes(data[ENC_HEADER_POS:ENC_HEADER_POS + enc_len]), key)

    # 4. undo byte tweaks (0x180023B83..0x180023B9A). The swap and the XORs touch different bytes
    #    whenever len(raw) > 10, so their order does not matter.
    for idx, x in HDR_XOR:
        raw[idx] ^= x
    raw[0], raw[-1] = raw[-1], raw[0]

    if len(raw) != 4 * len(shuffled):
        raise ValueError("decrypted header has %d bytes but the shuffled order lists %d int32 fields"
                         % (len(raw), len(shuffled)))
    stored = {name: i32(raw, 4 * i) for i, name in enumerate(shuffled)}
    junk = [n for n in shuffled if n not in original]
    log("header: %d int32 fields, %d junk fields dropped" % (len(shuffled), len(junk)))
    missing = [n for n in original if n not in stored]
    if missing:
        raise ValueError("fields of the original order missing from the shuffled order: %s" % missing)

    # 5. undo string section XORs, at protected-file positions stored + 484 (0x180023E7A, 0x180023EBA)
    def xor_section(off_name, size_name, fn):
        pos, size = stored[off_name] + OFFSET_BIAS, stored[size_name]
        if size < 0 or pos < 0 or pos + size > file_size:
            raise ValueError("%s/%s out of range" % (off_name, size_name))
        for i in range(size):
            data[pos + i] ^= fn(i) & 0xFF
    xor_section("stringLiteralDataOffset", "stringLiteralDataSize", lambda i: 4 + -i + 9)   # runtime text
    xor_section("stringOffset", "stringSize", lambda i: 95 + i)

    # 6. locate the body. Modify placed file[origHeaderSize:] at R1 (0x180023DA9) and stored every
    #    *Offset as old + (R1 - origHeaderSize) - 484 (0x180023992).
    orig_hdr_size = 4 * len(original)  # Modify advances 4 bytes per original int32_t field (0x180023280)
    offset_names = [n for n in original if n.endswith("Offset")]
    if body_start is None:
        # ASSUMPTION: the lowest section offset in the original file equals the original header size
        # (true for files written by Unity's il2cpp, whose first section follows the header directly).
        body_start = min(stored[n] + OFFSET_BIAS for n in offset_names)
        log("body start R1 = %d (assumed = lowest section offset; override with --body-start)" % body_start)
    if not (ENC_HEADER_POS + enc_len <= body_start <= file_size - 4):
        raise ValueError("body start %d outside [%d, %d]" % (body_start, ENC_HEADER_POS + enc_len, file_size - 4))
    if body_start % 4:
        log("warning: R1 is always a multiple of 4 in Modify (0x18002300E); got %d" % body_start)
    delta = body_start - orig_hdr_size
    body = data[body_start:file_size - 4]

    # 7. rebuild the original header in the original order
    out = bytearray()
    for name in original:
        if name == "sanity":
            v = IL2CPP_SANITY              # value in the file is random (0x18002368C path)
        elif name == "version":
            v = version                    # value in the file is random (0x180023713 path)
        elif name.endswith("Offset"):
            v = stored[name] + OFFSET_BIAS - delta
        else:
            v = stored[name]
        out += struct.pack("<I", v & 0xFFFFFFFF)
    out += body

    for n in offset_names:
        sz = n[:-6] + "Size"
        if sz in stored:
            o, s = i32(out, 4 * original.index(n)), stored[sz]
            if s and not (orig_hdr_size <= o and o + s <= len(out)):
                log("warning: %s=%d size %d falls outside the rebuilt file" % (n, o, s))
    return out


# --- synthetic round trip: forward model of Mf_ModifyImpl -----------------------------------------
def modify_model(orig_file, orig_names, shuffled, key, rng):
    hdr = len(orig_names) * 4
    vals = {n: i32(orig_file, 4 * i) for i, n in enumerate(orig_names)}
    body = bytearray(orig_file[hdr:])
    r1 = rng.randrange(5000, 6000)
    r1 += -r1 % 4
    raw = bytearray()
    for n in shuffled:
        v = vals.get(n, -1)
        if n not in vals or v == -1 or n in ("sanity", "version"):
            v = vals[rng.choice(orig_names)] + 4 * rng.randint(-16, 8)
        if n.endswith("Offset"):
            v += r1 - hdr - 484
        raw += struct.pack("<i", v)
    raw[0], raw[-1] = raw[-1], raw[0]
    raw[5] ^= 0x59
    raw[9] ^= 0x27
    enc = xxtea_encrypt(raw, key)
    tail = rng.randrange(100, 1000)
    tail += -tail % 4
    total = r1 + 4 + len(body) + tail
    out = bytearray(rng.randrange(255) for _ in range(total))
    struct.pack_into("<i", out, 0, tail - total - 192943)
    out[4:4 + len(enc)] = enc
    out[r1:r1 + len(body)] = body
    struct.pack_into("<i", out, r1 + len(body), len(enc) - 401871)
    sv = {n: i32(raw_un(raw), 4 * i) for i, n in enumerate(shuffled)}
    p = sv["stringLiteralDataOffset"] + 484
    for i in range(sv["stringLiteralDataSize"]):
        out[p + i] ^= (13 - i) & 0xFF
    p = sv["stringOffset"] + 484
    for i in range(sv["stringSize"]):
        out[p + i] ^= (95 + i) & 0xFF
    return out


def raw_un(raw):
    r = bytearray(raw)
    r[5] ^= 0x59
    r[9] ^= 0x27
    r[0], r[-1] = r[-1], r[0]
    return r


def self_test():
    import random
    rng = random.Random(1)
    names = DEFAULT_ORIGINAL_FIELDS
    hdr = 4 * len(names)
    sizes = {n: rng.randrange(0, 400) * 4 for n in names if n.endswith("Size")}
    vals, pos = {}, hdr
    for n in names:
        if n.endswith("Offset"):
            vals[n] = pos
            pos += sizes[n[:-6] + "Size"]
        elif n.endswith("Size"):
            vals[n] = sizes[n]
    vals["sanity"], vals["version"] = IL2CPP_SANITY - (1 << 32), 29
    orig = bytearray(b"".join(struct.pack("<i", vals[n]) for n in names))
    orig += bytearray(rng.randrange(256) for _ in range(pos - hdr))
    shuffled = names[:] + ["junk%d" % i for i in range(40)]
    rng.shuffle(shuffled)
    key = "MyS3cretKey!xyz"
    prot = modify_model(orig, names, shuffled, key, rng)
    back = decrypt(prot, key, shuffled, names, 29, log=lambda *_: None)
    assert back == orig, "round trip mismatch"
    print("self-test OK (%d -> %d -> %d bytes)" % (len(orig), len(prot), len(back)))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("input", nargs="?", help="protected global-metadata.dat")
    ap.add_argument("output", nargs="?", help="where to write the restored file")
    ap.add_argument("--key", help="encKey passed to Modify (ASCII; first 16 bytes are used)")
    g = ap.add_mutually_exclusive_group()
    g.add_argument("--patched-header", help="patched GlobalMetadataFileInternals.h (shuffled order)")
    g.add_argument("--order-file", help="shuffled field order, one 'int32_t name;' or 'name' per line")
    ap.add_argument("--original-header", help="stock/original GlobalMetadataFileInternals.h (or the .ho backup)")
    ap.add_argument("--version", type=int, default=29,
                    help="metadata version to write (lost: Modify stores a random value). Default 29 (ASSUMPTION)")
    ap.add_argument("--body-start", type=int, help="override R1, the protected-file offset of the body")
    ap.add_argument("--self-test", action="store_true", help="run the synthetic round trip and exit")
    a = ap.parse_args()

    if a.self_test:
        self_test()
        return
    if not (a.input and a.output and a.key and (a.patched_header or a.order_file)):
        ap.error("input, output, --key and --patched-header/--order-file are required")

    if a.patched_header:
        with open(a.patched_header, encoding="utf-8", errors="replace") as f:
            shuffled = int32_names(parse_header_fields(f.read()))
    else:
        shuffled = read_order_file(a.order_file)
    if a.original_header:
        with open(a.original_header, encoding="utf-8", errors="replace") as f:
            original = int32_names(parse_header_fields(f.read()))
    else:
        original = DEFAULT_ORIGINAL_FIELDS

    with open(a.input, "rb") as f:
        prot = f.read()
    out = decrypt(prot, a.key, shuffled, original, a.version, a.body_start)
    with open(a.output, "wb") as f:
        f.write(out)
    print("wrote %s (%d bytes)" % (a.output, len(out)))


if __name__ == "__main__":
    try:
        main()
    except ValueError as e:
        sys.exit("error: %s" % e)
