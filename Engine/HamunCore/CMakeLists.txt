add_library(HamunCore STATIC
  src/Log.cpp
  src/FrameProfiler.cpp
  src/GameTiming.cpp
  "${CMAKE_CURRENT_SOURCE_DIR}/../../ThirdParty/UPBGE/Ketsji/KX_TimeLogger.cpp"
)
target_include_directories(HamunCore PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../ThirdParty/UPBGE/Ketsji")
target_include_directories(HamunCore PUBLIC include)
target_compile_features(HamunCore PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(HamunCore PRIVATE /W4 /permissive-)
else()
  target_compile_options(HamunCore PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(BUILD_TESTING AND NOT ANDROID)
  add_executable(HamunFrameProfilerTests tests/FrameProfilerTests.cpp)
  target_link_libraries(HamunFrameProfilerTests PRIVATE HamunCore)
  add_test(NAME HamunFrameProfilerTests COMMAND HamunFrameProfilerTests)
  add_executable(HamunGameTimingTests tests/GameTimingTests.cpp)
  target_link_libraries(HamunGameTimingTests PRIVATE HamunCore)
  add_test(NAME HamunGameTimingTests COMMAND HamunGameTimingTests)
endif()
