cmake_minimum_required(VERSION 3.20)
project(godot_fidelity_wireframe LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Standalone CLI tool (no Godot linkage required for offline generation)
add_executable(fidelity_wireframe
    src/main.cpp
    src/fidelity_wireframe.cpp
)
target_include_directories(fidelity_wireframe PRIVATE include)

# Optional: when godot-cpp is present, also build a GDExtension shared library
# that exposes the same API to GDScript / C#.
option(BUILD_GDEXTENSION "Build Godot 4 GDExtension" OFF)
if(BUILD_GDEXTENSION)
    # Expect godot-cpp as a subdirectory or installed package
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/godot-cpp/CMakeLists.txt")
        add_subdirectory(godot-cpp)
        add_library(fidelity_wireframe_gd SHARED
            src/fidelity_wireframe.cpp
            src/gdextension_entry.cpp
        )
        target_include_directories(fidelity_wireframe_gd PRIVATE include)
        target_link_libraries(fidelity_wireframe_gd PRIVATE godot-cpp)
        set_target_properties(fidelity_wireframe_gd PROPERTIES
            OUTPUT_NAME "fidelity_wireframe"
            PREFIX ""
        )
    else()
        message(WARNING "godot-cpp not found; skipping GDExtension target")
    endif()
endif()

install(TARGETS fidelity_wireframe RUNTIME DESTINATION bin)
