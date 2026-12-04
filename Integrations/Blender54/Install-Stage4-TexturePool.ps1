# Stage 4.2 — version-controlled, guarded GPU texture pool installation.
# Close HamunEditorCore.exe. Run from the Hamun Git checkout on Windows.
$ErrorActionPreference = 'Stop'
$root = (git rev-parse --show-toplevel 2>$null)
if ($LASTEXITCODE -ne 0 -or -not $root) { throw 'Run this in the Hamun Git checkout.' }
$root = $root.Trim()
$expectedBranch = 'perf/blender54-texture-pool-stage4-2'
if ((git -C $root branch --show-current).Trim() -ne $expectedBranch) {
  throw "Checkout $expectedBranch before running."
}
if (@(Get-Process HamunEditorCore -ErrorAction SilentlyContinue).Count -gt 0) {
  throw 'Close HamunEditorCore.exe before building.'
}
$relative = 'Integrations/Blender54/blender/source/blender/draw/engines/hamun/hamun_engine.cc'
$source = Join-Path $root ($relative -replace '/', '\')
$installed = 'D:\HamunDev\Blender\source\blender\draw\engines\hamun\hamun_engine.cc'
$build = 'D:\HamunDev\build_windows_Release_x64_vc17_Release'
$baselineBlob = 'fef55239981a1665f7b0e4b389e3ae0269fc6b38' # Stage 4.1
if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "Git source missing: $source" }
if (-not (Test-Path -LiteralPath $installed -PathType Leaf)) { throw "Installed source missing: $installed" }
if (-not (Test-Path -LiteralPath $build -PathType Container)) { throw "Build folder missing: $build" }
$gitBlob = (git -C $root hash-object --path=$relative -- $installed).Trim()
if ($LASTEXITCODE -ne 0) { throw 'Could not hash installed source.' }
$targetHash = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash
$currentHash = (Get-FileHash -LiteralPath $installed -Algorithm SHA256).Hash
if ($currentHash -ne $targetHash -and $gitBlob -ne $baselineBlob) {
  throw "Installed source is not the expected Stage 4.1 baseline (Git blob $gitBlob). No changes made."
}
$backup = "$installed.stage4-2-backup-$(Get-Date -Format yyyyMMdd_HHmmss)"
$updated = $currentHash -ne $targetHash
if ($updated) {
  Copy-Item -LiteralPath $installed -Destination $backup
  Copy-Item -LiteralPath $source -Destination $installed -Force
  Write-Host "Backup saved: $backup" -ForegroundColor Cyan
}
try {
  cmake --build $build --config Release --target bf_draw -- /m
  if ($LASTEXITCODE -ne 0) { throw 'bf_draw build failed' }
  cmake --build $build --config Release --target blender -- /m
  if ($LASTEXITCODE -ne 0) { throw 'blender build failed' }
  Write-Host 'HAMUN STAGE4.2 TEXTURE POOL BUILD SUCCESS' -ForegroundColor Green
}
catch {
  if ($updated -and (Test-Path -LiteralPath $backup)) {
    Copy-Item -LiteralPath $backup -Destination $installed -Force
    Write-Warning 'Source restored. The previous binary may need a Stage 4.1 rebuild.'
  }
  throw
}
