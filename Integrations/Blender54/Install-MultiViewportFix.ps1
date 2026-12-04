# Install the multi-viewport cache isolation fix in the local Blender source.
# Close HamunEditorCore before running this from the Git checkout.
$ErrorActionPreference = 'Stop'
$root = (git rev-parse --show-toplevel 2>$null)
if ($LASTEXITCODE -ne 0 -or -not $root) { throw 'Run this script from the Hamun Git checkout.' }
$root = $root.Trim()
$expectedBranch = 'fix/blender54-multi-viewport-isolation'
if ((git -C $root branch --show-current).Trim() -ne $expectedBranch) {
  throw "Wrong branch. Expected $expectedBranch."
}
if (@(Get-Process HamunEditorCore -ErrorAction SilentlyContinue).Count -gt 0) {
  throw 'Close all HamunEditorCore windows before installing.'
}
$relative = 'Integrations/Blender54/blender/source/blender/draw/engines/hamun/hamun_engine.cc'
$source = Join-Path $root ($relative -replace '/', '\')
$installed = 'D:\HamunDev\Blender\source\blender\draw\engines\hamun\hamun_engine.cc'
$build = 'D:\HamunDev\build_windows_Release_x64_vc17_Release'
$expectedStage42Blob = '7396e0258b8916f7862733f4dfd4a6f5dd0c75da'
if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "Git source missing: $source" }
if (-not (Test-Path -LiteralPath $installed -PathType Leaf)) { throw "Installed source missing: $installed" }
if (-not (Test-Path -LiteralPath $build -PathType Container)) { throw "Build folder missing: $build" }
$gitBlob = (git -C $root hash-object --path=$relative -- $installed).Trim()
if ($LASTEXITCODE -ne 0) { throw 'Could not hash installed source.' }
$currentHash = (Get-FileHash -LiteralPath $installed -Algorithm SHA256).Hash
$targetHash = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash
if ($currentHash -ne $targetHash -and $gitBlob -ne $expectedStage42Blob) {
  throw "Installed source differs from the expected Stage 4.2 baseline ($gitBlob). No files modified."
}
$modified = $currentHash -ne $targetHash
$backup = "$installed.multi-viewport-backup-$(Get-Date -Format yyyyMMdd_HHmmss)"
if ($modified) {
  Copy-Item -LiteralPath $installed -Destination $backup
  Copy-Item -LiteralPath $source -Destination $installed -Force
  Write-Host "Backup saved: $backup" -ForegroundColor Cyan
}
try {
  cmake --build $build --config Release --target bf_draw -- /m
  if ($LASTEXITCODE -ne 0) { throw 'bf_draw build failed' }
  cmake --build $build --config Release --target blender -- /m
  if ($LASTEXITCODE -ne 0) { throw 'blender build failed' }
  Write-Host 'HAMUN MULTI-VIEWPORT CACHE ISOLATION BUILD SUCCESS' -ForegroundColor Green
}
catch {
  if ($modified -and (Test-Path -LiteralPath $backup)) {
    Copy-Item -LiteralPath $backup -Destination $installed -Force
    Write-Warning 'Source restored from backup. Rebuild previous Stage 4.2 binary if needed.'
  }
  throw
}
