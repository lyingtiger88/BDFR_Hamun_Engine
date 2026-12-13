cmake_minimum_required(VERSION 3.22.1)
project(BDFR_Hamun_Engine VERSION 0.5.0 LANGUAGES C CXX)

include(CTest)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Keep Windows test builds self-contained and avoid requiring the VC runtime DLLs.
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(HAMUN_BUILD_SANDBOX "Build Hamun Engine sandbox" ON)
option(HAMUN_BUILD_LAUNCHER "Build Hamun project launcher" ${WIN32})
option(HAMUN_BUILD_EDITOR "Build Hamun editor shell" ${WIN32})
option(HAMUN_BUILD_ANDROID_GAME "Build Hamun Android game bootstrap" OFF)
option(HAMUN_ENABLE_D3D12 "Enable Direct3D 12 backend" ${WIN32})
option(HAMUN_ENABLE_D3D11 "Enable Direct3D 11 compatibility backend" ${WIN32})
option(HAMUN_ENABLE_VULKAN "Enable Vulkan backend foundation" ON)
option(HAMUN_ENABLE_GLES "Enable OpenGL ES backend foundation" ON)
option(HAMUN_ENABLE_AUDIO "Build the HamunAudio module (fetches pinned miniaudio)" ON)
option(HAMUN_WITH_TRESSFX_SDK "Compile against the external AMD TressFX SDK integration" OFF)
set(HAMUN_TRESSFX_SDK_DIR "" CACHE PATH "Path to the AMD TressFX SDK root")
option(HAMUN_WITH_FSR_SDK "Compile the AMD FSR SDK context bridge" OFF)
set(HAMUN_FSR_SDK_DIR "" CACHE PATH "Path to the AMD FidelityFX/FSR SDK root")

add_subdirectory(Engine/HamunCore)

if(HAMUN_ENABLE_AUDIO)
  add_subdirectory(Engine/HamunAudio)
endif()
add_subdirectory(Engine/HamunPlatform)
add_subdirectory(Engine/HamunProject)
add_subdirectory(Engine/HamunAssets)
add_subdirectory(Engine/HamunRHI)
add_subdirectory(Engine/HamunGraph)
add_subdirectory(Engine/HamunRenderer)
add_subdirectory(Engine/HamunUpscale)
add_subdirectory(Engine/HamunHair)
add_subdirectory(Engine/HamunWorld)

if(HAMUN_BUILD_SANDBOX)
  add_subdirectory(Samples/Sandbox)
endif()

if(ANDROID AND HAMUN_BUILD_ANDROID_GAME)
  add_subdirectory(Platforms/Android/native)
endif()


if(HAMUN_BUILD_LAUNCHER AND WIN32)
  add_subdirectory(Tools/HamunLauncher)
endif()

if(HAMUN_BUILD_EDITOR AND WIN32)
  add_subdirectory(Tools/HamunEditor)
endif()
