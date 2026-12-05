cmake_minimum_required(VERSION 3.22)
project(BLEOODTUNE VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static MSVC runtime: the plugin then runs without installing the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(BLEOOD_BUILD_PLUGIN "Build the VST3 plugin (downloads JUCE)" ON)
option(BLEOOD_BUILD_TOOLS  "Build the offline engine test tools" ON)

add_subdirectory(engine)
if(BLEOOD_BUILD_PLUGIN)
    add_subdirectory(plugin)
endif()
