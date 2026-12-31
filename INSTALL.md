# Building and installing EXOLab from GitHub

For the public build, the [complete v0.14.250 release](https://github.com/Royal-Red-Dragon/EXOLab/releases/tag/Public_Release_2) is ready to install through HellForge. Follow the requirements in [README.md](README.md).

## Using a branch checkout

1. Download and extract the branch ZIP or clone the branch into a fresh folder. Use `main` for v0.14.250 or `development` for the v0.14.252 test build.
2. Open PowerShell in the folder containing `hellforge-mod.json`. Run the command below. Allow around 7 GB of free space during extraction. Use a Windows tar build with RAR5 support or WinRAR.

   ```powershell
   .\Restore-Assets.ps1
   ```

   If you already have the original release RAR, you can skip the download.

   ```powershell
   .\Restore-Assets.ps1 -Archive 'C:\Downloads\EXOLab_v0.14.250_The_Only_Good_Bug_is_a_Dead_Bug.rar'
   ```

3. Once the script confirms the three Scout 07 files and all 250 shared files, use the assembled folder as the mod. Keep the folder structure intact. For co-op, use the same branch and revision on every machine.

This branch includes Scout 07 R8 and its compatible DLL. R8 is a development test. It requires Bingus Shared Loader. The two animation graphs and the Lua controller are embedded in the Scout patch. No previous Scout overlays or Goliath installation are required. See [the test checklist](EXOLab-252-Testing.txt) before joining a squad. Use a fresh folder if you previously restored the older Scout. Keep all three patch_47 files together, including the empty stream. The script checks them first and never replaces them with the public model.

The remaining shared models, sounds, textures and game patches come from the v0.14.250 GitHub Release. The script verifies the archive and each shared file against [runtime-assets.json](runtime-assets.json). It only fills missing files and stops on local changes. The DLL, configuration, source and reticles stay on the selected branch. For a clean switch between versions, use separate folders.

## Editing the Scout

Run the restore script first. It joins the [numbered parts](src/assets/scout07/parts) into the GPU resource and the editable Blender file, then checks both against SHA-256 hashes before using them. If you have edited a restored file, save your work outside the checkout before switching revisions.

Open `src/assets/scout07/Scout07_R5.blend` in Blender 5.2. The scene includes packed images and 140 actions at 60 fps. Use the [animation index](src/assets/scout07/animation_index.json) and the notes in Blender to identify each clip. R5 is the animation source for the Spring walk and Bound sprint used by R8. R8 changes the graph selection at runtime. See [the Lua controller](src/scout/scout_stride_r8.lua) and [native switch logic](src/scout/stride_switch.h). This file is an editing reference. Saving it does not regenerate the game patches.

## Rebuilding on Windows

The prebuilt DLL is included. To rebuild it, use a separate checkout with HellForge SDK 20 for game build 25480438. Set the path to the HellForge folder containing `tools\zig\zig.exe` and `app\sdk`. The build replaces the checkout's DLL. The tests require Python 3.

```powershell
$hf = 'A:\HellForge - Nightly\HellForge'
.\src\BUILD-WINDOWS.ps1 -HellForgePath $hf
python .\src\test.py "$hf\tools\zig\zig.exe"
python .\src\scout\test_stride_lua.py "$hf\game\bin\lua51.dll"
```

The bundled SDK headers are covered by [LICENSE-SDK](src/LICENSE-SDK).
