param([switch]$Arm)
$ErrorActionPreference='Stop'
Set-Location (Split-Path (Split-Path $PSScriptRoot))
$zig=(Resolve-Path '../work/toolchains/zig-0.13.0/zig-windows-x86_64-0.13.0/zig.exe').Path
$lib=Join-Path (Split-Path $zig) lib
$out=if($Arm){'build-app-checks/arm-clang'}else{'build-app-checks/host-clang'}
New-Item -ItemType Directory -Force $out | Out-Null
function Invoke-Compiler {
    & $zig @args
    if($LASTEXITCODE){throw "Compiler failed $($args[0])"}
}
$flags=@('-cc1','-emit-obj','-fgnuc-version=4.2.1','-std=gnu11','-O1','-isystem',"$lib/include")
$includes=([regex]::Matches((Get-Content Release/Core/Src/subdir.mk -Raw),'-I\.\./(\S+)') | ForEach-Object {'-I'+$_.Groups[1].Value})
$src=Get-Content Release/objects.list | ForEach-Object { $_.Trim('"').Substring(2) -replace '\.o$','.c' }
if($Arm){
    $tools=(Get-ChildItem C:\ST -Filter arm-none-eabi-gcc.exe -Recurse | Select-Object -First 1).Directory.Parent.FullName
    $flags+=@('-triple','thumbv7em-none-unknown-eabihf','-target-cpu','cortex-m4','-mfloat-abi','hard','-ffunction-sections','-fdata-sections','-DUSE_HAL_DRIVER','-DSTM32F407xx','-isystem',"$tools/arm-none-eabi/include")
}else{
    $flags+=@('-triple','x86_64-unknown-windows-gnu','-isystem',"$lib/libc/include/any-windows-any",'-D_UCRT','-Wall','-Wextra','-Werror')
    $src=@($src | Where-Object {$_ -like 'app/*' -and $_ -notlike '*/service.c'})+@('app/tests/regression.c','app/tests/test_services.c','simulator/arcton_sim.c')
}
$objects=foreach($file in $src){
    $obj="$out/$([IO.Path]::GetFileNameWithoutExtension($file)).obj"
    if($file -like 'Core/Startup/*'){
        Invoke-Compiler -cc1as -triple thumbv7em-none-unknown-eabihf -target-cpu cortex-m4 -filetype obj ($file -replace '\.c$','.s') -o $obj
    }else{ Invoke-Compiler @flags @includes $file -o $obj }
    $obj
}
if($Arm){
    $libs="$tools/arm-none-eabi/lib/thumb/v7e-m+fp/hard"
    $gcc=(Get-ChildItem "$tools/lib/gcc/arm-none-eabi/*/thumb/v7e-m+fp/hard/libgcc.a").FullName
    $crt=Split-Path $gcc
    # LLD 18 does not parse GNU's READONLY annotation. Keep the FLASH placements.
    (Get-Content STM32F407VETX_FLASH.ld -Raw).Replace('(READONLY)','').Replace('*(.data*)','*(.data*) *(.got*)').Replace('._user_heap_stack :','._user_heap_stack (NOLOAD) :') | Set-Content "$out/layout.ld" -Encoding ascii
    $link=@('-T',"$out/layout.ld",'--gc-sections',"$crt/crti.o")+$objects+@("$libs/libc_nano.a","$libs/libm.a",$gcc,"$libs/libnosys.a","$crt/crtn.o")
    Invoke-Compiler ld.lld @link -o "$out/locked.elf"
    # Extract ELF32 PT_LOAD bytes by physical address, including the RAM initializers.
    $elf=[IO.File]::ReadAllBytes((Resolve-Path "$out/locked.elf"))
    $offset=[BitConverter]::ToUInt32($elf,28)
    $bytes=[IO.MemoryStream]::new()
    for($i=0;$i -lt [BitConverter]::ToUInt16($elf,44);$i++){
        $h=$offset+32*$i
        $size=[BitConverter]::ToUInt32($elf,$h+16)
        if([BitConverter]::ToUInt32($elf,$h) -ne 1 -or !$size){continue}
        $addr=[BitConverter]::ToUInt32($elf,$h+12)
        if($addr -lt 0x08000000 -or $addr+$size -gt 0x08080000){throw "Outside Flash $addr"}
        $bytes.Position=$addr-0x08000000
        $bytes.Write($elf,[BitConverter]::ToUInt32($elf,$h+4),$size)
    }
    [IO.File]::WriteAllBytes((Join-Path (Get-Location) "$out/locked.bin"),$bytes.ToArray())
    $image=[IO.File]::ReadAllBytes((Resolve-Path "$out/locked.bin"))
    $reset=[BitConverter]::ToUInt32($image,4)
    if([BitConverter]::ToUInt32($image,0) -ne 0x20020000 -or $reset%2 -ne 1 -or $reset -lt 0x08000001 -or $reset -ge 0x08000000+$image.Length -or $image.Length -gt 512KB){ throw 'Invalid vector table or image size' }
    Get-Item "$out/locked.elf"
}else{
    $cache=Get-ChildItem simulator/build/zig-cache/o -File -Recurse | Where-Object { $_.Extension -eq '.lib' -or $_.Name -eq 'crt2.obj' } | Group-Object Name | ForEach-Object { $_.Group[0].FullName }
    if(!$cache){throw 'Requires populated Zig 0.13 Windows runtime cache'}
    $tests=$objects | Where-Object {$_ -notmatch 'arcton_sim.obj'}
    $sim=$objects | Where-Object {$_ -notmatch 'regression.obj|test_services.obj'}
    Invoke-Compiler lld-link -lldmingw /subsystem:console /entry:mainCRTStartup "/out:$out/regression.exe" @tests @cache
    & "$out/regression.exe"
    if($LASTEXITCODE){throw 'Regression failed'}
    Invoke-Compiler lld-link -lldmingw /subsystem:console /entry:mainCRTStartup /out:simulator/build/arcton_sim.exe @sim @cache
    & ./simulator/build/arcton_sim.exe --all
    if($LASTEXITCODE){throw 'Scenario failed'}
    node simulator/test_firmware_ui.js
    if($LASTEXITCODE){throw 'UI failed'}
}
