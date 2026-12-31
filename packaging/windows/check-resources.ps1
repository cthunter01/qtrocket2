<#
.SYNOPSIS
Checks what Windows itself reads in one of QtRocket's programs: its icon, its version and its manifest.

.DESCRIPTION
Reads the resources from the finished .exe, as the linker left them, and compares them with what Target.cmake gave it:
- one icon, named IDI_ICON1 (the name Qt looks for), with the pictures of icon-windows.ico, byte for byte;
- one version resource with the version asked for, as numbers and as text, and the names Explorer shows;
- one manifest and no more, with the number 1 (Windows reads no other), and in it once each: the user's own rights, Windows
  10 and 11, the UTF-8 code page, long paths and the DPI awareness that Qt expects. Two manifests, or one of Qt's or the
  linker's own in place of ours, start just as well on most machines; only this check would tell.

Exit code 0 when all of it is there, 1 otherwise. Runs in Windows PowerShell 5.1 and in PowerShell 7, on any system.

.PARAMETER Program
The .exe file.

.PARAMETER Version
The version of the project, as 1.2.3.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $Program,
    [Parameter(Mandatory)] [ValidatePattern('^\d+\.\d+\.\d+$')] [string] $Version,
    [string] $Icon = (Join-Path $PSScriptRoot 'icon-windows.ico')
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$programPath = (Resolve-Path -LiteralPath $Program).ProviderPath
$programName = [IO.Path]::GetFileName($programPath)
$bytes = [IO.File]::ReadAllBytes($programPath)
$script:problems = @()

function Add-Problem([string] $Text) {
    $script:problems += $Text
}

# The two are the same text, also in upper and lower case.
function Test-Value([string] $What, [string] $Actual, [string] $Expected) {
    if ($Actual -cne $Expected) { Add-Problem "$What is '$Actual' instead of '$Expected'" }
}

function Get-Hash([byte[]] $Data, [int] $Offset, [int] $Size) {
    $sha256 = [Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha256.ComputeHash($Data, $Offset, $Size)) } finally { $sha256.Dispose() }
}

# --- The resources: a table of the kinds, in each of its entries a table of the names, in each of these one of the languages.
if ($bytes.Length -lt 64 -or $bytes[0] -ne 0x4D -or $bytes[1] -ne 0x5A) { throw "$programPath is no Windows program" }
$pe = [BitConverter]::ToInt32($bytes, 0x3C)
if ([BitConverter]::ToUInt32($bytes, $pe) -ne 0x00004550) { throw "$programPath has no PE header" }
$sectionCount = [BitConverter]::ToUInt16($bytes, $pe + 6)
$optionalHeaderSize = [BitConverter]::ToUInt16($bytes, $pe + 20)
$optionalHeader = $pe + 24
if ([BitConverter]::ToUInt16($bytes, $optionalHeader) -ne 0x20B) { throw "$programPath is no 64-bit program" }

# Where the byte at an address of the loaded program lies in the file.
function Get-FileOffset([uint32] $Address) {
    for ($i = 0; $i -lt $sectionCount; ++$i) {
        $header = $optionalHeader + $optionalHeaderSize + 40 * $i
        $start = [BitConverter]::ToUInt32($bytes, $header + 12)
        if ($Address -ge $start -and $Address -lt $start + [BitConverter]::ToUInt32($bytes, $header + 16)) {
            return [int] ($Address - $start + [BitConverter]::ToUInt32($bytes, $header + 20))
        }
    }
    throw "$programPath has a resource outside its sections"
}

# The entries of the table at a place in the resources: the name (a number or a text) and the place of what it names.
function Get-TableEntry([int] $Table) {
    $count = [BitConverter]::ToUInt16($bytes, $Table + 12) + [BitConverter]::ToUInt16($bytes, $Table + 14)
    for ($i = 0; $i -lt $count; ++$i) {
        $entry = $Table + 16 + 8 * $i
        $name = [BitConverter]::ToUInt32($bytes, $entry)
        if ($name -band 0x80000000L) {   # a text: its length and its UTF-16 letters
            $at = $resources + [int] ($name -band 0x7FFFFFFFL)
            $name = [Text.Encoding]::Unicode.GetString($bytes, $at + 2, 2 * [BitConverter]::ToUInt16($bytes, $at))
        }
        [PSCustomObject]@{
            Name = "$name"
            At   = $resources + [int] ([BitConverter]::ToUInt32($bytes, $entry + 4) -band 0x7FFFFFFFL)
        }
    }
}

# Every resource of a kind: its name and where its bytes lie in the file.
function Get-Resource([string] $Kind) {
    foreach ($kindEntry in @(Get-TableEntry $resources | Where-Object { $_.Name -eq $Kind })) {
        foreach ($nameEntry in @(Get-TableEntry $kindEntry.At)) {
            foreach ($language in @(Get-TableEntry $nameEntry.At)) {
                [PSCustomObject]@{
                    Name   = $nameEntry.Name
                    Offset = Get-FileOffset ([BitConverter]::ToUInt32($bytes, $language.At))
                    Size   = [int] [BitConverter]::ToUInt32($bytes, $language.At + 4)
                }
            }
        }
    }
}

# Entry 2 of the data directory, which begins 112 bytes into the optional header.
$resourceAddress = [BitConverter]::ToUInt32($bytes, $optionalHeader + 112 + 8 * 2)
if ($resourceAddress -eq 0) {
    Write-Host "::error::$programName has no resources: no icon, no version and no manifest"
    exit 1
}
$resources = Get-FileOffset $resourceAddress
$kinds = @{ Icon = '3'; IconGroup = '14'; Version = '16'; Manifest = '24' }   # RT_ICON, RT_GROUP_ICON, ...

# --- The icon. In the program, as in the .ico file, a header lists the pictures: 6 bytes, then for each picture 12 bytes
# about it (its size, colours and length) and its number; in the .ico file its place, 4 bytes, stands for the number.
$groups = @(Get-Resource $kinds.IconGroup)
if ($groups.Count -ne 1) {
    Add-Problem "$($groups.Count) icons instead of one"
} else {
    Test-Value 'The name of the icon' $groups[0].Name 'IDI_ICON1'
    $pictures = @{}
    foreach ($picture in @(Get-Resource $kinds.Icon)) { $pictures[$picture.Name] = $picture }
    $file = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Icon).ProviderPath)
    $count = [BitConverter]::ToUInt16($file, 4)
    Test-Value 'The number of pictures in the icon' ([BitConverter]::ToUInt16($bytes, $groups[0].Offset + 4)) $count
    for ($i = 0; $i -lt $count -and $script:problems.Count -eq 0; ++$i) {
        $inFile = 6 + 16 * $i
        $inProgram = $groups[0].Offset + 6 + 14 * $i
        $pixels = if ($file[$inFile] -eq 0) { 256 } else { $file[$inFile] }   # 256 does not fit into the byte
        $size = [BitConverter]::ToInt32($file, $inFile + 8)
        $expected = Get-Hash $file ([BitConverter]::ToInt32($file, $inFile + 12)) $size
        $picture = $pictures["$([BitConverter]::ToUInt16($bytes, $inProgram + 12))"]
        if ($null -eq $picture -or $picture.Size -ne $size -or
            (Get-Hash $bytes $picture.Offset $size) -ne $expected) {
            Add-Problem "The icon's picture of $pixels pixels is not that of $([IO.Path]::GetFileName($Icon))"
        }
    }
}

# --- The version. A tree of blocks: length, length of the value, kind, name (UTF-16, ends with 0), value, inner blocks; each
# part begins at a multiple of 4 bytes, counted from the start of the resource. The value of the root is VS_FIXEDFILEINFO,
# the texts are the values of the innermost blocks.
function Get-VersionBlock([int] $Root, [int] $At) {
    $end = $At + [BitConverter]::ToUInt16($bytes, $At)
    $valueLength = [BitConverter]::ToUInt16($bytes, $At + 2)
    $isText = [BitConverter]::ToUInt16($bytes, $At + 4) -eq 1
    $nameEnd = $At + 6
    while ([BitConverter]::ToUInt16($bytes, $nameEnd) -ne 0) { $nameEnd += 2 }
    $value = $Root + (($nameEnd + 2 - $Root + 3) -band -bnot 3)
    $text = $null
    if ($isText -and $valueLength -gt 0) {
        $valueLength *= 2   # it counts letters
        $text = [Text.Encoding]::Unicode.GetString($bytes, $value, $valueLength).Trim([char] 0)
    }
    [PSCustomObject]@{
        Name  = [Text.Encoding]::Unicode.GetString($bytes, $At + 6, $nameEnd - $At - 6)
        Value = $value
        Text  = $text
    }
    $inner = $value + $valueLength
    while ($true) {
        $inner = $Root + (($inner - $Root + 3) -band -bnot 3)
        if ($inner + 6 -gt $end) { break }
        $length = [BitConverter]::ToUInt16($bytes, $inner)
        if ($length -eq 0) { throw "$programPath has a broken version resource" }
        Get-VersionBlock $Root $inner
        $inner += $length
    }
}

$versions = @(Get-Resource $kinds.Version)
$description = ''
if ($versions.Count -ne 1) {
    Add-Problem "$($versions.Count) version resources instead of one"
} else {
    $blocks = @(Get-VersionBlock $versions[0].Offset $versions[0].Offset)
    $fixed = $blocks[0].Value
    foreach ($number in @('file version', 8), @('product version', 16)) {   # each two numbers of 4 bytes, the higher first
        $parts = foreach ($at in 2, 0, 6, 4) { [BitConverter]::ToUInt16($bytes, $fixed + $number[1] + $at) }
        Test-Value "The $($number[0]) as numbers" ($parts -join '.') "$Version.0"
    }
    $texts = @{}
    foreach ($block in $blocks) { if ($null -ne $block.Text) { $texts[$block.Name] = $block.Text } }
    foreach ($name in 'CompanyName', 'FileDescription', 'FileVersion', 'LegalCopyright', 'OriginalFilename', 'ProductName',
                      'ProductVersion') {
        if (-not $texts.ContainsKey($name) -or $texts[$name] -eq '') {
            Add-Problem "The version resource has no $name"
            $texts[$name] = ''
        }
    }
    Test-Value 'The text FileVersion' $texts['FileVersion'] $Version
    Test-Value 'The text ProductVersion' $texts['ProductVersion'] $Version
    Test-Value 'The text OriginalFilename' $texts['OriginalFilename'] $programName
    $description = $texts['FileDescription']
    # The same through Windows' own reader, which Explorer uses.
    if ([Environment]::OSVersion.Platform -eq 'Win32NT') {
        $shown = [Diagnostics.FileVersionInfo]::GetVersionInfo($programPath)
        Test-Value 'The version Windows reads' $shown.ProductVersion $Version
        Test-Value 'The description Windows reads' $shown.FileDescription $description
    }
}

# --- The manifest.
$manifests = @(Get-Resource $kinds.Manifest)
if ($manifests.Count -ne 1) {
    Add-Problem "$($manifests.Count) manifests instead of one"
} else {
    Test-Value 'The number of the manifest' $manifests[0].Name '1'
    $document = New-Object Xml.XmlDocument
    $document.Load((New-Object IO.MemoryStream $bytes, $manifests[0].Offset, $manifests[0].Size))
    $manifest = $document.CreateNavigator()

    # The text of the one element or attribute that the path finds.
    function Test-Manifest([string] $What, [string] $Path, [string] $Expected) {
        $count = $manifest.Evaluate("count($Path)")
        if ($count -ne 1) {
            Add-Problem "The manifest has $count entries for its $What instead of one"
        } else {
            Test-Value "The manifest's $What" $manifest.Evaluate("normalize-space($Path)") $Expected
        }
    }
    function Get-ElementPath([string] $Name, [string] $Namespace) {
        "//*[local-name()='$Name' and namespace-uri()='$Namespace']"
    }
    $settings = 'http://schemas.microsoft.com/SMI/{0}/WindowsSettings'
    Test-Manifest 'version' "/*/*[local-name()='assemblyIdentity']/@version" "$Version.0"
    Test-Manifest 'rights' "$(Get-ElementPath requestedExecutionLevel 'urn:schemas-microsoft-com:asm.v3')/@level" 'asInvoker'
    Test-Manifest 'systems' "$(Get-ElementPath supportedOS 'urn:schemas-microsoft-com:compatibility.v1')/@Id" `
        '{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}'   # Windows 10 and 11
    Test-Manifest 'code page' (Get-ElementPath activeCodePage ($settings -f 2019)) 'UTF-8'
    Test-Manifest 'long paths' (Get-ElementPath longPathAware ($settings -f 2016)) 'true'
    Test-Manifest 'DPI awareness' (Get-ElementPath dpiAwareness ($settings -f 2016)) 'PerMonitorV2'
    # Qt's own manifest is called com.yourcompany.<program>.
    $identity = $manifest.Evaluate("string(/*/*[local-name()='assemblyIdentity']/@name)")
    $name = [IO.Path]::GetFileNameWithoutExtension($programName)
    if ($identity -notlike "*.$name" -or $identity -like 'com.yourcompany.*') {
        Add-Problem "The manifest's name is '$identity', which Target.cmake does not give"
    }
}

if ($script:problems.Count -eq 0) {
    Write-Host "$programName ('$description', $Version): its icon, version and manifest are there"
    exit 0
}
foreach ($problem in $script:problems) { Write-Host "::error::${programName}: $problem" }
exit 1
