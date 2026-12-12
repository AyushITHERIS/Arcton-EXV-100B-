param([string]$HostCompiler = "", [string]$ZigCompiler = "")
$ErrorActionPreference = "Stop"
$appRoot = Split-Path $PSScriptRoot -Parent
$projectRoot = Split-Path $appRoot -Parent
$buildRoot = Join-Path $projectRoot "build-app-checks"
New-Item -ItemType Directory -Path $buildRoot -Force | Out-Null
$gccFiles = @(Get-ChildItem -Path "C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins" -Filter "arm-none-eabi-gcc.exe" -File -Recurse)
if ($gccFiles.Count -eq 0) { throw "Install STM32CubeIDE ARM GCC or update the toolchain search path." }
$armCompiler = $gccFiles[0].FullName
$includes = @(Get-ChildItem $appRoot -Directory | ForEach-Object { "-I" + $_.FullName })
$flags = @("-std=c11", "-Wall", "-Wextra", "-Werror", "-Wpedantic")
$sources = @(Get-ChildItem $appRoot -Recurse -Filter "*.c" | Where-Object { $_.DirectoryName -ne $PSScriptRoot })
$objects = @()
foreach ($source in $sources) {
    $object = Join-Path $buildRoot ($source.BaseName + ".o")
    & $armCompiler @flags "-mcpu=cortex-m4" "-mthumb" "-mfpu=fpv4-sp-d16" "-mfloat-abi=hard" @includes "-c" $source.FullName "-o" $object
    if ($LASTEXITCODE -ne 0) { throw "Compile failed: $($source.FullName)" }
    $objects += $object
}
$archiver = Join-Path (Split-Path $armCompiler) "arm-none-eabi-ar.exe"
& $archiver "rcs" (Join-Path $buildRoot "libarcton_app_candidate.a") @objects
if ($LASTEXITCODE -ne 0) { throw "Archive failed" }
$testSources = @("control/superheat.c","profiles/profiles.c","exv/exv_motion.c",
    "config/config.c","state_machine/state_machine.c","state_machine/controller_sequence.c",
    "protection/threshold_protection.c","hmi/hmi.c","sensors/sensor_service.c",
    "device_protocols/tmc2209_protocol.c","device_protocols/rtd_conversion.c",
    "device_protocols/max31865_driver.c","communications/modbus_rtu.c",
    "hmi/hmi_view.c","core/app.c","logging/logging.c","logging/flash_journal.c",
    "device_protocols/w25q128_driver.c","device_protocols/tmc2209_driver.c",
    "communications/register_map.c","sensors/pressure_conversion.c",
    "tests/regression.c","tests/test_services.c") |
    ForEach-Object { Join-Path $appRoot $_ }
& $armCompiler @flags "-mcpu=cortex-m4" "-mthumb" "-mfpu=fpv4-sp-d16" "-mfloat-abi=hard" @includes @testSources "--specs=nosys.specs" "-lm" "-o" (Join-Path $buildRoot "regression-arm.elf")
if ($LASTEXITCODE -ne 0) { throw "ARM regression test link failed" }
Write-Output "ARM application objects and regression test image compiled/linked."
Write-Output "The test ELF contains a simulated BSP and is NOT controller firmware."
if ($HostCompiler -ne "" -or $ZigCompiler -ne "") {
    $hostTest = Join-Path $buildRoot "regression-host.exe"
    if ($ZigCompiler -ne "") {
        $env:ZIG_GLOBAL_CACHE_DIR = Join-Path $buildRoot "zig-cache"
        & $ZigCompiler cc -target x86_64-windows-gnu -march=x86_64 @flags @includes @testSources "-lm" "-o" $hostTest
    } else {
        & $HostCompiler @flags @includes @testSources "-lm" "-o" $hostTest
    }
    if ($LASTEXITCODE -ne 0) { throw "Host test compilation failed" }
    & $hostTest
    if ($LASTEXITCODE -ne 0) { throw "Regression execution failed" }
    Write-Output "Host regression tests passed."
} else {
    Write-Output "Runtime tests NOT executed: no host C compiler supplied."
}
