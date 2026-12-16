# End-to-end IL2CPP test

Builds a tiny Windows x64 IL2CPP game with the rebuilt package and checks that it still runs.

Prepare patches the Editor that runs the build, so **copy an Editor folder first** and use that copy.
Never use the Editor you normally work in.

## Files

- `ProbeProject/Assets/Probe.cs`: at startup, writes `probe.txt` next to the game (string literal,
  reflection, type and enum names), then quits.
- `ProbeProject/Assets/Editor/BuildScript.cs`: batch-mode build entry, `BuildScript.Build`. It takes
  `-buildOut <path\Probe.exe>` and optionally `-mfExperimental 0|1`.
- `ImportCheck/ImportPkg.cs`: put it in a project's `Assets/Editor`, then run
  `ImportPkg.Run -pkg <file.unitypackage>`. `-importPackage` did nothing in batch mode during testing.

## Steps

1. Make a project folder with `Assets/` from `ProbeProject/Assets`, plus `Packages/manifest.json`
   containing `{ "dependencies": {} }`.
2. Build an unprotected baseline:
   `<Editor copy>\Editor\Unity.exe -batchmode -nographics -quit -projectPath <project> -executeMethod BuildScript.Build -buildOut <out>\Baseline\Probe.exe -logFile <log>`.
   Run `Probe.exe -batchmode -nographics` and keep its `probe.txt`.
3. Add the package: import `Dist/Mfuscator-1.1.9-Rebuild.unitypackage`, or copy
   `Source/Unity/Assets/Mfuscator` plus `Build/Release/Mfuscator.dll` into `Assets/Mfuscator/Plugins`.
4. Build again into another folder. The log must contain `[Mfuscator] ... Success`, and the game's
   `probe.txt` must equal the baseline's.
5. Optional control: copy the baseline `global-metadata.dat` into the protected build. That player
   must crash, which shows the injected loader really decrypts the file.
6. Check the Editor copy is clean: no `*o` backups and no `MSuEncLib.*` under
   `Editor\Data\il2cpp\libil2cpp\vm`.
