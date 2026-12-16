"""Build Mfuscator.unitypackage from Source/Unity/Assets plus the built DLL.

Layout matches the original package: one folder per asset GUID holding `pathname`, `asset.meta`
and (for files) `asset`. GUIDs come from the vendor .meta files, so the package installs over the
original without breaking references.

Usage: python -I make_package.py <repo root> <built Mfuscator.dll> <output .unitypackage>
"""
import gzip
import io
import os
import re
import sys
import tarfile
import time


def add_bytes(tar, name, data, mtime):
    info = tarfile.TarInfo(name)
    info.size = len(data)
    info.mtime = mtime
    info.mode = 0o644
    tar.addfile(info, io.BytesIO(data))


def main(root, dll, out):
    assets = os.path.join(root, "Source", "Unity", "Assets")
    mtime = int(time.time())
    entries = []
    for dirpath, _, files in os.walk(assets):
        for meta in (f for f in files if f.endswith(".meta")):
            meta_path = os.path.join(dirpath, meta)
            meta_bytes = open(meta_path, "rb").read()
            guid = re.search(rb"^guid: ([0-9a-f]{32})", meta_bytes, re.M).group(1).decode()
            entries.append((guid, meta_path[:-5], meta_bytes))
    # Same order and shape as the original: GUID directory entry, then asset, asset.meta, pathname.
    # Plain gzip header without the FNAME field, like the original (flags 0x00).
    with open(out, "wb") as raw, gzip.GzipFile(filename="", mode="wb", fileobj=raw, mtime=mtime) as gz, \
            tarfile.open(fileobj=gz, mode="w", format=tarfile.GNU_FORMAT) as tar:
        for guid, asset_path, meta_bytes in sorted(entries):
            rel = "Assets/" + os.path.relpath(asset_path, assets).replace(os.sep, "/")
            folder = tarfile.TarInfo(guid)
            folder.type = tarfile.DIRTYPE
            folder.mode = 0o755
            folder.mtime = mtime
            tar.addfile(folder)
            if rel.endswith("Plugins/Mfuscator.dll"):
                add_bytes(tar, f"{guid}/asset", open(dll, "rb").read(), mtime)
            elif os.path.isfile(asset_path):
                add_bytes(tar, f"{guid}/asset", open(asset_path, "rb").read(), mtime)
            add_bytes(tar, f"{guid}/asset.meta", meta_bytes, mtime)
            add_bytes(tar, f"{guid}/pathname", rel.encode() + b"\n00", mtime)  # Unity pathname format: path, LF, "00"
    print(f"{len(entries)} assets -> {out}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3])
