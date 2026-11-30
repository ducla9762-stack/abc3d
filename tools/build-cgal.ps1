param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Release'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root 'out\dependencies'

$cmakeHelp = & cmake --help
if ($LASTEXITCODE -ne 0) { throw 'CMake must be installed and available on PATH.' }
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$installedMajors = @()
if (Test-Path -LiteralPath $vswhere) {
    $installedMajors = @(& $vswhere -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion |
        ForEach-Object { [int]($_.Split('.')[0]) })
}
$generator = $null
foreach ($candidate in @(@{ Major = 18; Name = 'Visual Studio 18 2026' }, @{ Major = 17; Name = 'Visual Studio 17 2022' })) {
    if (($installedMajors -contains $candidate.Major) -and ($cmakeHelp -match $candidate.Name)) {
        $generator = $candidate.Name
        break
    }
}
if (-not $generator) { throw 'Install Visual Studio 2022 or 2026 with the v143 C++ tools and a compatible CMake.' }

# The vcpkg toolchain is selected by CMake itself. Its manifest restore downloads
# CGAL and every transitive dependency, bootstrapping vcpkg if necessary.
& cmake -S $root -B $buildDir -G $generator -A x64 -T v143 `
    '-DABC3D_DEPENDENCIES_ONLY=ON' '-DVCPKG_TARGET_TRIPLET=x64-windows' `
    '-DVCPKG_HOST_TRIPLET=x64-windows' "-DVCPKG_INSTALLED_DIR=$buildDir\vcpkg_installed"
if ($LASTEXITCODE -ne 0) { throw "CGAL dependency configuration failed ($LASTEXITCODE)." }

& cmake --build $buildDir --config $Configuration --target abc3d_cgal_check --parallel
if ($LASTEXITCODE -ne 0) { throw "CGAL verification build failed ($LASTEXITCODE)." }

& "$buildDir\$Configuration\abc3d_cgal_check.exe"
if ($LASTEXITCODE -ne 0) { throw "CGAL operation check failed ($LASTEXITCODE)." }
