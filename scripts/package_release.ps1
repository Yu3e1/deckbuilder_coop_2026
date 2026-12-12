# Build the Release configuration and pack the game into dist\MoYuan-win32.zip.
# (This file is kept ASCII-only so that Windows PowerShell 5 reads it correctly
# whatever the system code page is. The Chinese notes are in README.md.)
#
# Usage, from the repository root:
#   powershell -ExecutionPolicy Bypass -File scripts\package_release.ps1
#   powershell -ExecutionPolicy Bypass -File scripts\package_release.ps1 -Generator "Visual Studio 17 2022"
#   powershell -ExecutionPolicy Bypass -File scripts\package_release.ps1 -CMake "D:\VS\...\cmake.exe"
#
# The engine must already be in <repo>\cocos2d (see README.md, build step 1).
param(
  [string]$Generator = "Visual Studio 18 2026",
  [string]$CMake = "cmake",
  [string]$BuildDir = "build"
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root $BuildDir
$dist = Join-Path $root "dist"
$stage = Join-Path $dist "MoYuan"
$zip = Join-Path $dist "MoYuan-win32.zip"

function Invoke-Checked {
  param([string[]]$Arguments)
  & $CMake @Arguments
  if ($LASTEXITCODE -ne 0) {
    throw "cmake $($Arguments -join ' ') failed with exit code $LASTEXITCODE"
  }
}

Write-Host "== Configure ($Generator, Win32) =="
Invoke-Checked @("-S", $root, "-B", $build, "-G", $Generator, "-A", "Win32",
                 "-DCMAKE_POLICY_VERSION_MINIMUM=3.5")

Write-Host "== Build Release =="
Invoke-Checked @("--build", $build, "--config", "Release")

$bin = Join-Path $build "bin\DeckbuilderCoop\Release"
$exe = Join-Path $bin "DeckbuilderCoop.exe"
if (-not (Test-Path $exe)) {
  throw "Build finished but $exe was not found."
}

Write-Host "== Collect files =="
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage | Out-Null
# The executable, the engine DLLs and the Resources folder all sit next to
# each other in the build output; debug symbols and link leftovers stay behind.
Copy-Item -Recurse -Path (Join-Path $bin "*") -Destination $stage `
  -Exclude "*.pdb", "*.ilk", "*.exp", "*.lib"
Copy-Item (Join-Path $root "docs\package-readme.txt") (Join-Path $stage "README.txt")

Write-Host "== Zip =="
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path $stage -DestinationPath $zip

$size = [math]::Round((Get-Item $zip).Length / 1MB, 1)
Write-Host "Done: $zip ($size MB)"
