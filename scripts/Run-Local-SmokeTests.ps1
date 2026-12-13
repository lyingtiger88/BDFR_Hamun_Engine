[CmdletBinding()]
param(
    [string]$BuildDirectory = "build-local",
    [ValidateSet("Debug", "Release", "RelWithDebInfo", "MinSizeRel")]
    [string]$Configuration = "Release",
    [ValidateRange(1, 64)]
    [int]$Parallel = 4,
    [string]$TestFilter = ""
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path

if ([System.IO.Path]::IsPathRooted($BuildDirectory)) {
    $buildPath = [System.IO.Path]::GetFullPath($BuildDirectory)
}
else {
    $buildPath = [System.IO.Path]::GetFullPath((Join-Path $repoRoot $BuildDirectory))
}

if ($buildPath -eq $repoRoot) {
    throw "BuildDirectory must be a dedicated subdirectory, not the repository root."
}

$cmakeCommand = Get-Command "cmake" -ErrorAction Stop
$ctestCommand = Get-Command "ctest" -ErrorAction Stop

function Invoke-CheckedNativeCommand {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Executable,
        [Parameter(Mandatory = $true)]
        [string[]]$Arguments,
        [Parameter(Mandatory = $true)]
        [string]$StepName
    )

    Write-Host ""
    Write-Host "=== $StepName ===" -ForegroundColor Cyan
    Write-Host "$Executable $($Arguments -join ' ')"

    & $Executable @Arguments
    $exitCode = $LASTEXITCODE

    if ($exitCode -ne 0) {
        throw "$StepName failed with exit code $exitCode."
    }
}

Write-Host "Hamun local validation" -ForegroundColor Green
Write-Host "Repository : $repoRoot"
Write-Host "Build      : $buildPath"
Write-Host "Config     : $Configuration"
Write-Host "Parallel   : $Parallel"

$configureArguments = @(
    "-S", $repoRoot,
    "-B", $buildPath,
    "-DBUILD_TESTING=ON",
    "-DHAMUN_ENABLE_AUDIO=ON",
    "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"
)

$runningOnWindows = ($env:OS -eq "Windows_NT")

if ($runningOnWindows) {
    $configureArguments += @(
        "-DHAMUN_BUILD_EDITOR=ON",
        "-DHAMUN_BUILD_LAUNCHER=ON",
        "-DHAMUN_ENABLE_D3D12=ON",
        "-DHAMUN_ENABLE_D3D11=ON"
    )
}
else {
    $configureArguments += @(
        "-DHAMUN_BUILD_EDITOR=OFF",
        "-DHAMUN_BUILD_LAUNCHER=OFF",
        "-DHAMUN_ENABLE_D3D12=OFF",
        "-DHAMUN_ENABLE_D3D11=OFF",
        "-DCMAKE_BUILD_TYPE=$Configuration"
    )
}

Invoke-CheckedNativeCommand -Executable $cmakeCommand.Source -Arguments $configureArguments -StepName "Configure Hamun"

$buildArguments = @(
    "--build", $buildPath,
    "--config", $Configuration,
    "--parallel", $Parallel.ToString()
)

Invoke-CheckedNativeCommand -Executable $cmakeCommand.Source -Arguments $buildArguments -StepName "Build all configured targets"

$testArguments = @(
    "--test-dir", $buildPath,
    "-C", $Configuration,
    "--output-on-failure",
    "--no-tests=error"
)

if (-not [string]::IsNullOrWhiteSpace($TestFilter)) {
    $testArguments += @("-R", $TestFilter)
}

Invoke-CheckedNativeCommand -Executable $ctestCommand.Source -Arguments $testArguments -StepName "Run CTest suite"

Write-Host ""
Write-Host "HAMUN LOCAL VALIDATION PASSED" -ForegroundColor Green
Write-Host "Build output: $buildPath"
