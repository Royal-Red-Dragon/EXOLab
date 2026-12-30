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

3. Once the script confirms all 253 shared files, use the assembled folder as the mod. Keep the folder structure intact. For co-op, use the same branch and revision on every machine.

The models, sounds, textures and large game patch files are shared by both builds and stored in this repository's v0.14.250 GitHub Release. The script verifies the archive and each shared file against [runtime-assets.json](runtime-assets.json). It only fills missing files and stops on local changes. The DLL, configuration, source and reticles stay on the selected branch. For a clean switch between versions, use separate folders.

## Rebuilding on Windows

The prebuilt DLL is included. To rebuild it, use a separate checkout with HellForge SDK 20 for game build 25480438. Set the path to the HellForge folder containing `tools\zig\zig.exe` and `app\sdk`. The build replaces the checkout's DLL. The tests require Python 3.

```powershell
$hf = 'A:\HellForge - Nightly\HellForge'
.\src\BUILD-WINDOWS.ps1 -HellForgePath $hf
python .\src\test.py "$hf\tools\zig\zig.exe"
```

The bundled SDK headers are covered by [LICENSE-SDK](src/LICENSE-SDK).
