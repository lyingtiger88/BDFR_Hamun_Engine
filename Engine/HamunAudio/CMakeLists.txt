include(FetchContent)

# Keep the upstream dependency reproducible and avoid building its optional tools.
set(MINIAUDIO_INSTALL OFF CACHE BOOL "Do not install fetched miniaudio" FORCE)
set(MINIAUDIO_BUILD_EXAMPLES OFF CACHE BOOL "Do not build miniaudio examples" FORCE)
set(MINIAUDIO_BUILD_TESTS OFF CACHE BOOL "Do not build miniaudio tests" FORCE)
set(MINIAUDIO_BUILD_TOOLS OFF CACHE BOOL "Do not build miniaudio tools" FORCE)
set(MINIAUDIO_NO_LIBVORBIS ON CACHE BOOL "Keep optional Vorbis codec dependency disabled" FORCE)
set(MINIAUDIO_NO_LIBOPUS ON CACHE BOOL "Keep optional Opus codec dependency disabled" FORCE)

FetchContent_Declare(
  miniaudio
  GIT_REPOSITORY https://github.com/mackron/miniaudio.git
  GIT_TAG 0.11.26
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(miniaudio)

add_library(HamunAudio STATIC
  src/AudioEngine.cpp
)

target_include_directories(HamunAudio PUBLIC include)
target_link_libraries(HamunAudio
  PUBLIC HamunCore
  PRIVATE miniaudio miniaudio_common_options
)
target_compile_features(HamunAudio PUBLIC cxx_std_20)

if(MSVC)
  target_compile_options(HamunAudio PRIVATE /W4 /permissive-)
else()
  target_compile_options(HamunAudio PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(BUILD_TESTING)
  add_executable(HamunAudioSmoke tests/AudioSmoke.cpp)
  target_link_libraries(HamunAudioSmoke PRIVATE HamunAudio)
  add_test(NAME HamunAudioSmoke COMMAND HamunAudioSmoke)
endif()
