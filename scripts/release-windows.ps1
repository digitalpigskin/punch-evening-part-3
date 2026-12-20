# The Windows test release: out\release\punch-evening-part-3-test-<version>-windows-x64.zip.
#
# Builds the committed HEAD (and the SDK commit it points to), not the working tree, in a clean export under
# out\release\src, so nothing uncommitted and no path from this machine's checkout gets in. The preset
# release-static links the C++ runtime into the exe, so testers need no Visual C++ Redistributable. The exe's
# DLL imports are checked: Windows system DLLs and vulkan-1.dll (installed with every GPU driver) are
# expected; any other DLL is copied from beside the exe if the build put it there, else the script stops.
# dxcompiler.dll, which the Vulkan renderer loads at run time (so it is not an import), ships with its
# licence, kept in scripts\release\licenses as the Vulkan SDK does not include it. The zip holds no game data: no disc image, settings, saves or logs.
#
# Needs what .\build.ps1 needs, and assets\default.xbe (.\build.ps1 extracts it from your disc image).
#   .\scripts\release-windows.ps1 [-Version <name>] [-Reuse]
#     version: the short commit by default
#     -Reuse: package the last build in out\release\src again, without exporting and rebuilding
param([string]$Version = "", [switch]$Reuse)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root
if (-not $Version) { $Version = (git rev-parse --short HEAD).Trim() }
$Name = "punch-evening-part-3-test-$Version-windows-x64"
$Out = Join-Path $Root "out\release"
$Src = Join-Path $Out "src"
$Pkg = Join-Path $Out $Name
$Zip = Join-Path $Out "$Name.zip"

function Die($msg) {
    Write-Host "error: $msg" -ForegroundColor Red
    if (Test-Path $Pkg) { Remove-Item -Recurse -Force $Pkg }
    exit 1
}
function Run([scriptblock]$cmd) { & $cmd; if ($LASTEXITCODE -ne 0) { Die "failed: $cmd" } }
# Windows' own tar: from Git Bash, "tar" is GNU tar, which misreads C:\ paths
$Tar = Join-Path $env:SystemRoot "System32\tar.exe"

if (-not (Test-Path (Join-Path $Root "assets\default.xbe"))) {
    Die "assets\default.xbe is missing: put your disc image in assets\ and run .\build.ps1 once"
}
git diff --quiet HEAD -- . ':!assets'
if ($LASTEXITCODE -ne 0) { Write-Host "note: uncommitted changes are left out; the release is built from HEAD" }

if ($Reuse) {
    Write-Host "[1/3] source: the last export in out\release\src (-Reuse)"
    Write-Host "[2/3] build: skipped (-Reuse)"
    foreach ($p in $Pkg, $Zip) { if (Test-Path $p) { Remove-Item -Recurse -Force $p } }
} else {
    $head = (git rev-parse --short HEAD).Trim()
    $sdk = (git rev-parse HEAD:sdk).Trim()
    Write-Host "[1/3] source: HEAD $head, SDK $($sdk.Substring(0, 7))"
    foreach ($p in $Src, $Pkg, $Zip) { if (Test-Path $p) { Remove-Item -Recurse -Force $p } }
    New-Item -ItemType Directory -Force (Join-Path $Src "sdk"), (Join-Path $Src "assets") | Out-Null
    Run { git archive -o (Join-Path $Out "src.tar") HEAD }
    Run { git -C sdk archive -o (Join-Path $Out "sdk.tar") $sdk }
    Run { & $Tar -xf (Join-Path $Out "src.tar") -C $Src }
    Run { & $Tar -xf (Join-Path $Out "sdk.tar") -C (Join-Path $Src "sdk") }
    Remove-Item (Join-Path $Out "src.tar"), (Join-Path $Out "sdk.tar")
    $xbe = (Get-Item (Join-Path $Root "assets\default.xbe")).ResolvedTarget
    if (-not $xbe) { $xbe = Join-Path $Root "assets\default.xbe" }
    Copy-Item $xbe (Join-Path $Src "assets\default.xbe")

    Write-Host "[2/3] build (.\build.ps1 -Preset release-static in the clean export: a full recompile)"
    # CMake's warnings arrive on stderr; with "Stop", PowerShell 5.1 turns them into errors when output is redirected
    $ErrorActionPreference = "Continue"
    & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $Src "build.ps1") -Preset release-static
    $built = $LASTEXITCODE
    $ErrorActionPreference = "Stop"
    if ($built -ne 0) { Die "the build failed" }
}
$exe = Join-Path $Src "out\build\release-static\PunchEvening.exe"
if (-not (Test-Path $exe)) { Die "the build made no $exe" }

Write-Host "[3/3] package"
New-Item -ItemType Directory -Force (Join-Path $Pkg "assets"), (Join-Path $Pkg "licenses") | Out-Null
Copy-Item $exe $Pkg

# DLL imports: llvm-readobj comes with clang, which the build needs anyway
$imports = & llvm-readobj --coff-imports $exe | Select-String -Pattern '^\s*Name: (\S+\.dll)' |
    ForEach-Object { $_.Matches[0].Groups[1].Value } | Sort-Object -Unique
$system = '^(kernel32|user32|gdi32|shell32|ole32|oleaut32|advapi32|ws2_32|winmm|imm32|version|setupapi|cfgmgr32|' +
          'hid|dinput8|xinput1_4|dwmapi|uxtheme|shlwapi|comdlg32|bcrypt|ntdll|dbghelp|d3d12|dxgi|d3dcompiler_47|' +
          'vulkan-1|api-ms-win-.*|ext-ms-win-.*)\.dll$'
$shipped = @()
foreach ($dll in $imports) {
    if ($dll -match $system) { continue }
    if ($dll -match '^(vcruntime|msvcp|ucrtbase)') {
        Die "the exe needs $dll (the dynamic C++ runtime): testers would need the Visual C++ Redistributable. Link it statically (/MT) first."
    }
    $beside = Join-Path (Split-Path $exe) $dll
    if (-not (Test-Path $beside)) { Die "the exe imports $dll, which is neither a Windows DLL nor beside the exe" }
    Copy-Item $beside $Pkg
    $shipped += $dll
}
Write-Host "  DLL imports: $($imports -join ', ')"
# loaded at run time, so not in the import table
$dxc = Join-Path (Split-Path $exe) "dxcompiler.dll"
if (Test-Path $dxc) {
    Copy-Item $dxc $Pkg
    $shipped += "dxcompiler.dll"
    Copy-Item (Join-Path $Root "scripts\release\licenses\DirectXShaderCompiler.txt") (Join-Path $Pkg "licenses")
} else {
    Write-Host "  note: no dxcompiler.dll beside the exe; the Vulkan renderer needs it unless the exe links glslang"
}
if ($shipped) { Write-Host "  shipped beside the exe: $($shipped -join ', ')" }
$unlicensed = $shipped | Where-Object { $_ -ne "dxcompiler.dll" }
if ($unlicensed) { Write-Host "  note: add the licences of $($unlicensed -join ', ') to licenses\" }

# CRLF line ends, which every Windows editor shows
(Get-Content (Join-Path $Root "scripts\release\README-windows.txt") -Raw).Replace("@VERSION@", $Version).Replace("`r`n", "`n").Replace("`n", "`r`n") |
    Set-Content -NoNewline -Encoding ascii (Join-Path $Pkg "README.txt")
Copy-Item (Join-Path $Src "LICENSE") (Join-Path $Pkg "LICENSE.txt")
Copy-Item (Join-Path $Src "sdk\LICENSE") (Join-Path $Pkg "LICENSE-SDK.txt")
Copy-Item (Join-Path $Src "sdk\THIRD_PARTY.txt") (Join-Path $Pkg "THIRD_PARTY.txt")
Copy-Item (Join-Path $Src "sdk\res\fonts\OFL.txt") (Join-Path $Pkg "licenses\Barlow-OFL.txt")
# The Windows build compiles shaders with DXC only. glslang and SPIRV-Tools would be linked in statically if
# CMake found them (XBE_GLSLANG, XBE_SPIRV); the zip carries no licence for them, so stop rather than ship one.
$cache = Join-Path $Src "out\build\release-static\CMakeCache.txt"
if (-not (Test-Path $cache)) { Die "no $cache to check the shader compilers in" }
$linked = Select-String -Path $cache -Pattern '^(XBE_GLSLANG|XBE_SPIRV):FILEPATH=(.+)$' |
    Where-Object { $_.Matches[0].Groups[2].Value -notmatch 'NOTFOUND$' } | ForEach-Object { $_.Matches[0].Groups[1].Value }
if ($linked) {
    Die "the build links $($linked -join ' and ') (glslang / SPIRV-Tools): add their licences to scripts\release\licenses and copy them here first"
}
Set-Content -Encoding ascii (Join-Path $Pkg "assets\PUT-YOUR-DISC-IMAGE-HERE.txt") "Put your disc image (.iso or .xiso) here. See README.txt."
Compress-Archive -Path $Pkg -DestinationPath $Zip
Remove-Item -Recurse -Force $Pkg

Write-Host ""
Write-Host "  $Zip"
Write-Host "  sha256 $((Get-FileHash -Algorithm SHA256 $Zip).Hash.ToLower())"
