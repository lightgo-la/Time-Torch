# Last step of Scripts\package_windows.ps1 -Release: takes files out that must not or need not be given away, and puts the
# licence, the readme and the notices of all libraries in the game next to it.
# The libraries are those in the link list of the Shipping build (Intermediate\...\TimeTorch-Win64-Shipping.exe.rsp).
# Check the list again after a change of the engine version. A licence that cannot be found stops the script.
param([Parameter(Mandatory)][string]$Folder, [Parameter(Mandatory)][string]$EngineDir)
$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path

# dvp.dll: GPUDirect for video cards. Its licence forbids passing it on without consent, and the engine only loads it when
#   MediaIO.EnableGPUDirect is switched on. d3d12SDKLayers.dll: the debug layer of Direct3D. Manifest_*.txt: notes of the packaging tool.
Get-ChildItem $Folder -Recurse -File -Include 'dvp.dll', 'd3d12SDKLayers.dll', 'Manifest_*.txt' | ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force; Write-Host "Left out: $($_.Name)" }

# Name; licence file in Engine\Source\ThirdParty\Licenses. Without a file: where the licence is.
$Parts = @(
    'Animation Compression Library (ACL)|Animation Compression Library_V2.1.0.LICENSE'
    'AMD GPU Services (AGS)||MIT licence (conditions: see MsQuic), https://github.com/GPUOpen-LibrariesAndSDKs/AGS_SDK'
    'BLAKE3|Blake3_License.txt'
    'curl|libcurl_v8.16.0.license'
    'Direct3D 12 Agility SDK (Microsoft)|AgilitySDK_v1.619.3.license'
    'DirectML (Microsoft)|DirectML_v1.15.4.license'
    'Draco||Apache License 2.0 (conditions: see Font Roboto), https://github.com/google/draco'
    'Expat|libexpat_License.txt'
    'FreeType|Freetype2.14.1_License.TXT'
    'HarfBuzz|Harfbuzz_v12.2.0.license'
    'ICU|ICU_v78.1.license'
    'Imath|Imath_LICENSE.txt'
    'Intel Extensions Framework||MIT licence (conditions: see MsQuic), Copyright (C) Intel Corporation'
    'ITT API (Intel)|ITTAPI_License.txt'
    'libjpeg-turbo|libjpeg-turbo_License.txt'
    'libogg|libOgg_v1.3.5.LICENSE.txt'
    'libpas||BSD 2-Clause licence (conditions: see LZ4), https://opensource.org/license/bsd-2-clause/, Copyright (c) Apple Inc. and Epic Games, Inc.'
    'libpng|libPNG_v1.6.44_License.txt'
    'LibTIFF|LibTiff_License.txt'
    'libvorbis|libvorbis_v1.3.7.LICENSE.txt'
    'libvpx||BSD 3-Clause licence (conditions: see WebRTC), https://github.com/webmproject/libvpx/blob/master/LICENSE, Copyright (c) The WebM Project authors'
    'libwebm||BSD 3-Clause licence (conditions: see WebRTC), https://github.com/webmproject/libwebm, Copyright (c) Google Inc.'
    'libwebsockets|libwebsockets_notice.txt'
    'libyuv||BSD 3-Clause licence (conditions: see WebRTC), https://chromium.googlesource.com/libyuv/libyuv/+/master/LICENSE, Copyright The LibYuv Project Authors'
    'LZ4|LZ4_License.txt'
    'MikkTSpace|MikkTSpace_License.txt'
    'minizip-ng||zlib licence (conditions: see zlib), https://github.com/zlib-ng/minizip-ng'
    'MsQuic|MsQuic_License.txt'
    'nghttp2|nghttp2_v1.64.0.license'
    'NVIDIA NVAPI|NVAPI_v615.license'
    'NVIDIA Aftermath SDK||Copyright NVIDIA Corporation, https://developer.nvidia.com/nsight-aftermath'
    'oneTBB (Intel)|oneTBB_LICENSE.txt'
    'ONNX Runtime|Onnxruntime_v1.24.1.license'
    'OpenAPV|OpenAPV_vv0.2.0.1.license'
    'OpenColorIO|OpenColorIO_library_v2.4.1.license'
    'OpenEXR|OpenEXR_License.txt'
    'OpenJPH||BSD 2-Clause licence (conditions: see LZ4), https://github.com/aous72/OpenJPH'
    'OpenSSL|OpenSSL_License.txt'
    'Opus|Opus_License.txt'
    'pystring||BSD 3-Clause licence (conditions: see WebRTC), https://github.com/imageworks/pystring'
    'Realtime Math (RTM)|Realtime Math_v2.2.0.LICENSE'
    'SQLite|SQLite_v3.47.1.license'
    'WebRTC|WebRTC_License.txt'
    'xxHash|xxHash_License.txt'
    'yaml-cpp||MIT licence (conditions: see MsQuic), https://github.com/jbeder/yaml-cpp'
    'zlib|Zlib_License.txt'
    'Font Roboto|ROBOTO_License.txt'
    'Fonts Noto|Noto_License.txt'
    'Fonts Droid Sans||Apache License 2.0 (text: see Font Roboto), Copyright (c) Google Corporation'
)
$Licences = Join-Path $EngineDir 'Engine\Source\ThirdParty\Licenses'
$Strict = New-Object Text.UTF8Encoding($false, $true)
$Line = '=' * 100
$Out = New-Object Text.StringBuilder
$null = $Out.AppendLine("THIRD PARTY NOTICES`r`n`r`nTime Torch is made with Unreal Engine, which contains these libraries and fonts. Not every one of them is used by the game.`r`n")
foreach ($Part in $Parts) {
    $Name, $File, $Where = $Part.Split('|')
    if ($File) {
        $Path = Join-Path $Licences $File
        if (-not (Test-Path -LiteralPath $Path)) { throw "No licence text for ${Name}: $Path. Look for the one of this engine version." }
        $Bytes = [IO.File]::ReadAllBytes($Path)
        try { $Words = $Strict.GetString($Bytes) } catch { $Words = [Text.Encoding]::GetEncoding(1252).GetString($Bytes) }
    }
    else { $Words = $Where }
    $null = $Out.AppendLine("$Line`r`n$Name`r`n$Line`r`n`r`n$($Words.Trim([char]0xFEFF).Trim())`r`n")
}
$Utf8 = New-Object Text.UTF8Encoding($true)
[IO.File]::WriteAllText((Join-Path $Folder 'THIRD_PARTY_NOTICES.txt'), $Out.ToString(), $Utf8)
$Licence = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'LICENSE.txt')) + [IO.File]::ReadAllText((Join-Path $Root 'LICENSE'))
[IO.File]::WriteAllText((Join-Path $Folder 'LICENSE.txt'), ($Licence -replace "`r?`n", "`r`n"), $Utf8)
[IO.File]::WriteAllText((Join-Path $Folder 'README.txt'), ([IO.File]::ReadAllText((Join-Path $PSScriptRoot 'README.txt')) -replace "`r?`n", "`r`n"), $Utf8)
Write-Host "Licence, readme and $($Parts.Count) notices are next to the game."
