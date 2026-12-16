# Mfuscator 1.1.9 rebuild

A functional rebuild of Mfuscator 1.1.9, a Unity Editor package that protects IL2CPP builds. It
patches libil2cpp before the build, encrypts and reshapes `global-metadata.dat` after it, and renames
`il2cpp_domain_get_assemblies` in the player. The native library is rewritten in C++17 from the
static analysis of the original package. The managed side is the vendor's own
code, unchanged.

## Layout

| Path | Contents |
|---|---|
| `Source/Native/Include/` | `Mfuscator.h` (every function names its original address), vendor `StringObfuscation.h` |
| `Source/Native/Src/` | the 12 modules: Prepare side (TextUtil, Random, XorArray, PatchHeader, PatchGlobalMetadata, Prepare), Modify side (Globals, Log, FileUtil, Modify, Restore, Exports) |
| `Source/Native/ThirdParty/` | `MSuEncLib.cpp/.h`: the embedded XXTEA library, byte-exact |
| `Source/Native/Payloads/` | the 4 byte-exact embedded payloads; `Generated/Payloads.inc` is built from them |
| `Source/Unity/Assets/Mfuscator/` | C# scripts, asmdef, ReadMe and `.meta` files with the original GUIDs |
| `Scripts/` | `build.ps1`, `compile_check.ps1`, `vcvars.cmd`, `gen_payloads.py`, `make_package.py` |
| `Tools/MetadataDecryptor/` | `decrypt_metadata.py`: inverts a protected `global-metadata.dat` (used by the tests) |
| `Tests/PrepareSide`, `Tests/ModifySide` | unit tests (62 and 32 checks) |
| `Docs/` | `Notes-PrepareSide.md`, `Notes-ModifySide.md` (per-function fidelity notes), `Continue-Here.md` |
| `Tests/EndToEnd/` | Unity editor scripts for the full IL2CPP build test (see its README) |
| `Dist/` | `Mfuscator-1.1.9-Rebuild.unitypackage` (build output, not committed) |

## Build

```powershell
powershell -File Scripts\build.ps1
```

```powershell
python -I Scripts\make_package.py . Build\Release\Mfuscator.dll Dist\Mfuscator-1.1.9-Rebuild.unitypackage
```

Requires Visual Studio 2022 or later with the C++ workload, CMake, Ninja and Python 3 on PATH.
`Scripts\vcvars.cmd` finds Visual Studio with `vswhere`, so no install path is assumed. The DLL lands
in `Build\Release\Mfuscator.dll`.

## Tests

Both suites read the stock libil2cpp sources of a Unity Editor (never written). Pass the Editor root,
the folder that holds `Editor\Data`, or set `MF_UNITY_EDITOR` once:

```powershell
$env:MF_UNITY_EDITOR = "<path to a Unity 2022.3 Editor root>"
```

```powershell
powershell -File Tests\PrepareSide\run_tests.ps1
```

```powershell
powershell -File Tests\ModifySide\run_tests.ps1
```

End to end (2026-12-16, a copied Unity 2022.3.49f1 Editor, Windows x64 IL2CPP):
- Protected builds succeed in experimental and normal mode, and the player gives the same probe
  output as an unprotected build (string literal, reflection, type and enum names).
- With plain metadata swapped in, the protected player crashes, so its loader really decrypts.
- The Editor is restored after every build (no backups and no MSuEncLib files left).
- The package imports into a fresh project with original GUIDs and compiles with 0 errors.

## Differences from the original

- Behaviour matches the original; the bytes do not. Random output differs on every run by design.
  The DLL has an extra `.fptable` section and a `VirtualProtect` import from the newer static CRT.
- Two memory-safety fixes in `ModifyImpl` leave the output file unchanged
  (`Docs/Notes-ModifySide.md`).
- The vendor's `.icon.png` and the three files the warez repacker added are not included.

## Supported Unity versions

The same as 1.1.9: 2022.3 and 6000.0-6000.2. 2020.3/2021.3 are close. 6000.3+ changed the metadata
header and is not supported.

## Testing safely

Prepare patches the Editor install that runs the build. Test on a copy of an Editor folder, never on the
Editor you normally use. If a build dies halfway, use the Restore button in the settings window,
or `MfuscatorBridge.Restore(editorPath)`.
