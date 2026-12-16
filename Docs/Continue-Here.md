# Continue here

2026-12-16. Functional rebuild of Mfuscator 1.1.9 is **complete and tested end to end**.

- Works:
  - `Build\Release\Mfuscator.dll` (7 exports identical to the original); `Dist\Mfuscator-1.1.9-Rebuild.unitypackage`.
  - Unit tests: PrepareSide 62/62, ModifySide 32/32.
  - Unity 2022.3.49f1 IL2CPP Windows x64: protected builds (experimental and normal mode) start
    and match the unprotected probe output.
  - The package imports and compiles in a fresh project.
  - On GitHub as the **public** repo `thankyoucoinbase/MfuscatorRebuild`, branch `main` (the user chose
    to publish everything, vendor files included). Release `v1.1.9-rebuild` has the .unitypackage
    and Mfuscator.dll; to update it, rebuild both, then `gh release upload v1.1.9-rebuild <files> --clobber`.
  - No machine paths in the repo: `Scripts\vcvars.cmd` finds Visual Studio with vswhere and
    prefers VS 2022 (VS 2026's compiler runs out of heap on the S_O payloads). The tests take the
    Unity Editor root from `-UnityEditor` or `MF_UNITY_EDITOR`.
- Test setup (a test folder outside the repo, not committed; the scripts are in `Tests\EndToEnd`):
  - `Editor\2022.3.49f1` is a copy of the installed Editor; only this copy is ever patched.
  - `Project` is the probe project. `Assets\Editor\BuildScript.cs` takes `-buildOut <exe>` and
    `-mfExperimental 0|1`.
  - `ImportCheck` is a fresh project with an `ImportPkg.Run -pkg <file>` import helper.
  - `Builds\` holds Baseline, Protected, ProtectedNonExp and Protected_SwapCheck.
- Not done:
  - Android (libunity.so patching was only unit-tested) and Unity 6000.x end-to-end builds.
  - The version-11 metadata path on other Unity versions was not run.
- Gotchas found:
  - Unity silently imports nothing from a .unitypackage whose gzip header has FNAME set.
  - `pathname` entries need `\n00` after the path.
  - `-importPackage` together with `-batchmode` did nothing here; use AssetDatabase.ImportPackage.
- Rules: never run the original Mfuscator.dll; never patch an installed Editor, only a copy.
- Next step if wanted: an Android IL2CPP end-to-end build on a copied Editor (needs the Android
  module, which that Editor may lack), or a 6000.0 build on a copied 6000.0 Editor.
