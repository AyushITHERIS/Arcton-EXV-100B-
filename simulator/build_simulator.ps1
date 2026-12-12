param(
    [string]$ZigCompiler = "",
    [switch]$RunTests
)
$ErrorActionPreference = "Stop"
$project = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($ZigCompiler)) {
    $candidate = Join-Path (Split-Path -Parent $project) "work\toolchains\zig-0.13.0\zig-windows-x86_64-0.13.0\zig.exe"
    if (Test-Path $candidate) { $ZigCompiler = $candidate }
}
if (-not (Test-Path $ZigCompiler)) { throw "Pass -ZigCompiler with a valid zig.exe path." }
$output = Join-Path $PSScriptRoot "build\arcton_sim.exe"
$outputDirectory = Split-Path -Parent $output
New-Item -ItemType Directory -Force -Path $outputDirectory | Out-Null
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $outputDirectory "zig-cache"
$includes = @("bsp_api","communications","config","control","core","device_protocols",
              "exv","hmi","logging","profiles","protection","sensors","state_machine") |
    ForEach-Object { "-I$project\app\$_" }
$sources = @(
    "$PSScriptRoot\arcton_sim.c",
    "$project\app\core\app.c",
    "$project\app\config\config.c",
    "$project\app\control\superheat.c",
    "$project\app\exv\exv_motion.c",
    "$project\app\hmi\hmi.c",
    "$project\app\hmi\hmi_view.c",
    "$project\app\logging\logging.c",
    "$project\app\logging\flash_journal.c",
    "$project\app\profiles\profiles.c",
    "$project\app\protection\threshold_protection.c",
    "$project\app\sensors\sensor_service.c",
    "$project\app\state_machine\state_machine.c",
    "$project\app\state_machine\controller_sequence.c"
)
& $ZigCompiler cc -target x86_64-windows-gnu -march=x86_64 -std=c11 -O2 -Wall -Wextra -Werror -pedantic @includes @sources -lm -o $output
if ($LASTEXITCODE -ne 0) { throw "Simulator build failed." }
Write-Host "Built $output"
if ($RunTests) {
    & $output --all
    if ($LASTEXITCODE -ne 0) { throw "One or more simulator scenarios failed." }
}
