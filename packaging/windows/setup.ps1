<#
.SYNOPSIS
Prepares a GitHub machine with Windows to build, test and pack QtRocket; .github/workflows/package.yml runs it in the
environment of Visual Studio's compiler.

.DESCRIPTION
Says where build-qt.ps1 is to put Qt and with which version of the compiler, as outputs of the workflow's step (the cache
of that Qt is named after them), and makes CMake and the tests find Qt there.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $QtVersion,
    [Parameter(Mandatory)] [ValidateSet('shared', 'static')] [string] $QtMode
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$compiler = $env:VCToolsVersion
if (-not $compiler) { throw 'VCToolsVersion is not set: run this in a Developer PowerShell' }
$prefix = "C:\qt\$QtVersion-$QtMode"

Add-Content $env:GITHUB_OUTPUT "compiler=$compiler", "qt=$prefix"
Add-Content $env:GITHUB_ENV "CMAKE_PREFIX_PATH=$prefix"
# Also for a Qt that is linked into the programs: its tools are there.
Add-Content $env:GITHUB_PATH "$prefix\bin"
Write-Host "Visual C++ $compiler, Qt in $prefix"
cmake --version
