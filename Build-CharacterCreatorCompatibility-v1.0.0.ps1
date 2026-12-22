# PowerShell 7. Uses the known-working Bare Frontier CommonLibSF source as a
# build dependency only; does not edit that project or require it in-game.
[CmdletBinding()]
param(
    [string]$ProjectRoot = 'C:\Projects\Starfield\CharacterCreator-Native-DualSense-Compatibility',
    [string]$CommonLibSFSource = 'C:\Projects\Starfield\BareFrontier\lib\commonlibsf'
)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
$root = (Resolve-Path -LiteralPath $ProjectRoot).Path
$source = Join-Path $root 'src\main.cpp'
$header = Join-Path $root 'src\Probe.h'
$test = Join-Path $root 'tests\probe_test.cpp'
$common = Join-Path $root 'lib\commonlibsf'
$dll = Join-Path $root 'build\windows\x64\releasedbg\CharacterCreator_ControllerCompatibility.dll'
$legacyDll = Join-Path $root 'build\windows\x64\releasedbg\CharacterCreator_DualSenseCompatibility.dll'
if (Test-Path -LiteralPath $legacyDll -PathType Leaf) {
    Write-Warning "Old development DLL remains at $legacyDll. Do not include it in the release archive or load it with the renamed DLL."
}

foreach ($p in @($source, $header, $test, (Join-Path $root 'src\ControllerMode.h'), (Join-Path $root 'src\PresetNavigation.h'), (Join-Path $root 'src\PresetFooter.h'), (Join-Path $root 'src\NativeInput.h'), (Join-Path $root 'tests\preset_test.cpp'), (Join-Path $root 'tests\keyboard_test.cpp'), (Join-Path $root 'src\KeyboardModel.h'), (Join-Path $root 'src\KeyboardUI.h'), (Join-Path $root 'src\KeyboardVectorText.h'), (Join-Path $root 'src\DialogFooter.h'), (Join-Path $root 'src\PresetSubtabs.h'), (Join-Path $root 'src\pch.h'), (Join-Path $root 'xmake.lua'))) {
    if (!(Test-Path -LiteralPath $p -PathType Leaf)) { throw "Missing required source file: $p" }
}
if (!(Select-String -LiteralPath $source -SimpleMatch 'v1.0.0 loading' -Quiet)) {
    throw 'Wrong source version; apply the v1.0.0 source overlay.'
}
if (!(Select-String -LiteralPath (Join-Path $root 'xmake.lua') -SimpleMatch 'target("CharacterCreator_ControllerCompatibility")' -Quiet)) {
    throw 'Wrong xmake target; apply the v1.0.0 source overlay.'
}
if (!(Get-Command xmake -ErrorAction SilentlyContinue)) { throw 'xmake not found in PATH. Use your Bare Frontier build environment.' }

if (!(Test-Path -LiteralPath (Join-Path $common 'xmake.lua') -PathType Leaf)) {
    if (!(Test-Path -LiteralPath (Join-Path $CommonLibSFSource 'xmake.lua') -PathType Leaf)) {
        throw "CommonLibSF not found at $CommonLibSFSource. Specify -CommonLibSFSource with the known-working dependency checkout."
    }
    if (Test-Path -LiteralPath $common) {
        throw "Incomplete CommonLibSF directory already exists at $common. Inspect it before retrying."
    }
    New-Item -ItemType Directory -Path $common -Force | Out-Null
    Write-Host "Copying known-working CommonLibSF source into the new project (not modifying the original)."
    & robocopy.exe $CommonLibSFSource $common /E /XD .git .xmake build /XF .git /R:1 /W:1 /NFL /NDL /NJH /NJS /NP
    if ($LASTEXITCODE -ge 8) { throw "CommonLibSF copy failed: $LASTEXITCODE" }
}
if (!(Test-Path -LiteralPath (Join-Path $common 'include\RE\S\ScaleformGFxValue.h') -PathType Leaf)) {
    throw "CommonLibSF copy is incomplete: $common"
}

if (Test-Path -LiteralPath $dll -PathType Leaf) {
    $oldHash = (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
    $backupDir = Join-Path $root 'release-backups'
    New-Item -ItemType Directory -Force -Path $backupDir | Out-Null
    $backup = Join-Path $backupDir "CharacterCreator_ControllerCompatibility-${oldHash}.dll"
    if (!(Test-Path -LiteralPath $backup)) { Copy-Item -LiteralPath $dll -Destination $backup }
    if ((Get-FileHash -LiteralPath $backup -Algorithm SHA256).Hash -ne $oldHash) {
        throw "Backup hash mismatch: $backup"
    }
}
Push-Location $root
try {
    & xmake f -p windows -a x64 -m releasedbg -y
    if ($LASTEXITCODE -ne 0) { throw "xmake configuration failed: $LASTEXITCODE" }
    & xmake build -y CharacterCreatorProbeTests
    if ($LASTEXITCODE -ne 0) { throw "Probe test compilation failed: $LASTEXITCODE" }
    & xmake run CharacterCreatorProbeTests
    if ($LASTEXITCODE -ne 0) { throw "Probe regression failed: $LASTEXITCODE" }
    & xmake build -y CharacterCreatorPresetTests
    if ($LASTEXITCODE -ne 0) { throw "Preset test compilation failed: $LASTEXITCODE" }
    & xmake run CharacterCreatorPresetTests
    if ($LASTEXITCODE -ne 0) { throw "Preset regression failed: $LASTEXITCODE" }
    & xmake build -y CharacterCreatorKeyboardTests
    if ($LASTEXITCODE -ne 0) { throw "Keyboard test compilation failed: $LASTEXITCODE" }
    & xmake run CharacterCreatorKeyboardTests
    if ($LASTEXITCODE -ne 0) { throw "Keyboard regression failed: $LASTEXITCODE" }
    & xmake build -y CharacterCreator_ControllerCompatibility
    if ($LASTEXITCODE -ne 0) { throw "Release DLL build failed: $LASTEXITCODE" }
    if (!(Test-Path -LiteralPath $dll -PathType Leaf)) { throw "Expected DLL missing: $dll" }
    $hash = (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
    Write-Host "Built release DLL: $dll"
    Write-Host "SHA256: $hash"
    Get-Item -LiteralPath $dll | Select-Object Name, Length, LastWriteTime, FullName
} finally {
    Pop-Location
}
