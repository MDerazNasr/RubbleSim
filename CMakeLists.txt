cmake_minimum_required(VERSION 3.20)

#names the project
project(RubbleSim VERSION 0.1.0 LANGUAGES C CXX)

#CMAKE_BUILD_TYPE - cmake built in variable for the build type. Empty counts as false
#CMAKE_CONFIGURATION_TYPES - set by tools as Xcode that chopose the type at build time, so we leave them alone
#Debug is the new value
# FORCE - overwrite the exisiting cache memory --> without force, set won't overwrite


#Build debig unless the dev chose a type   
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type: Debug or Release" FORCE)
    message(STATUS "No build type chosen; using Debug")
endif()

#include loads additional Cmake fucntionaliyty
#FetchContent is a cmake module for downloading and adding extermal libraries 
# FetchContent_Declare describes a dependency that CMake may
# download.
#
# glfw is the local name we give the dependency.
#
# GIT_REPOSITORY specifies where its source code is stored.
#
# GIT_TAG 3.4 tells CMake to use GLFW version 3.4. Specifying a
# version helps every developer build with the same library code.
#
# set assigns a CMake variable.
#
# OFF represents a disabled option.
#
# CACHE places the value in the CMake configuration cache.
#
# BOOL says the value is Boolean, meaning either ON or OFF.
#
# "" is an empty description required by this form of set.
#
# FORCE replaces any older cached value.
#
# We disable the GLFW documentation, tests, and examples because
# RubbleSim only needs the GLFW library.
#
# FetchContent_MakeAvailable downloads GLFW when necessary and
# makes its CMake target available to our project.
include(FetchContent)

# Every dependency is built as a static library unless its own CMake insists
# otherwise (MuJoCo does: libmujoco is always shared). GLFW's own default is
# already OFF, but MuJoCo's default is ON, and whichever is added first would
# set it for everyone; saying it here keeps that independent of their order.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build dependencies as static libraries" FORCE)

# GLAD's generator is a Python module. Prefer the Python interpreter available
# from the command line so its installed modules are used during the build.
find_program(RUBBLESIM_PYTHON_EXECUTABLE NAMES python3 REQUIRED)
set(Python_EXECUTABLE "${RUBBLESIM_PYTHON_EXECUTABLE}")
# GLAD runs a Python script that imports jinja2. Check for it now, so a missing
# module stops the configure step with a clear message.
execute_process(
    # Run: <our python> -c "import jinja2"
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}" -c "import jinja2"
    # Save the exit code. 0 means the import worked.
    RESULT_VARIABLE RUBBLESIM_JINJA2_RESULT
    # Hide Python's own output and error text.
    OUTPUT_QUIET
    ERROR_QUIET
)

# Anything other than 0 means the check failed.
if(NOT RUBBLESIM_JINJA2_RESULT EQUAL 0)
    # Stop configuring and tell the user how to fix it.
    message(FATAL_ERROR
        "RubbleSim needs the Python module 'jinja2' to generate GLAD.\n"
        "Python checked: ${RUBBLESIM_PYTHON_EXECUTABLE}\n"
        "Install jinja2 for that Python, or choose another one with\n"
        "-DRUBBLESIM_PYTHON_EXECUTABLE=/path/to/python3"
    )
endif()

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git 
    GIT_TAG 3.4
)

#SOURCE_SUBDIR cmake tells CMake that GLAD keeps its CMake project inside the cmake directory.
#glad_add_library generates an OpenGL loader.
#glad_gl_core_33 is our name for the generated library.
#STATIC places the GLAD implementation directly into our executable.
#REPRODUCIBLE ensures generation uses a fixed OpenGL specification.
#API gl:core=3.3 requests OpenGL 3.3 with the core profile.
FetchContent_Declare(
    glad
    GIT_REPOSITORY https://github.com/Dav1dde/glad.git
    GIT_TAG v2.0.8
    SOURCE_SUBDIR cmake
)

FetchContent_MakeAvailable(glad)

glad_add_library(
    glad_gl_core_33
    STATIC
    REPRODUCIBLE
    API gl:core=3.3
)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    glm
    URL https://github.com/g-truc/glm/archive/refs/tags/1.0.3.tar.gz
    URL_HASH SHA256=6775e47231a446fd086d660ecc18bcd076531cfedd912fbd66e576b118607001
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(glfw glm)

# doctest: a single-header C++ test framework. We only need its library target,
# not its own tests, its prebuilt main() or its install rules.
FetchContent_Declare(
    doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.5.3
    GIT_SHALLOW TRUE
)
set(DOCTEST_WITH_TESTS OFF CACHE BOOL "" FORCE)
set(DOCTEST_WITH_MAIN_IN_STATIC_LIB OFF CACHE BOOL "" FORCE)
set(DOCTEST_NO_INSTALL ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(doctest)

# stb_image and stb_image_write: read and write PNG files (P7.2). Two
# public-domain header files; only rendering/Image.cpp compiles their code.
# Pinned to one commit by its archive's hash.
FetchContent_Declare(
    stb
    URL https://github.com/nothings/stb/archive/6b5799bae8a1fe3792691ef4b72ae26434c3e799.tar.gz
    URL_HASH SHA256=87e9ecd2d2e0cb8fa35bf5a93ea6ca3999595ea4f0a4738ed1aac0a34cbd4da9
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(stb)
add_library(stb INTERFACE)
# SYSTEM: their own warnings aren't ours to fix.
target_include_directories(stb SYSTEM INTERFACE ${stb_SOURCE_DIR})

# nlohmann/json: reads scenario files. Header-only; the release archive holds
# just what is needed.
FetchContent_Declare(
    json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(json)

# Dear ImGui: the on-screen control panel. It has no CMake build of its own, so
# we list its sources: the core plus the GLFW and OpenGL 3 backends.
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.9
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imgui)
add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)
# SYSTEM: warnings inside ImGui's headers are not ours to fix.
target_include_directories(imgui SYSTEM
    PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui PUBLIC glfw)

# MuJoCo: the second physics engine (Phase 4, decision D38), for objects that
# roll, tip and stack by shape. Its release archive is pinned by hash like GLM's.
# SYSTEM: warnings inside MuJoCo's headers are not ours to fix. Only the core
# library is needed: no examples, viewer, tests or Python helpers.
FetchContent_Declare(
    mujoco
    URL https://github.com/google-deepmind/mujoco/archive/refs/tags/4.1.0.tar.gz
    URL_HASH SHA256=9d99e3066fa5901b6cdaf98efd768779b1f6fff18d2f4765ee30f8e2f374b59e
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SYSTEM
)
set(MUJOCO_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(MUJOCO_BUILD_SIMULATE OFF CACHE BOOL "" FORCE)
set(MUJOCO_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(MUJOCO_TEST_PYTHON_UTIL OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(mujoco)
# MuJoCo always builds as a shared library (libmujoco.dylib). We never step
# through its code in a debugger, so optimise it even in our Debug builds:
# unoptimised physics would make Debug tests and the app needlessly slow.
target_compile_options(mujoco PRIVATE $<$<CONFIG:Debug>:-O2>)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# rubblesim_core: simulation code with no window or OpenGL dependency. Tests and
# headless benchmarks link only this library.
# STATIC builds a .a archive that is copied into whatever links to it.
add_library(rubblesim_core STATIC
    src/CommandLine.cpp
    src/Version.cpp
    src/export/ExportCheck.cpp
    src/export/ExportStats.cpp
    src/export/FrameExport.cpp
    src/export/Metadata.cpp
    src/export/OutputLayout.cpp
    src/profiling/Benchmark.cpp
    src/profiling/BenchmarkCsv.cpp
    src/profiling/BenchmarkSummary.cpp
    src/profiling/Hardware.cpp
    src/profiling/FrameProfile.cpp
    src/replay/Determinism.cpp
    src/replay/Keyframes.cpp
    src/replay/Player.cpp
    src/replay/Recording.cpp
    src/replay/StateHash.cpp
    src/replay/Timeline.cpp
    src/rendering/Batching.cpp
    src/rendering/Camera.cpp
    src/rendering/OrbitCamera.cpp
    src/rendering/Overlays.cpp
    src/rendering/DebugLines.cpp
    src/rendering/DebugOverlays.cpp
    src/rendering/Depth.cpp
    src/rendering/OccupancyView.cpp
    src/rendering/ScreenLabels.cpp
    src/rendering/TrajectoryTrails.cpp
    src/rendering/DrawParts.cpp
    src/rendering/HeatmapView.cpp
    src/rendering/IdMask.cpp
    src/rendering/Image.cpp
    src/rendering/PixelLook.cpp
    src/rendering/PrimitiveFactory.cpp
    src/rendering/Sensor.cpp
    src/rendering/SensorView.cpp
    src/rendering/RobotAnimator.cpp
    src/rendering/RobotModel.cpp
    src/sim/Aabb.cpp
    src/sim/Broadphase.cpp
    src/sim/Contact.cpp
    src/sim/ContactHeatmap.cpp
    src/sim/ContactGraph.cpp
    src/sim/FixedStepClock.cpp
    src/sim/Generator.cpp
    src/sim/InputSource.cpp
    src/sim/Object.cpp
    src/sim/Occupancy.cpp
    src/sim/PauseControl.cpp
    src/sim/Pusher.cpp
    src/sim/Random.cpp
    src/sim/Scenario.cpp
    src/sim/PathTimeline.cpp
    src/sim/RunMetrics.cpp
    src/sim/SceneBuilder.cpp
    src/sim/Settling.cpp
    src/sim/Shape.cpp
    src/sim/Sleep.cpp
    src/sim/Solver.cpp
    src/sim/SpatialHash.cpp
    src/sim/Support.cpp
    src/sim/Transform.cpp
    src/sim/World.cpp
    src/physics/BoxBackend.cpp
    src/physics/MujocoBackend.cpp
    src/physics/MujocoInfo.cpp
    src/physics/MujocoModel.cpp
    src/physics/PhysicsBackend.cpp
)

# PUBLIC: rubblesim_core needs these to build, and so does anything that links to
# it, because its headers include them (Transform.h includes GLM).
target_include_directories(rubblesim_core
    PUBLIC
        include
)

target_link_libraries(rubblesim_core
    PUBLIC
        glm::glm
        # PUBLIC since P9.11: the export checker's header takes JSON values.
        nlohmann_json::nlohmann_json
    PRIVATE
        stb
        # PRIVATE as well: MuJoCo stays behind our own headers (decision D38).
        mujoco::mujoco
)

# Pass the version from project() into the code as a string literal, and
# where the project's object catalogue is (P7.4).
target_compile_definitions(rubblesim_core
    PRIVATE
        "RUBBLESIM_DEFAULT_CATALOGUE=\"${CMAKE_SOURCE_DIR}/configs/objects.json\""
        "RUBBLESIM_VERSION=\"${PROJECT_VERSION}\""
)

# rubblesim: the app (window, input, rendering). It gets the include folder and
# GLM through rubblesim_core.
add_executable(rubblesim
    src/main.cpp
    src/app/Application.cpp
    src/app/ControlPanel.cpp
    src/app/DemoScene.cpp
    src/app/Input.cpp
    src/app/KeyboardInput.cpp
    src/rendering/DebugLineBuffer.cpp
    src/rendering/Mesh.cpp
    src/rendering/Renderer.cpp
    src/rendering/Screenshot.cpp
    src/rendering/Shader.cpp
    src/rendering/OffscreenTarget.cpp
    src/rendering/Texture.cpp
)

# Where the app loads GLSL shader files from: the absolute path of shaders/ in
# the source tree, so the app runs from any working directory.
target_compile_definitions(rubblesim
    PRIVATE
        "RUBBLESIM_SHADER_DIR=\"${CMAKE_SOURCE_DIR}/shaders\""
        "RUBBLESIM_ASSET_DIR=\"${CMAKE_SOURCE_DIR}/assets\""
)

# target_include_directories porvides lcoation contain ing you header files
# target_include_libraries connects compiled libraries to your executable

target_include_directories(rubblesim
    PRIVATE
        include
)

# GLFW comes through imgui (PUBLIC there). Listing it here too would put it on
# the link line twice, which macOS's linker warns about.
target_link_libraries(rubblesim
    PRIVATE
        rubblesim_core
        glad_gl_core_33
        imgui
)

# Warn about suspicious code in our own targets only. MSVC (Microsoft's compiler)
# is skipped because it spells these flags differently.
if(NOT MSVC)
    target_compile_options(rubblesim_core PRIVATE -Wall -Wextra)
    target_compile_options(rubblesim PRIVATE -Wall -Wextra)
endif()

# Tests. enable_testing() must be in this top-level file so that running ctest
# in build/ finds them. The test targets are defined in tests/CMakeLists.txt.
enable_testing()
add_subdirectory(tests)
