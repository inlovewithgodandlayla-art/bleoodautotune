# Header-only DSP core (no JUCE dependency).
add_library(bleoodtune INTERFACE)
target_include_directories(bleoodtune INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)

if(BLEOOD_BUILD_TOOLS)
    add_executable(bleoodtune_cli tools/bleoodtune_cli.cpp)
    target_link_libraries(bleoodtune_cli PRIVATE bleoodtune)
    add_executable(test_param_mapping tests/test_param_mapping.cpp)
    target_link_libraries(test_param_mapping PRIVATE bleoodtune)
endif()
