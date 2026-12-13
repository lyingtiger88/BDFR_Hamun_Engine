# Hamun Local Build and Test Guide

This guide defines the repeatable local validation gate for the current Hamun CMake project.

## Prerequisites

- Git.
- CMake 3.22.1 or newer.
- A C++20 toolchain.
- Windows: Visual Studio 2022 or newer with the Desktop development with C++ workload and a Windows SDK.
- Linux: a supported C++ compiler and the usual build tools (build-essential on Debian/Ubuntu).
- Network access for the first configure if CMake has not already downloaded the pinned miniaudio dependency.

Optional SDK integrations such as AMD FSR and TressFX are disabled unless explicitly enabled. They are not required for the baseline local test.

## Windows: one-command validation

Open PowerShell in the repository root:

~~~powershell
Set-ExecutionPolicy -Scope Process Bypass
.\scripts\Run-Local-SmokeTests.ps1
~~~

The script uses a separate build-local directory. It does not delete or overwrite an existing build directory.

To choose a different build directory, configuration, or parallelism:

~~~powershell
.\scripts\Run-Local-SmokeTests.ps1 -BuildDirectory "build-win-release" -Configuration Release -Parallel 4
~~~

To run only the audio smoke test after building the configured targets:

~~~powershell
.\scripts\Run-Local-SmokeTests.ps1 -TestFilter "^HamunAudioSmoke$"
~~~

## Linux

The same PowerShell script can be run with PowerShell 7 (pwsh) after installing CMake and a C++20 compiler:

~~~powershell
pwsh ./scripts/Run-Local-SmokeTests.ps1
~~~

The script disables Windows-only editor, launcher, and Direct3D targets on non-Windows platforms.

## What the script does

1. Configures the repository with BUILD_TESTING=ON and HAMUN_ENABLE_AUDIO=ON.
2. Enables the native editor, launcher, and Direct3D 11/12 options on Windows.
3. Builds all configured targets, including the registered test executables.
4. Runs the CTest suite with failure output enabled.
5. Returns a non-zero exit code if configure, build, or tests fail.

Building all configured targets before running CTest is intentional. A CTest configuration can register tests from multiple modules; building only one test executable and then running the entire CTest suite can produce misleading "executable not found" failures.

## Blender integration boundary

The top-level CMake validation does **not** prove that the separate Blender 5.4 fork and its native viewport bridge work end-to-end. The Blender integration files are maintained separately from the native HamunEditor target. After the engine baseline passes, validate the Blender fork against the exact local Blender source tree and native DLL build that are intended for testing.

Do not treat a successful headless Vulkan device smoke test as proof of viewport rendering, GPU-to-GPU presentation, texture correctness, or Blender edit-mode compatibility.

## Audio CI note

The dedicated Audio workflow builds HamunAudioSmoke only. It must run CTest with the ^HamunAudioSmoke$ filter so it does not attempt to launch unrelated test executables that the audio-only job did not build. The local script above instead builds all configured targets and then runs the full registered CTest suite.

## Success criterion

A local validation is considered passed only when all three stages complete successfully:

- CMake configure.
- Full build of configured targets.
- CTest suite (or an explicitly selected test filter).

A successful build alone is not a successful test run.
