# Builds Inkling for Windows 10/11 and packs a portable folder plus an
# installer (if Inno Setup is installed).
#
# Requirements: Qt 6.5+ for MSVC (Qt online installer or aqtinstall),
# Visual Studio 2022 Build Tools, CMake and Ninja.
# Run from a "x64 Native Tools Command Prompt" PowerShell:
#   .\packaging\windows\build-windows.ps1 -QtDir C:\Qt\6.8.3\msvc2022_64
param(
    [Parameter(Mandatory = $true)][string]$QtDir,
    [string]$HunspellDir = ""   # optional: folder with include\ and lib\ of hunspell (vcpkg)
)
$ErrorActionPreference = "Stop"
$root = Resolve-Path "$PSScriptRoot\..\.."
$build = Join-Path $root "build-win"
$dist = Join-Path $root "dist\Inkling"

$cmakeArgs = @("-S", $root, "-B", $build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_PREFIX_PATH=$QtDir")
if ($HunspellDir) { $cmakeArgs += "-DCMAKE_PREFIX_PATH=$QtDir;$HunspellDir" } else { $cmakeArgs += "-DINKLING_SPELLCHECK=OFF" }
cmake @cmakeArgs
cmake --build $build

Remove-Item -Recurse -Force $dist -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $dist | Out-Null
Copy-Item "$build\inkling.exe" $dist
& "$QtDir\bin\windeployqt.exe" --release --no-quick-import --no-system-d3d-compiler --no-system-dxc-compiler --no-opengl-sw `
    --no-compiler-runtime --skip-plugin-types generic,networkinformation "$dist\inkling.exe"
if ($HunspellDir) {
    Copy-Item "$HunspellDir\bin\*.dll" $dist
    & bash "$root/packaging/fetch-dictionaries.sh" "$dist/dictionaries"
    if ($LASTEXITCODE -ne 0) { throw "Could not download the dictionaries" }
}
# The Visual C++ runtime goes next to the exe, so it runs on PCs without it.
if ($env:VCToolsRedistDir) {
    Copy-Item "$env:VCToolsRedistDir\x64\Microsoft.VC*.CRT\*.dll" $dist
}
Write-Host "Portable build in $dist (create an empty file called 'portable' there to keep data next to the exe)"

$iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (Test-Path $iscc) {
    & $iscc "$PSScriptRoot\inkling.iss"
}
