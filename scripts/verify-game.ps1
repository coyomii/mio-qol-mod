param(
    [string]$GameDirectory = (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
)

$ErrorActionPreference = 'Stop'

$expectedSha256 = 'D59F30BA32B4859E1118E063CFB160620ABEF8CA6DE8CE5748DA6EFA1D4212DC'
$expectedTimeDateStamp = 0x699C409F
$expectedSizeOfImage = 0x02904000
$exe = Join-Path $GameDirectory 'mio.exe'
if (-not (Test-Path -LiteralPath $exe)) {
    throw "mio.exe was not found in: $GameDirectory"
}

$actualSha256 = (Get-FileHash -Algorithm SHA256 -LiteralPath $exe).Hash
if ($actualSha256 -ne $expectedSha256) {
    throw "Unsupported mio.exe SHA-256: $actualSha256"
}

$bytes = [System.IO.File]::ReadAllBytes($exe)
$peOffset = [BitConverter]::ToInt32($bytes, 0x3C)
if ([Text.Encoding]::ASCII.GetString($bytes, $peOffset, 4) -ne "PE`0`0") {
    throw 'mio.exe does not contain a valid PE signature.'
}

$sectionCount = [BitConverter]::ToUInt16($bytes, $peOffset + 6)
$optionalHeaderSize = [BitConverter]::ToUInt16($bytes, $peOffset + 20)
$timeDateStamp = [BitConverter]::ToUInt32($bytes, $peOffset + 8)
$optionalHeaderOffset = $peOffset + 24
$optionalHeaderMagic = [BitConverter]::ToUInt16($bytes, $optionalHeaderOffset)
if ($optionalHeaderMagic -ne 0x20B) {
    throw "Expected a PE32+ (x64) executable, got optional-header magic 0x$('{0:X}' -f $optionalHeaderMagic)."
}
$sizeOfImage = [BitConverter]::ToUInt32($bytes, $optionalHeaderOffset + 56)
if ($timeDateStamp -ne $expectedTimeDateStamp) {
    throw "Unsupported PE timestamp: 0x$('{0:X8}' -f $timeDateStamp)"
}
if ($sizeOfImage -ne $expectedSizeOfImage) {
    throw "Unsupported PE image size: 0x$('{0:X8}' -f $sizeOfImage)"
}
$sectionOffset = $peOffset + 24 + $optionalHeaderSize
$sections = for ($index = 0; $index -lt $sectionCount; $index++) {
    $offset = $sectionOffset + ($index * 40)
    $name = [Text.Encoding]::ASCII.GetString($bytes, $offset, 8).Trim([char]0)
    [pscustomobject]@{
        Name = $name
        VirtualSize = [BitConverter]::ToUInt32($bytes, $offset + 8)
        VirtualAddress = [BitConverter]::ToUInt32($bytes, $offset + 12)
        RawSize = [BitConverter]::ToUInt32($bytes, $offset + 16)
        RawAddress = [BitConverter]::ToUInt32($bytes, $offset + 20)
    }
}

$targets = @(
    [pscustomobject]@{
        Name = 'trinket_slot_cost'
        Rva = 0x62D840
        Signature = '41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC 48'
    },
    [pscustomobject]@{
        Name = 'Loca::try_translate'
        Rva = 0x5B7470
        Signature = '56 48 83 EC 30 83 79 60 00 74 26 48 89 CE 48 83'
    },
    [pscustomobject]@{
        Name = 'Loca::translate'
        Rva = 0x5B7510
        Signature = '41 56 56 57 53 48 83 EC 48 4D 89 C6 48 89 D6 48'
    },
    [pscustomobject]@{
        Name = 'mio_take_damage'
        Rva = 0x9FA580
        Signature = '41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC F8'
    },
    [pscustomobject]@{
        Name = 'mio_take_platform_damage'
        Rva = 0x9FBFB0
        Signature = '41 57 41 56 41 54 56 57 53 48 81 EC 58 0C 00 00'
    },
    [pscustomobject]@{
        Name = 'update_jump'
        Rva = 0x9D02E0
        Signature = '41 56 56 57 53 48 81 EC 98 00 00 00 0F 29 B4 24'
    },
    [pscustomobject]@{
        Name = 'update_charge'
        Rva = 0x9CF300
        Signature = '41 57 41 56 56 57 55 53 48 81 EC 88 00 00 00 0F'
    },
    [pscustomobject]@{
        Name = 'update_hook'
        Rva = 0x9DCC00
        Signature = '41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC 58'
    },
    [pscustomobject]@{
        Name = 'update_spider'
        Rva = 0x9D9BC0
        Signature = '80 3D 52 97 73 00 00 0F 84 03 71 FF FF E9 6E CD'
    },
    [pscustomobject]@{
        Name = 'mio_movement'
        Rva = 0x9EA150
        Signature = '41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC 88'
    },
    [pscustomobject]@{
        Name = 'wind-force gate immediate'
        Rva = 0x9EC164
        Signature = '00'
    },
    [pscustomobject]@{
        Name = 'ice-surface mask immediate (ground path A)'
        Rva = 0x9ECE70
        Signature = '04'
    },
    [pscustomobject]@{
        Name = 'ice-surface mask immediate (ground path B)'
        Rva = 0x9ECE8B
        Signature = '04'
    },
    [pscustomobject]@{
        Name = 'mio_take_platform_damage_simple'
        Rva = 0x9FCA80
        Signature = '48 83 EC 48 48 8B 05 BD 59 6B 00 48 31 E0 48 89'
    },
    [pscustomobject]@{
        Name = 'Loot::spawn'
        Rva = 0x5E7270
        Signature = '41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC B8'
    },
    [pscustomobject]@{
        Name = 'Fx_system::spawn_death_coins_fx'
        Rva = 0xAFC780
        Signature = '41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC E8'
    },
    [pscustomobject]@{
        Name = 'Array<Combat_hit>::push'
        Rva = 0x351970
        Signature = '56 57 48 83 EC 28 48 89 D6 48 89 CF 8B 11 8B 41'
    },
    [pscustomobject]@{
        Name = 'Combat_system::get_fighter'
        Rva = 0xAD2F70
        Signature = '56 48 83 EC 30 48 8B 05 CC F4 5D 00 48 31 E0 48'
    },
    [pscustomobject]@{
        Name = 'get_real_damage_dealer'
        Rva = 0x652480
        Signature = '56 57 48 83 EC 28 48 89 CE 48 8B 41 08 48 8B 48'
    },
    [pscustomobject]@{
        Name = 'Node2::is_descendant_of'
        Rva = 0x77C520
        Signature = '48 39 D1 74 23 66 66 2E 0F 1F 84 00 00 00 00 00'
    },
    [pscustomobject]@{
        Name = 'ImGui::Render'
        Rva = 0x442C60
        Signature = '41 57 41 56 41 54 56 57 55 53 48 81 EC B0 00 00'
    },
    [pscustomobject]@{
        Name = 'ImGui::GetForegroundDrawList'
        Rva = 0x42FCC0
        Signature = '48 8B 05 A9 6D CB 00 48 8B 80 38 1D 00 00 48 8B'
    },
    [pscustomobject]@{
        Name = 'ImGui::GetMainViewport'
        Rva = 0x4471B0
        Signature = '48 83 EC 28 48 8B 05 B5 F8 C9 00 83 B8 48 1F 00'
    },
    [pscustomobject]@{
        Name = 'ImDrawList::AddRectFilled'
        Rva = 0x494890
        Signature = '41 57 41 56 56 57 53 48 83 EC 30 41 81 F9 00 00'
    },
    [pscustomobject]@{
        Name = 'ImDrawList::AddText'
        Rva = 0x496300
        Signature = '41 56 56 57 53 48 83 EC 68 48 8B 05 38 C1 C1 00'
    },
    [pscustomobject]@{
        Name = 'ImDrawList::AddText(font)'
        Rva = 0x495A00
        Signature = '41 56 56 57 55 53 48 81 EC 80 00 00 00 0F 29 74'
    },
    [pscustomobject]@{
        Name = 'ImFontAtlas::Build'
        Rva = 0x498DD0
        Signature = '56 53 48 81 EC C8 00 00 00 48 8B 05 68 96 C1 00'
    },
    [pscustomobject]@{
        Name = 'ImFontAtlas::AddFontFromFileTTF'
        Rva = 0x499790
        Signature = '41 56 56 57 53 48 81 EC 68 01 00 00 0F 29 B4 24'
    },
    [pscustomobject]@{
        Name = 'ImFontAtlas::GetGlyphRangesChineseSimplifiedCommon'
        Rva = 0x4A2130
        Signature = '66 83 3D A8 93 C3 00 00 74 08 48 8D 05 9F 93 C3'
    },
    [pscustomobject]@{
        Name = 'ImGui::GetIO'
        Rva = 0x4318A0
        Signature = '48 83 EC 28 48 8B 05 C5 51 CB 00 48 85 C0 74 09'
    },
    [pscustomobject]@{
        Name = 'ImFont::FindGlyphNoFallback'
        Rva = 0x4A29B0
        Signature = '0F B7 C2 48 63 51 18 48 39 D0 73 22 48 8B 51 20'
    }
)

foreach ($target in $targets) {
    $section = $sections | Where-Object {
        $size = [Math]::Max($_.VirtualSize, $_.RawSize)
        $target.Rva -ge $_.VirtualAddress -and
        $target.Rva -lt ($_.VirtualAddress + $size)
    } | Select-Object -First 1
    if (-not $section) {
        throw "RVA 0x$('{0:X}' -f $target.Rva) is outside all PE sections."
    }

    $expected = @($target.Signature.Split(' ') | ForEach-Object {
        [Convert]::ToByte($_, 16)
    })
    $fileOffset = $section.RawAddress + ($target.Rva - $section.VirtualAddress)
    for ($index = 0; $index -lt $expected.Count; $index++) {
        if ($bytes[$fileOffset + $index] -ne $expected[$index]) {
            throw "Signature mismatch for $($target.Name) at RVA 0x$('{0:X}' -f $target.Rva)."
        }
    }
    Write-Host "PASS  $($target.Name)  RVA 0x$('{0:X}' -f $target.Rva)"
}

Write-Host "PASS  mio.exe SHA-256 $actualSha256"
Write-Host "PASS  PE timestamp 0x$('{0:X8}' -f $timeDateStamp)"
Write-Host "PASS  PE image size 0x$('{0:X8}' -f $sizeOfImage)"
Write-Host 'Current game build is compatible with this Mod release.'
