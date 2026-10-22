param(
    [switch]$ConfigureOnly,
    [switch]$Test,
    [ValidateRange(1, 64)][int]$Jobs = 8
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) {
    throw 'Install Visual Studio with Desktop development with C++ and CMake tools.'
}
$installation = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -format json | ConvertFrom-Json
if (-not $installation) { throw 'No Visual Studio C++ x64 toolchain found.' }
$vsRoot = $installation[0].installationPath
$vsMajor = ([version]$installation[0].installationVersion).Major
$generator = switch ($vsMajor) {
    17 { 'Visual Studio 17 2022' }
    18 { 'Visual Studio 18 2026' }
    default { throw "Unsupported Visual Studio version: $vsMajor" }
}
$cmake = Join-Path $vsRoot 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe'
if (-not (Test-Path -LiteralPath $cmake)) { throw 'Install the Visual Studio CMake tools component.' }
if (-not $env:VCPKG_ROOT) { $env:VCPKG_ROOT = Join-Path $vsRoot 'VC/vcpkg' }
if (-not (Test-Path -LiteralPath (Join-Path $env:VCPKG_ROOT 'scripts/buildsystems/vcpkg.cmake'))) {
    throw 'Set VCPKG_ROOT to an installed vcpkg directory, or install the Visual Studio vcpkg component.'
}

Push-Location $projectRoot
try {
    # Keep downloaded sources and intermediate dependency builds inside build/.
    $dependencyRoot = Join-Path $projectRoot 'build/vcpkg'
    $env:VCPKG_DOWNLOADS = Join-Path $dependencyRoot 'downloads'
    New-Item -ItemType Directory -Force $env:VCPKG_DOWNLOADS | Out-Null
    $installOptions = "--x-buildtrees-root=$dependencyRoot/buildtrees;--x-packages-root=$dependencyRoot/packages"
    & $cmake --preset windows-vulkan -G $generator "-DVCPKG_INSTALL_OPTIONS=$installOptions"
    if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
    if (-not $ConfigureOnly) {
        & $cmake --build --preset windows-vulkan --parallel $Jobs
        if ($LASTEXITCODE -ne 0) { throw 'Compilation failed.' }
        if ($Test) {
            $ctest = Join-Path (Split-Path $cmake -Parent) 'ctest.exe'
            & $ctest --test-dir build/windows-vulkan -C Release --output-on-failure
            if ($LASTEXITCODE -ne 0) { throw 'Tests failed.' }
        }
    }
}
finally { Pop-Location }
