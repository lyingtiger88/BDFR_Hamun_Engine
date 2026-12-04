# Stage 4 pass 1: install the version-controlled Blender viewport source.
# Executes only if the local Stage 3 baseline matches the verified SHA256.
# Run from the Git checkout of this branch; close HamunEditorCore.exe first.
$ErrorActionPreference = 'Stop'
$root = (git rev-parse --show-toplevel 2>$null)
if ($LASTEXITCODE -ne 0 -or -not $root) { throw 'Run this from a Hamun Git checkout.' }
$root = $root.Trim()
$branch = (git -C $root branch --show-current).Trim()
if ($branch -ne 'perf/blender-viewport-stage4-buffer-reuse') { throw "Wrong branch: $branch" }
$src = Join-Path $root 'Integrations\Blender54\blender\source\blender\draw\engines\hamun\hamun_engine.cc'
$dst = 'D:\HamunDev\Blender\source\blender\draw\engines\hamun\hamun_engine.cc'
$build = 'D:\HamunDev\build_windows_Release_x64_vc17_Release'
$expectedStage3 = 'D2574CB8723429E5FBA61DD9D64641137CFA1A0F19CB5C530B4256EACE9C4E0C'
if (-not (Test-Path -LiteralPath $src -PathType Leaf)) { throw "Git source missing: $src" }
if (-not (Test-Path -LiteralPath $dst -PathType Leaf)) { throw "Local source missing: $dst" }
if (-not (Test-Path -LiteralPath $build -PathType Container)) { throw "Build directory missing: $build" }
$running = @(Get-Process HamunEditorCore -ErrorAction SilentlyContinue)
if ($running.Count -gt 0) { throw 'Close HamunEditorCore.exe before building.' }
$current = (Get-FileHash -LiteralPath $dst -Algorithm SHA256).Hash
$target = (Get-FileHash -LiteralPath $src -Algorithm SHA256).Hash
if ($current -eq $target) {
  Write-Host 'Stage 4 source is already installed. Building only.' -ForegroundColor Cyan
}
elseif ($current -ne $expectedStage3) {
  throw "Local file changed since the verified Stage 3 snapshot. Refusing overwrite. Current SHA256: $current"
}
$backup = "$dst.stage4-backup-$(Get-Date -Format yyyyMMdd_HHmmss)"
if ($current -ne $target) {
  Copy-Item -LiteralPath $dst -Destination $backup
  Copy-Item -LiteralPath $src -Destination $dst -Force
  Write-Host "Backup: $backup"
}
try {
  cmake --build $build --config Release --target bf_draw -- /m
  if ($LASTEXITCODE -ne 0) { throw 'bf_draw build failed' }
  cmake --build $build --config Release --target blender -- /m
  if ($LASTEXITCODE -ne 0) { throw 'blender build failed' }
  Write-Host 'HAMUN STAGE4 BUFFER REUSE BUILD SUCCESS' -ForegroundColor Green
}
catch {
  if ($current -ne $target -and (Test-Path -LiteralPath $backup)) {
    Copy-Item -LiteralPath $backup -Destination $dst -Force
    Write-Warning "Source restored from backup. Build output may require rebuilding Stage 3."
  }
  throw
}
