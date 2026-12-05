# Configure, build and test RASTER with MSYS2 UCRT64 (see README.md).
#   .\build.ps1              build + tests
#   .\build.ps1 -Run         build + tests + start the game
#   .\build.ps1 -Package     build + tests + refresh release\
param(
    [string]$Msys = "C:\msys64\ucrt64",
    [switch]$Run,
    [switch]$Package,
    [switch]$Clean
)
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$build = Join-Path $root "build"

if (-not (Test-Path "$Msys\bin\g++.exe")) {
    throw "g++ not found in $Msys. Install MSYS2, or pass -Msys <path>. See README.md."
}
$env:PATH = "$Msys\bin;$env:PATH"
if ($Clean -and (Test-Path $build)) { Remove-Item -Recurse -Force $build }

$generator = if (Get-Command ninja -ErrorAction SilentlyContinue) { "Ninja" } else { "MinGW Makefiles" }
cmake -S $root -B $build -G $generator -DCMAKE_BUILD_TYPE=Release `
      -DCMAKE_PREFIX_PATH="$Msys" -DCMAKE_CXX_COMPILER="$Msys\bin\g++.exe"
if ($LASTEXITCODE) { throw "CMake configuration failed" }
cmake --build $build -j 8
if ($LASTEXITCODE) { throw "Build failed" }
ctest --test-dir $build --output-on-failure
if ($LASTEXITCODE) { throw "Tests failed" }

if ($Package) {
    New-Item -ItemType Directory -Force (Join-Path $root "release") | Out-Null
    Copy-Item "$build\RASTER.exe" (Join-Path $root "release\RASTER.exe") -Force
    Write-Host "Updated release\RASTER.exe"
}
if ($Run) { & "$build\RASTER.exe" }
