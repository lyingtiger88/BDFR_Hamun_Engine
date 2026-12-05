# Install the Stage 5 Blender UV + image-texture bridge.
# Run from this Git checkout after closing HamunEditorCore.exe.
$ErrorActionPreference = 'Stop'
$root = (git rev-parse --show-toplevel 2>$null)
if ($LASTEXITCODE -ne 0 -or -not $root) { throw 'Run this script from the Hamun Git checkout.' }
$root = $root.Trim()
$expectedBranch = 'feat/blender54-uv-image-texture-stage5'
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
$expectedStage43Blob = '788d6206c7369c4e0ec9caafa4243cc0b01e0214'
if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "Git source missing: $source" }
if (-not (Test-Path -LiteralPath $installed -PathType Leaf)) { throw "Installed source missing: $installed" }
if (-not (Test-Path -LiteralPath $build -PathType Container)) { throw "Build folder missing: $build" }
$installedBlob = (git -C $root hash-object --path=$relative -- $installed).Trim()
if ($LASTEXITCODE -ne 0) { throw 'Could not hash installed source.' }
$currentHash = (Get-FileHash -LiteralPath $installed -Algorithm SHA256).Hash
$targetHash = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash
# The installed source can be the Stage 4.3 baseline OR an earlier Stage 5
# commit on this branch. Accept only blobs recorded in Git history, never an
# arbitrary local edit. This also supports subsequent diagnostic-only updates.
$approvedBlobs = @($expectedStage43Blob)
$historyCommits = @(git -C $root log --format=%H HEAD -- $relative)
if ($LASTEXITCODE -ne 0) { throw 'Could not verify Git source history.' }
foreach ($revision in $historyCommits) {
  if (-not $revision) { continue }
  $historyBlob = (git -C $root rev-parse "$($revision):$relative" 2>$null)
  if ($LASTEXITCODE -eq 0 -and $historyBlob) {
    $approvedBlobs += $historyBlob.Trim()
  }
}
if ($currentHash -ne $targetHash -and $installedBlob -notin $approvedBlobs) {
  throw "Installed source is not a known Stage 4.3/5 Git revision ($installedBlob). No files modified."
}
# Do not install an uncommitted modification of the integration source.
$trackedBlob = (git -C $root rev-parse "HEAD:$relative").Trim()
$sourceBlob = (git -C $root hash-object -- $source).Trim()
if ($trackedBlob -ne $sourceBlob) {
  throw 'Stage 5 integration source has uncommitted edits. No files modified.'
}
$modified = $currentHash -ne $targetHash
$backup = "$installed.stage5-texture-backup-$(Get-Date -Format yyyyMMdd_HHmmss)"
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
  Write-Host 'HAMUN STAGE 5 UV + IMAGE TEXTURE BRIDGE BUILD SUCCESS' -ForegroundColor Green
}
catch {
  if ($modified -and (Test-Path -LiteralPath $backup)) {
    Copy-Item -LiteralPath $backup -Destination $installed -Force
    Write-Warning 'Source restored from backup. Rebuild the previous binary if needed.'
  }
  throw
}
