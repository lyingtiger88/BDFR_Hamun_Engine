add_library(HamunWorld STATIC
  src/StreamingScheduler.cpp
  src/World.cpp
  src/SceneGraph.cpp
)
target_include_directories(HamunWorld PUBLIC include)
target_link_libraries(HamunWorld PUBLIC HamunCore)
target_compile_features(HamunWorld PUBLIC cxx_std_20)

if(BUILD_TESTING AND NOT ANDROID)
  add_executable(HamunSceneGraphTests tests/SceneGraphTests.cpp)
  target_link_libraries(HamunSceneGraphTests PRIVATE HamunWorld)
  add_test(NAME HamunSceneGraphTests COMMAND HamunSceneGraphTests)
endif()
