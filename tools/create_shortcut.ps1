<#
.SYNOPSIS
    Creates a RASTER.lnk shortcut on the Desktop that starts release\RASTER.exe.

.PARAMETER Destination
    Optional folder for the shortcut. Defaults to the current user's Desktop
    (which may be redirected into OneDrive).
#>
param(
    [string]$Destination = ""
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$releaseDir = Join-Path $root "release"
$exe = Join-Path $releaseDir "RASTER.exe"
$ico = Join-Path $root "resources\raster.ico"

if (-not (Test-Path -LiteralPath $exe)) {
    Write-Error "RASTER.exe was not found at: $exe`nBuild the game first so that release\RASTER.exe exists."
    exit 1
}

if ([string]::IsNullOrWhiteSpace($Destination)) {
    $Destination = [Environment]::GetFolderPath("Desktop")
}
if (-not (Test-Path -LiteralPath $Destination)) {
    New-Item -ItemType Directory -Path $Destination | Out-Null
}

$linkPath = Join-Path $Destination "RASTER.lnk"
$shell = New-Object -ComObject WScript.Shell
$link = $shell.CreateShortcut($linkPath)
$link.TargetPath = $exe
$link.WorkingDirectory = $releaseDir
$link.Description = "RASTER: Draw to Survive"
if (Test-Path -LiteralPath $ico) {
    $link.IconLocation = "$ico,0"
} else {
    $link.IconLocation = "$exe,0"
}
$link.Save()

Write-Host "Shortcut created: $linkPath"
Write-Host "  Target:  $exe"
Write-Host "  Start in: $releaseDir"
