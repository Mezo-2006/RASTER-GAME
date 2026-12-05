# Builds, tests and assembles dist\<TeamName>_RASTER.zip
#   .\package.ps1 -TeamName Pixels
# Regenerate the report first if team_info.json changed:
#   python docs\report\make_report.py
param([string]$TeamName = "TeamName")
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot

& "$root\build.ps1" -Package

$stage = Join-Path $root "dist\${TeamName}_RASTER"
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
New-Item -ItemType Directory -Force $stage | Out-Null

foreach ($item in "include", "src", "tests", "docs", "tools", "CMakeLists.txt", "README.md",
                  "build.ps1", "package.ps1", ".gitignore") {
    Copy-Item -LiteralPath (Join-Path $root $item) -Destination $stage -Recurse
}
# Required at the top level of the submission.
Copy-Item "$root\release\RASTER.exe" $stage
Copy-Item "$root\docs\Technical_Report.pdf" $stage
Copy-Item "$root\release\licenses" $stage -Recurse
# Keep the README's relative path to the executable valid too.
New-Item -ItemType Directory -Force "$stage\release\phase1" | Out-Null
Copy-Item "$root\release\RASTER.exe" "$stage\release"
if (Test-Path "$root\release\phase1\RASTER_Phase1.exe") {
    Copy-Item "$root\release\phase1\RASTER_Phase1.exe" "$stage\release\phase1"
}

$zip = Join-Path $root "dist\${TeamName}_RASTER.zip"
Compress-Archive -Path "$stage\*" -DestinationPath $zip -Force
Write-Host "Created $zip"
