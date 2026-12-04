# Install the version-controlled addon with simultaneous RMB-look and WASD.
# The editor must be closed. This affects only the installed Blender addon, not the C++ DLL.
$ErrorActionPreference = 'Stop'
$root = (git rev-parse --show-toplevel 2>$null)
if ($LASTEXITCODE -ne 0 -or -not $root) { throw 'Run this from a Hamun Git checkout.' }
$root = $root.Trim()
$branch = (git -C $root branch --show-current).Trim()
if ($branch -ne 'feat/blender54-simultaneous-look-move') { throw "Wrong branch: $branch" }
if (@(Get-Process HamunEditorCore -ErrorAction SilentlyContinue).Count -gt 0) {
  throw 'Close HamunEditorCore before installing.'
}
$src = Join-Path $root 'Integrations\Blender54\addons\hamun_authoring_tools\__init__.py'
$dst = 'D:\HamunDev\build_windows_Release_x64_vc17_Release\bin\Release\5.4\scripts\addons\hamun_authoring_tools\__init__.py'
$oldHash = 'D4C0ABB96965B7121CE28613C8134358F5096A37EDE69595C7F0255E55DA59C5'
if (-not (Test-Path -LiteralPath $src -PathType Leaf)) { throw "Git addon missing: $src" }
if (-not (Test-Path -LiteralPath $dst -PathType Leaf)) { throw "Installed addon missing: $dst" }
$current = (Get-FileHash -LiteralPath $dst -Algorithm SHA256).Hash
$target = (Get-FileHash -LiteralPath $src -Algorithm SHA256).Hash
if ($current -eq $target) {
  Write-Host 'Addon already up to date.' -ForegroundColor Cyan
  exit 0
}
if ($current -ne $oldHash) { throw "Installed addon differs from verified navigation fix ($current). No files modified." }
$backup = "$dst.simultaneous-look-backup-$(Get-Date -Format yyyyMMdd_HHmmss)"
Copy-Item -LiteralPath $dst -Destination $backup
try {
  Copy-Item -LiteralPath $src -Destination $dst -Force
  if ((Get-FileHash -LiteralPath $dst -Algorithm SHA256).Hash -ne $target) {
    throw 'Hash verification failed'
  }
  Write-Host "HAMUN simultaneous look + WASD addon installed. Backup: $backup" -ForegroundColor Green
}
catch {
  Copy-Item -LiteralPath $backup -Destination $dst -Force
  throw
}
