# EXOLab v0.14.250
param([string]$HellForgePath = 'A:\Hellforge')
$ErrorActionPreference = 'Stop'
$zig = Join-Path $HellForgePath 'tools\zig\zig.exe'
$sdk20 = Join-Path $HellForgePath 'app\sdk'
if (-not (Test-Path -LiteralPath $zig)) { throw "Zig not found: $zig" }
Push-Location (Split-Path -Parent $MyInvocation.MyCommand.Path)
try {
    $common = @('-target', 'x86_64-windows-gnu', '-O2', '-fno-stack-protector', '-fno-builtin', '-ffreestanding', '-I', 'core/sdk')
    $sources = @(
        @{Name='core/mechlab.c'; Output='exolab_core.o'; Defines=@('-Dhellforge_mod_init=exolab_core_init')},
        @{Name='core/ml_runtime.c'; Output='exolab_runtime.o'; Defines=@()},
        @{Name='core/ml_pilot_audio.c'; Output='exolab_pilot_audio.o'; Defines=@()},
        @{Name='core/ml_crt.c'; Output='exolab_crt.o'; Defines=@()},
        @{Name='scout/scout.c'; Output='exolab_scout.o'; Defines=@('-Dhellforge_mod_init=exolab_scout_init', '-DEXOLAB_UNIFIED_DEPLOY')},
        @{Name='exolab_assault.c'; Output='exolab_assault.o'; Defines=@('-Dscout_native_input=assault_native_input', '-Dscout_sprint_stamina=assault_sprint_stamina', '-Dscout_sprint_lua_scan=assault_sprint_lua_scan', '-Dscout_sprint_local_unit=assault_sprint_local_unit', '-Dscout_sprint_lua_report=assault_sprint_lua_report')},
        @{Name='frv_chin.c'; Output='exolab_frv_chin.o'; Defines=@()},
        @{Name='camera_wheel.c'; Output='exolab_camera_wheel.o'; Defines=@()},
        @{Name='exolab_drumbeat.c'; Output='exolab_drumbeat.o'; Defines=@()},
        @{Name='exolab_mender.c'; Output='exolab_mender.o'; Defines=@()},
        @{Name='exolab_entry.c'; Output='exolab_entry.o'; Defines=@()},
        @{Name='exolab_deployment.c'; Output='exolab_deployment.o'; Defines=@()},
        @{Name='exolab_rrp.c'; Output='exolab_rrp.o'; Defines=@()},
        @{Name='exolab_resupply_pod.c'; Output='exolab_resupply_pod.o'; Defines=@('-I',$sdk20)},
        @{Name='exolab_terminal.c'; Output='exolab_terminal.o'; Defines=@('-I',$sdk20)},
        @{Name='core/bootstrap.c'; Output='exolab_bootstrap.o'; Defines=@()},
        @{Name='guidance/spearhead.c'; Output='exolab_guidance.o'; Defines=@('-Dhellforge_mod_init=exolab_ballista_init')}
    )
    foreach ($source in $sources) {
        & $zig cc @($source.Defines) @common -c $source.Name -o $source.Output
        if ($LASTEXITCODE -ne 0) { throw "EXOLab compile failed: $($source.Name)" }
    }
    $objs = @($sources | ForEach-Object { $_.Output })
    & $zig cc -target x86_64-windows-gnu -shared -O2 -o ..\mechlab.dll @objs -lkernel32 -luser32 -lwinmm
    if ($LASTEXITCODE -ne 0) { throw 'EXOLab unified link failed' }
    Write-Host 'EXOLab 0.14.250 unified DLL compiled successfully.'
} finally { Pop-Location }










