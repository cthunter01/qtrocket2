<#
.SYNOPSIS
Checks that every DLL which the programs and DLLs below a folder need is there or belongs to Windows.

.DESCRIPTION
Reads the import tables (also the delayed ones) of every .exe and .dll below the folder. A DLL they name must lie below
the folder too, or be one of Windows' own: an API set (api-ms-win-*, ext-ms-*) or a name in windows-libraries.txt.
Microsoft's C++ runtime (msvcp140.dll, vcruntime140.dll, concrt140.dll, ...) never counts as Windows', even though most
machines have it, GitHub's among them: a program that needs it starts there and not on a fresh Windows. Starting the
program therefore proves nothing about it, and this check decides.

Exit code 0 when nothing is missing, 1 otherwise. Runs in Windows PowerShell 5.1 and in PowerShell 7, on any system.

.PARAMETER RuntimeOnly
Only looks for Microsoft's C++ runtime: for a whole Qt, whose tools and plugins need more than a package holds.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $Folder,
    [switch] $RuntimeOnly
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# The names (as written) of the DLLs which a 64-bit Windows program or DLL imports.
function Get-ImportedLibrary {
    param([string] $Path)

    $bytes = [IO.File]::ReadAllBytes($Path)
    if ($bytes.Length -lt 64 -or $bytes[0] -ne 0x4D -or $bytes[1] -ne 0x5A) { throw "$Path is no Windows program" }
    $pe = [BitConverter]::ToInt32($bytes, 0x3C)
    if ([BitConverter]::ToUInt32($bytes, $pe) -ne 0x00004550) { throw "$Path has no PE header" }
    $sectionCount = [BitConverter]::ToUInt16($bytes, $pe + 6)
    $optionalHeaderSize = [BitConverter]::ToUInt16($bytes, $pe + 20)
    $optionalHeader = $pe + 24
    if ([BitConverter]::ToUInt16($bytes, $optionalHeader) -ne 0x20B) { throw "$Path is no 64-bit program" }

    $sections = foreach ($i in 0..($sectionCount - 1)) {
        $header = $optionalHeader + $optionalHeaderSize + 40 * $i
        [PSCustomObject]@{
            Size    = [BitConverter]::ToUInt32($bytes, $header + 16)
            Address = [BitConverter]::ToUInt32($bytes, $header + 12)
            Offset  = [BitConverter]::ToUInt32($bytes, $header + 20)
        }
    }
    # Where the byte at an address of the loaded program lies in the file.
    function Get-FileOffset([uint32] $Address) {
        foreach ($section in $sections) {
            if ($Address -ge $section.Address -and $Address -lt $section.Address + $section.Size) {
                return [int] ($Address - $section.Address + $section.Offset)
            }
        }
        throw "$Path has an import table outside its sections"
    }

    # Entries 1 (imports: 20 bytes each, the name's address at 12) and 13 (delayed imports: 32 bytes, at 4) of the data
    # directory, which begins 112 bytes into the optional header.
    foreach ($table in @(1, 20, 12), @(13, 32, 4)) {
        $index, $entrySize, $nameAt = $table
        $address = [BitConverter]::ToUInt32($bytes, $optionalHeader + 112 + 8 * $index)
        if ($address -eq 0) { continue }
        for ($entry = Get-FileOffset $address; ; $entry += $entrySize) {
            $nameAddress = [BitConverter]::ToUInt32($bytes, $entry + $nameAt)
            if ($nameAddress -eq 0) { break }
            $begin = Get-FileOffset $nameAddress
            $end = [Array]::IndexOf($bytes, [byte] 0, $begin)
            [Text.Encoding]::ASCII.GetString($bytes, $begin, $end - $begin)
        }
    }
}

$folderPath = (Resolve-Path -LiteralPath $Folder).ProviderPath
$files = @(Get-ChildItem -LiteralPath $folderPath -Recurse -File | Where-Object { $_.Extension -in '.exe', '.dll' })
if ($files.Count -eq 0) {
    Write-Host "No program and no DLL below $folderPath"
    exit 1
}
$present = @{}
foreach ($file in $files) { $present[$file.Name.ToLowerInvariant()] = $true }
$windows = @{}
Get-Content (Join-Path $PSScriptRoot 'windows-libraries.txt') | Where-Object { $_ -and $_ -notmatch '^#' } |
    ForEach-Object { $windows[$_.Trim().ToLowerInvariant()] = $true }

# DLL -> the files that need it. ucrtbased.dll is the debug C runtime, which Windows does not have.
$missing = @{}
$runtime = '^(msvcp|vcruntime|concrt|vccorlib|vcomp|vcamp|mfc)\d|^ucrtbased\.dll$'
foreach ($file in $files) {
    foreach ($library in @(Get-ImportedLibrary $file.FullName)) {
        $name = $library.ToLowerInvariant()
        $isRuntime = $name -match $runtime
        $found = $present.ContainsKey($name) -or $name -match '^(api|ext)-ms-' -or $windows.ContainsKey($name)
        if ($isRuntime -or (-not $RuntimeOnly -and -not $found)) {
            if (-not $missing.ContainsKey($name)) { $missing[$name] = @() }
            $missing[$name] += $file.Name
        }
    }
}

if ($missing.Count -eq 0) {
    $what = if ($RuntimeOnly) { "none needs Microsoft's C++ runtime" } else { 'every DLL they need is there or in Windows' }
    Write-Host "$($files.Count) programs and DLLs below $folderPath`: $what"
    exit 0
}
foreach ($name in $missing.Keys | Sort-Object) {
    $needed = @($missing[$name] | Sort-Object -Unique)
    $kind = if ($name -match $runtime) {
        "is Microsoft's runtime, which a fresh Windows may lack"
    } else {
        'is neither in the package nor in packaging/windows/windows-libraries.txt'
    }
    Write-Host "::error::$name $kind; needed by $($needed -join ', ')"
}
exit 1
