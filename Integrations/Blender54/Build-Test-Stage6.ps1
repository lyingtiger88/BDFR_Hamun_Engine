[CmdletBinding()]
param(
    [string]$BuildDirectory = 'D:\HamunDev\build_windows_Release_x64_vc17_Release',
    [string]$BlenderSource = 'D:\HamunDev\Blender\source\blender\draw\engines\hamun\hamun_engine.cc',
    [switch]$RunCTest
)

$ErrorActionPreference = 'Stop'
$expectedBranch = 'feat/blender54-vulkan-device-interop-stage6'
$relative = 'Integrations/Blender54/blender/source/blender/draw/engines/hamun/hamun_engine.cc'

$root = (git rev-parse --show-toplevel 2>$null)
if ($LASTEXITCODE -ne 0 -or -not $root) {
    throw 'Run this script from the Hamun Git checkout.'
}
$root = $root.Trim()
$actualBranch = (git -C $root branch --show-current).Trim()
if ($actualBranch -ne $expectedBranch) {
    throw "Wrong branch: $actualBranch. Expected $expectedBranch."
}
if (@(Get-Process blender, HamunEditorCore -ErrorAction SilentlyContinue).Count -gt 0) {
    throw 'Close Blender and HamunEditorCore before installing the Stage 6 source.'
}
if (-not (Test-Path -LiteralPath $BuildDirectory -PathType Container)) {
    throw "Build directory not found: $BuildDirectory"
}
if (-not (Test-Path -LiteralPath $BlenderSource -PathType Leaf)) {
    throw "Blender integration source not found: $BlenderSource"
}

$sourceInGit = Join-Path $root ($relative -replace '/', '\')
if (-not (Test-Path -LiteralPath $sourceInGit -PathType Leaf)) {
    throw "Stage 6 source is missing from this checkout: $sourceInGit"
}
$trackedBlob = (git -C $root rev-parse "HEAD:$relative").Trim()
$workingBlob = (git -C $root hash-object -- $sourceInGit).Trim()
if ($LASTEXITCODE -ne 0 -or $trackedBlob -ne $workingBlob) {
    throw 'The Stage 6 integration source has uncommitted changes. Commit or revert them before building.'
}
$installedHash = (Get-FileHash -LiteralPath $BlenderSource -Algorithm SHA256).Hash
$sourceHash = (Get-FileHash -LiteralPath $sourceInGit -Algorithm SHA256).Hash
$backup = "$BlenderSource.stage6-backup-$(Get-Date -Format yyyyMMdd_HHmmss)"
$changed = $installedHash -ne $sourceHash

if ($changed) {
    Copy-Item -LiteralPath $BlenderSource -Destination $backup
    Copy-Item -LiteralPath $sourceInGit -Destination $BlenderSource -Force
    Write-Host "Previous Blender source backed up to: $backup" -ForegroundColor Cyan
}

try {
    Write-Host '[1/3] Building Blender draw target...' -ForegroundColor Cyan
    cmake --build $BuildDirectory --config Release --target bf_draw -- /m
    if ($LASTEXITCODE -ne 0) { throw 'bf_draw build failed.' }

    Write-Host '[2/3] Building Blender executable...' -ForegroundColor Cyan
    cmake --build $BuildDirectory --config Release --target blender -- /m
    if ($LASTEXITCODE -ne 0) { throw 'blender build failed.' }

    if ($RunCTest) {
        Write-Host '[3/3] Running configured CTest suite...' -ForegroundColor Cyan
        ctest --test-dir $BuildDirectory -C Release --output-on-failure
        if ($LASTEXITCODE -ne 0) { throw 'CTest reported failures.' }
    }
    else {
        Write-Host '[3/3] CTest skipped. Re-run with -RunCTest to execute it.' -ForegroundColor Yellow
    }

    Write-Host 'HAMUN STAGE 6.1 BUILD SUCCEEDED' -ForegroundColor Green
    Write-Host 'Native GPU mode is opt-in. Set HAMUN_STAGE6_NATIVE_GPU=1 before launching Blender.'
    Write-Host 'Select the HAMUN Vulkan viewport engine to exercise the new path.'
}
catch {
    if ($changed -and (Test-Path -LiteralPath $backup)) {
        Copy-Item -LiteralPath $backup -Destination $BlenderSource -Force
        Write-Warning 'Build failed; the original Blender integration source was restored.'
    }
    throw
}
