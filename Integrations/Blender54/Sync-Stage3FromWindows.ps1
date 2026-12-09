# Sync the currently verified local Blender Stage 3 C++ source into a Git checkout.
# Run from the repository root on the Windows development computer.
# Does NOT modify the working Blender tree, commit, push, or build automatically.
$ErrorActionPreference = 'Stop'
$repo = (git rev-parse --show-toplevel 2>$null)
if ($LASTEXITCODE -ne 0 -or -not $repo) { throw 'Run this from a Git checkout of BDFR_Hamun_Engine.' }
$repo = $repo.Trim()
$expectedRemote = 'lyingtiger88/BDFR_Hamun_Engine'
$remotes = @(git -C $repo remote -v)
if (-not ($remotes | Where-Object { $_ -match [regex]::Escape($expectedRemote) })) {
    throw 'Git remote does not appear to be the expected Hamun repository.'
}
$branch = (git -C $repo branch --show-current).Trim()
if ($branch -ne 'integration/blender54-viewport-stage3') {
    throw "Checkout integration/blender54-viewport-stage3 first (current: $branch)."
}
$changes = @(git -C $repo status --porcelain --untracked-files=normal)
if ($changes.Count -gt 0) { throw 'Working tree is not clean. Commit/stash changes first.' }
$source = 'D:\HamunDev\Blender\source\blender\draw\engines\hamun\hamun_engine.cc'
if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "Source missing: $source" }
$srcText = [System.IO.File]::ReadAllText($source)
if ($srcText -notmatch '\[HAMUN\]\[stage3\]') {
    throw 'Stage 3 marker missing; refusing to sync a potentially older source.'
}
$rendererSource = 'D:\HamunDev\Hamun\Engine\runtime\src\GpuViewport.cpp'
if (-not (Test-Path -LiteralPath $rendererSource -PathType Leaf)) {
    throw "Renderer source missing: $rendererSource"
}
if ((Get-Item -LiteralPath $rendererSource).Length -lt 10000) {
    throw 'Renderer source is unexpectedly small; refusing to stage.'
}
$dest = Join-Path $repo 'Integrations\Blender54\blender\source\blender\draw\engines\hamun\hamun_engine.cc'
$dir = Split-Path -Parent $dest
New-Item -ItemType Directory -Force -Path $dir | Out-Null
Copy-Item -LiteralPath $source -Destination $dest -Force
$rendererDest = Join-Path $repo 'Integrations\Blender54\renderer\GpuViewport.cpp'
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $rendererDest) | Out-Null
Copy-Item -LiteralPath $rendererSource -Destination $rendererDest -Force

Write-Host 'Copied current local Stage 3 source to the Git checkout.' -ForegroundColor Green
Write-Host "Source SHA256: $((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash)"
Write-Host "Destination SHA256: $((Get-FileHash -LiteralPath $dest -Algorithm SHA256).Hash)"
Write-Host "Renderer source SHA256: $((Get-FileHash -LiteralPath $rendererSource -Algorithm SHA256).Hash)"
Write-Host "Renderer destination SHA256: $((Get-FileHash -LiteralPath $rendererDest -Algorithm SHA256).Hash)"
git -C $repo add -- 'Integrations/Blender54/blender/source/blender/draw/engines/hamun/hamun_engine.cc'
git -C $repo add -- 'Integrations/Blender54/renderer/GpuViewport.cpp'
git -C $repo diff --cached --stat
Write-Host 'Review staged changes, then commit and push when satisfied:' -ForegroundColor Cyan
Write-Host '  git commit -m "feat(blender): import verified Stage 3 viewport and renderer sources"'
Write-Host '  git push -u origin integration/blender54-viewport-stage3'
