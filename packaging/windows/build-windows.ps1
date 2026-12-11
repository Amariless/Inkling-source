# Builds Inkling for Windows 10/11 and packs a portable folder plus an
# installer (if Inno Setup is installed).
#
# Requirements: Qt 6.5+ for MSVC (Qt online installer or aqtinstall),
# Visual Studio 2022 Build Tools, CMake and Ninja.
# Run from a "x64 Native Tools Command Prompt" PowerShell:
#   .\packaging\windows\build-windows.ps1 -QtDir C:\Qt\6.12.1\msvc2022_64
# For ARM64 PCs, from an "x64_arm64 Cross Tools" prompt, with the x64 Qt as host:
#   .\packaging\windows\build-windows.ps1 -Arch arm64 -QtDir C:\Qt\6.12.1\msvc2022_arm64_cross_compiled `
#       -QtHostDir C:\Qt\6.12.1\msvc2022_64
param(
    [Parameter(Mandatory = $true)][string]$QtDir,
    [string]$HunspellDir = "",  # optional: folder with include\ and lib\ of hunspell (vcpkg)
    [ValidateSet("x64", "arm64")][string]$Arch = "x64",
    [string]$QtHostDir = ""     # arm64: the x64 Qt, whose tools run during the build
)
$ErrorActionPreference = "Stop"
$root = Resolve-Path "$PSScriptRoot\..\.."
$build = Join-Path $root "build-win"
$dist = Join-Path $root "dist\Inkling"

$cmakeArgs = @("-S", $root, "-B", $build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_PREFIX_PATH=$QtDir")
if ($HunspellDir) { $cmakeArgs += "-DCMAKE_PREFIX_PATH=$QtDir;$HunspellDir" } else { $cmakeArgs += "-DINKLING_SPELLCHECK=OFF" }
if ($Arch -eq "arm64") {
    if (-not $QtHostDir) { throw "-QtHostDir (the x64 Qt) is needed to build for arm64" }
    $cmakeArgs += "-DCMAKE_TOOLCHAIN_FILE=$QtDir\lib\cmake\Qt6\qt.toolchain.cmake", "-DQT_HOST_PATH=$QtHostDir"
}
cmake @cmakeArgs
cmake --build $build

Remove-Item -Recurse -Force $dist -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $dist | Out-Null
Copy-Item "$build\inkling.exe" $dist
Copy-Item "$root\LICENSE" "$dist\LICENSE.txt"
# Cross builds deploy with the host's windeployqt, told where the arm64 Qt is.
[string[]]$deploy = if ($Arch -eq "arm64") { @("$QtHostDir\bin\windeployqt.exe", "--qtpaths", "$QtDir\bin\qtpaths.bat") } else { @("$QtDir\bin\windeployqt.exe") }
& $deploy[0] @($deploy | Select-Object -Skip 1) --release --no-quick-import --no-system-d3d-compiler --no-system-dxc-compiler --no-opengl-sw `
    --no-compiler-runtime --skip-plugin-types generic,networkinformation "$dist\inkling.exe"
if ($HunspellDir) {
    Copy-Item "$HunspellDir\bin\*.dll" $dist
    & bash "$root/packaging/fetch-dictionaries.sh" "$dist/dictionaries"
    if ($LASTEXITCODE -ne 0) { throw "Could not download the dictionaries" }
}
# The Visual C++ runtime goes next to the exe, so it runs on PCs without it.
if ($env:VCToolsRedistDir) {
    Copy-Item "$env:VCToolsRedistDir\$Arch\Microsoft.VC*.CRT\*.dll" $dist
}
Write-Host "Portable build in $dist (create an empty file called 'portable' there to keep data next to the exe)"

$iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (Test-Path $iscc) {
    & $iscc "/DArch=$Arch" "$PSScriptRoot\inkling.iss"
}
