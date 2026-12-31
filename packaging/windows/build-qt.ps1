<#
.SYNOPSIS
Builds the Qt that goes into QtRocket's Windows package from Qt's own source archives.

.DESCRIPTION
Qt's ready-made DLLs need five DLLs of Microsoft's C++ runtime, which a fresh Windows may lack and QtRocket does not
ship. This script builds qtbase and qtsvg so that they need nothing that Windows does not have:

  shared  Qt as DLLs with Qt 6.12's feature static_compiler_runtime: the C++ part of the runtime is linked in, the C
          part is Windows' own ucrtbase.dll (Microsoft's "Hybrid CRT"). QtRocket is built the same way (the preset
          dist-windows and cmake/ProjectOptions.cmake).
  static  Qt linked into QtRocket.exe, with the whole runtime (-static -static-runtime): the way out if shared fails.

The archives come from download.qt.io, or from archive.qt.io once a newer release has replaced them there, and must
have the SHA-256 written below. Everything is kept in the work directory, with a log of each step in its folder logs;
Qt is installed into the prefix.

Run it in a Developer PowerShell (PowerShell 7) with CMake, Ninja, Python 3.9 or newer and Perl on PATH. The parts
list of Qt (its SBOM) needs the Python package spdx-tools, which goes into a virtual environment of the script's own, with
the packages it needs, all of them of the versions and SHA-256 in python-packages.txt.

On Linux the script runs too, so that it can be tried without Windows; only the options for Microsoft's runtime are
left out there.

.EXAMPLE
packaging/windows/build-qt.ps1 -Mode shared -Prefix C:\qt\6.12.1-shared -WorkDirectory C:\qt-build
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $Prefix,
    [ValidateSet('shared', 'static')] [string] $Mode = 'shared',
    [string] $Version = '6.12.1',
    # Short on Windows: Qt's sources and the names inside its build directory are long, and 260 characters the limit.
    [string] $WorkDirectory = 'C:\qt-build'
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # Invoke-WebRequest is many times slower with its progress bar

# SHA-256 of <module>-everywhere-src-<version>.tar.xz. A new version of Qt needs its two lines here.
$archiveHashes = @{
    '6.12.1' = @{
        qtbase = 'cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53'
        qtsvg  = '6a7157a9a0556a129ae6582c7fbe57a0d6c0b83083cfcbd38d5d4a93b30c46e1'
    }
}

if (-not $archiveHashes.ContainsKey($Version)) {
    throw "build-qt.ps1 has no SHA-256 for Qt $Version (it knows $($archiveHashes.Keys -join ', '))"
}
if ($Version -notmatch '^(\d+\.\d+)\.\d+$') { throw "'$Version' is no version of Qt" }
$minorVersion = $Matches[1]

$Prefix = [IO.Path]::GetFullPath($Prefix)
$WorkDirectory = [IO.Path]::GetFullPath($WorkDirectory)
$logs = Join-Path $WorkDirectory 'logs'
New-Item -ItemType Directory -Force -Path $WorkDirectory, $logs | Out-Null

# Runs a program with its output on the console, folded away on GitHub, and in logs/<name>.log. When it fails, the lines
# that name an error and the end of the log are shown once more, unfolded: a build prints thousands of lines.
function Invoke-Step {
    param([string] $Name, [string] $Directory, [string] $Program, [string[]] $Arguments)

    $log = Join-Path $logs "$Name.log"
    $clock = [Diagnostics.Stopwatch]::StartNew()
    Write-Host "::group::$Name"
    Write-Host "$Program $($Arguments -join ' ')"
    Push-Location $Directory
    try {
        & $Program @Arguments 2>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath $log | Out-Host
        $exitCode = $LASTEXITCODE
    } finally {
        Pop-Location
        Write-Host '::endgroup::'
    }
    $minutes = [Math]::Round($clock.Elapsed.TotalMinutes, 1)
    if ($exitCode -eq 0) {
        Write-Host "$Name`: done in $minutes minutes"
        return
    }
    Write-Host "::error::build-qt.ps1: $Name failed with exit code $exitCode after $minutes minutes ($log)"
    $errors = @(Select-String -Path $log -Pattern '\berror\b|FAILED:|CMake Error|fatal' | Select-Object -First 60)
    if ($errors.Count -gt 0) {
        Write-Host "----- the first $($errors.Count) lines that name an error"
        $errors | ForEach-Object { Write-Host "$($_.LineNumber): $($_.Line)" }
    }
    Write-Host '----- the last 80 lines'
    Get-Content -Path $log -Tail 80 | ForEach-Object { Write-Host $_ }
    throw "$Name failed with exit code $exitCode"
}

# Downloads and unpacks the sources of a module and gives their directory.
function Get-Source {
    param([string] $Module)

    $name = "$Module-everywhere-src-$Version"
    $archive = Join-Path $WorkDirectory "$name.tar.xz"
    $expected = $archiveHashes[$Version][$Module]
    if (-not (Test-Path $archive) -or (Get-FileHash -Algorithm SHA256 $archive).Hash -ne $expected) {
        $place = "qt/$minorVersion/$Version/submodules/$name.tar.xz"
        $failure = $null
        foreach ($url in "https://download.qt.io/official_releases/$place", "https://download.qt.io/archive/$place") {
            Write-Host "Downloading $url"
            try {
                Invoke-WebRequest -Uri $url -OutFile $archive -MaximumRetryCount 4 -RetryIntervalSec 15
                $failure = $null
                break
            } catch {
                $failure = $_
                Write-Host "  $failure"
            }
        }
        if ($null -ne $failure) { throw "Cannot download $name.tar.xz: $failure" }
        $actual = (Get-FileHash -Algorithm SHA256 $archive).Hash
        if ($actual -ne $expected) {
            Remove-Item $archive
            throw "$name.tar.xz has the SHA-256 $actual, not $expected"
        }
    }
    $source = Join-Path $WorkDirectory $name
    if (Test-Path $source) { Remove-Item -Recurse -Force $source }
    Invoke-Step "unpack-$Module" $WorkDirectory 'cmake' @('-E', 'tar', 'xf', $archive)
    return $source
}

# An empty build directory for a module.
function New-BuildDirectory {
    param([string] $Module)

    $directory = Join-Path $WorkDirectory "build-$Module"
    if (Test-Path $directory) { Remove-Item -Recurse -Force $directory }
    New-Item -ItemType Directory -Path $directory | Out-Null
    return $directory
}

if ($IsWindows) {
    if (-not (Get-Command cl -ErrorAction SilentlyContinue)) {
        throw 'The compiler cl is not on PATH: run this script in a Developer PowerShell'
    }
    # GitHub's machines have GCC's and Strawberry Perl's own libraries (zlib, libpng, ...) beside the programs on PATH,
    # where CMake looks for libraries as well. Qt must not take those: only its own copies have a version we know.
    $foreign = '\\strawberry\\c\\bin|\\mingw(32|64)\\bin|\\postgresql\\|\\vcpkg'
    $env:PATH = ($env:PATH -split ';' | Where-Object { $_ -and $_ -notmatch $foreign }) -join ';'
}

# The parts list in the format JSON, from which QtRocket's notices are checked.
$venv = Join-Path $WorkDirectory 'python'
$python = if ($IsWindows) { Join-Path $venv 'Scripts/python.exe' } else { Join-Path $venv 'bin/python3' }
Invoke-Step 'python' $WorkDirectory ($IsWindows ? 'python' : 'python3') @('-m', 'venv', $venv)
# --only-binary: a package built from its sources could bring tools that nobody has pinned.
Invoke-Step 'spdx-tools' $WorkDirectory $python @('-m', 'pip', 'install', '--disable-pip-version-check',
    '--require-hashes', '--only-binary', ':all:', '-r', (Join-Path $PSScriptRoot 'python-packages.txt'))

$baseSource = Get-Source 'qtbase'
$svgSource = Get-Source 'qtsvg'
if (Test-Path $Prefix) { Remove-Item -Recurse -Force $Prefix }

$options = @('-prefix', $Prefix, '-release', '-nomake', 'examples', '-nomake', 'tests')
# Qt's own copies of zlib, libpng, FreeType, ...; what has no copy in Qt (OpenSSL, Zstandard, ICU) stays out. QtRocket uses
# no database, whose drivers would take the machine's libraries, and no Vulkan, which Qt takes where the machine has its
# headers: the notices (tools/qt-notices) name no part of it for Windows.
$options += @('-force-bundled-libs', '-no-openssl', '-no-zstd', '-no-icu', '-no-feature-sql', '-no-feature-vulkan')
$options += @('-sbom', '-sbom-json-required')
if ($Mode -eq 'static') { $options += '-static' }
if ($IsWindows) {
    $options += ($Mode -eq 'static') ? '-static-runtime' : '-feature-static_compiler_runtime'
}
$cmakeOptions = @("-DQT_SBOM_PYTHON_INTERP=$($python -replace '\\', '/')")
if ($IsWindows) { $cmakeOptions += @('-DCMAKE_C_COMPILER=cl', '-DCMAKE_CXX_COMPILER=cl') }

$baseBuild = New-BuildDirectory 'qtbase'
$configure = Join-Path $baseSource ($IsWindows ? 'configure.bat' : 'configure')
Invoke-Step 'configure-qtbase' $baseBuild $configure ($options + '--' + $cmakeOptions)
Write-Host '----- what Qt was configured with'
Get-Content (Join-Path $baseBuild 'config.summary') | ForEach-Object { Write-Host $_ }
Invoke-Step 'build-qtbase' $baseBuild 'cmake' @('--build', '.', '--parallel')
Invoke-Step 'install-qtbase' $baseBuild 'cmake' @('--install', '.')

$svgBuild = New-BuildDirectory 'qtsvg'
$configureModule = Join-Path $Prefix ($IsWindows ? 'bin/qt-configure-module.bat' : 'bin/qt-configure-module')
Invoke-Step 'configure-qtsvg' $svgBuild $configureModule (@($svgSource, '--') + $cmakeOptions)
Invoke-Step 'build-qtsvg' $svgBuild 'cmake' @('--build', '.', '--parallel')
Invoke-Step 'install-qtsvg' $svgBuild 'cmake' @('--install', '.')

# What the script promises: no Microsoft DLL that Windows does not have, and the parts lists.
if ($IsWindows) {
    & (Join-Path $PSScriptRoot 'check-imports.ps1') -Folder $Prefix -RuntimeOnly
    if ($LASTEXITCODE -ne 0) { throw "The Qt in $Prefix needs Microsoft's C++ runtime" }
}
foreach ($module in 'qtbase', 'qtsvg') {
    if (-not (Test-Path (Join-Path $Prefix "sbom/$module-$Version.spdx.json"))) {
        throw "Qt's parts list sbom/$module-$Version.spdx.json is missing"
    }
}
Write-Host "Qt $Version ($Mode) is in $Prefix"
