# Blender 5.4 HAMUN navigation timer fix. Tested source is read from the local installation.
# The complete updated addon is copied into this Git branch for future version-controlled changes.
# Close HamunEditorCore before running this script.
$ErrorActionPreference = 'Stop'
$root = (git rev-parse --show-toplevel 2>$null)
if ($LASTEXITCODE -ne 0 -or -not $root) { throw 'Run this script from the Hamun Git checkout.' }
$root = $root.Trim()
$branch = (git -C $root branch --show-current).Trim()
if ($branch -ne 'fix/blender54-navigation-timer-event') { throw "Wrong branch: $branch" }
$changes = @(git -C $root status --porcelain --untracked-files=normal)
if ($changes.Count -gt 0) { throw 'Git checkout is not clean. Commit or stash changes first.' }
if (@(Get-Process HamunEditorCore -ErrorAction SilentlyContinue).Count -gt 0) {
  throw 'Close HamunEditorCore before modifying the addon.'
}
$installed = 'D:\HamunDev\build_windows_Release_x64_vc17_Release\bin\Release\5.4\scripts\addons\hamun_authoring_tools\__init__.py'
if (-not (Test-Path -LiteralPath $installed -PathType Leaf)) { throw "Addon missing: $installed" }
$original = [System.IO.File]::ReadAllText($installed)
$old = 'if event.type == "TIMER" and event.timer == self._timer:'
$new = 'if event.type == "TIMER":'
$matches = $original.Split([string[]]@($old), [System.StringSplitOptions]::None).Length - 1
if ($matches -ne 1) { throw "Expected exactly one navigation timer condition; found $matches. No files modified." }
$updated = $original.Replace($old, $new)
$dest = Join-Path $root 'Integrations\Blender54\addons\hamun_authoring_tools\__init__.py'
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $dest) | Out-Null
$backup = "$installed.nav-timer-backup-$(Get-Date -Format yyyyMMdd_HHmmss)"
Copy-Item -LiteralPath $installed -Destination $backup
$utf8 = [System.Text.UTF8Encoding]::new($false)
[System.IO.File]::WriteAllText($dest, $updated, $utf8)
try {
  Copy-Item -LiteralPath $dest -Destination $installed -Force
  if ((Get-FileHash -LiteralPath $dest -Algorithm SHA256).Hash -ne (Get-FileHash -LiteralPath $installed -Algorithm SHA256).Hash) {
    throw 'Hash mismatch after installation'
  }
}
catch {
  Copy-Item -LiteralPath $backup -Destination $installed -Force
  throw
}
git -C $root add -- 'Integrations/Blender54/addons/hamun_authoring_tools/__init__.py'
Write-Host "Navigation addon backed up: $backup" -ForegroundColor Cyan
Write-Host "Patched addon SHA256: $((Get-FileHash -LiteralPath $dest -Algorithm SHA256).Hash)"
git -C $root diff --cached --stat
Write-Host 'Patch installed and staged in Git. Restart Hamun and test navigation.' -ForegroundColor Green
Write-Host 'After successful testing, run:'
Write-Host '  git commit -m "fix(blender): handle modal TIMER without Event.timer"'
Write-Host '  git push -u origin fix/blender54-navigation-timer-event'
