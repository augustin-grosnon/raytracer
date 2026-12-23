cmake_minimum_required(VERSION 3.28)

project(
    raytracer
    VERSION 2.0.0
    LANGUAGES CXX
)

option(RAYTRACER_BUILD_GPU "Build the OpenCL device" ON)
option(RAYTRACER_BUILD_VIEWER "Build the interactive window" ON)
option(RAYTRACER_BUILD_TESTS "Build the tests" OFF)
option(RAYTRACER_BUILD_BENCHMARK "Build the benchmark" OFF)
option(RAYTRACER_BUILD_WALKTHROUGH "Build the program that makes the data of the website" OFF)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

if (MSVC)
    message(FATAL_ERROR "Use GCC or Clang, the traversal kernels need GNU vector extensions")
endif()

add_compile_options(
    -Wall
    -Wextra
    -Wpedantic
    -Wconversion
    -Wshadow
    -Wno-missing-field-initializers
    -fno-math-errno
    -fno-trapping-math
    $<$<CXX_COMPILER_ID:GNU>:-Wno-psabi>
)

if (CMAKE_BUILD_TYPE STREQUAL "Release")
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
endif()

include(FetchContent)

FetchContent_Declare(
    stb
    URL https://github.com/nothings/stb/archive/21866938dc8288aec83f31bb02e655a0d3847cd7.zip
    URL_HASH SHA256=29989d2654989c2212bbecfe689c36f54a77b383d02fdf647c90ea6c1ebca396
)
FetchContent_Declare(
    cgltf
    URL https://github.com/jkuhlmann/cgltf/archive/refs/tags/v1.15.tar.gz
    URL_HASH SHA256=84e352092e5cd6aab7f66de62ddb66beb5e6f18d412ca9d12950d7a55bfef25a
)
FetchContent_MakeAvailable(stb cgltf)

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(libconfig REQUIRED IMPORTED_TARGET libconfig++)

add_library(
    raytracer_stb
    STATIC
    src/Image/Stb.cpp
)
target_include_directories(raytracer_stb SYSTEM PUBLIC ${stb_SOURCE_DIR})
target_compile_options(raytracer_stb PRIVATE -w)
set_target_properties(raytracer_stb PROPERTIES CXX_CLANG_TIDY "")

add_library(
    raytracer_cgltf
    STATIC
    src/Scene/Cgltf.cpp
)
target_include_directories(raytracer_cgltf SYSTEM PUBLIC ${cgltf_SOURCE_DIR})
target_compile_options(raytracer_cgltf PRIVATE -w)
set_target_properties(raytracer_cgltf PROPERTIES CXX_CLANG_TIDY "")

add_library(
    raytracer_core
    STATIC
    src/Accel/BinaryBvh.cpp
    src/Cpu/Bsdf.cpp
    src/Cpu/CausticTracing.cpp
    src/Cpu/CpuDevice.cpp
    src/Cpu/LightChoice.cpp
    src/Cpu/LightSampling.cpp
    src/Cpu/PathTracer.cpp
    src/Cpu/Surface.cpp
    src/Cpu/Textures.cpp
    src/Cpu/Traversal.cpp
    src/Cpu/TraversalBaseline.cpp
    src/Image/Display.cpp
    src/Image/ImageFile.cpp
    src/Math/AliasTable.cpp
    src/Math/Transform.cpp
    src/Render/CameraRays.cpp
    src/Render/CausticFilm.cpp
    src/Render/Denoiser.cpp
    src/Render/DeviceFactory.cpp
    src/Render/FallbackDevice.cpp
    src/Render/Film.cpp
    src/Render/History.cpp
    src/Render/LightGrid.cpp
    src/Render/Renderer.cpp
    src/Scene/CausticTarget.cpp
    src/Scene/Facet.cpp
    src/Scene/Fractal.cpp
    src/Scene/Gltf.cpp
    src/Scene/LightTree.cpp
    src/Scene/Loading/FileResolver.cpp
    src/Scene/Loading/MaterialReader.cpp
    src/Scene/Loading/ObjectReader.cpp
    src/Scene/Loading/SettingReader.cpp
    src/Scene/Material.cpp
    src/Scene/Mesh.cpp
    src/Scene/Noise.cpp
    src/Scene/PreparedScene.cpp
    src/Scene/SceneLoader.cpp
    src/Scene/SceneObject.cpp
    src/Scene/SceneWriter.cpp
    src/Scene/PolynomialShape.cpp
    src/Scene/Shape.cpp
    src/Scene/ShapeIntersection.cpp
    src/Scene/Sky.cpp
    src/Scene/Waves.cpp
)
target_include_directories(raytracer_core PUBLIC include)
target_link_libraries(
    raytracer_core
    PRIVATE
        PkgConfig::libconfig
        raytracer_cgltf
        raytracer_stb
    PUBLIC
        Threads::Threads
)

if (CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    target_sources(
        raytracer_core
        PRIVATE
            src/Cpu/TraversalAvx2.cpp
            src/Cpu/TraversalAvx512.cpp
    )
    set_source_files_properties(
        src/Cpu/TraversalAvx2.cpp
        PROPERTIES COMPILE_OPTIONS "-mavx2;-mfma"
    )
    set_source_files_properties(
        src/Cpu/TraversalAvx512.cpp
        PROPERTIES COMPILE_OPTIONS "-mavx2;-mfma;-mavx512f;-mavx512vl;-mavx512dq"
    )
endif()

if (RAYTRACER_BUILD_GPU)
    find_package(OpenCL REQUIRED)

    set(PATH_TRACER_PARTS 0)
    set(PATH_TRACER_LITERALS "")

    # The order matters, a file only sees the files before it.
    foreach (
        name
        Types
        Math
        Sampler
        Fractals
        Polynomials
        Shapes
        Traversal
        Textures
        Surface
        Bsdf
        Lights
        Media
        LightGrid
        Path
        Caustics
    )
        set(path src/Gpu/Kernel/${name}.cl)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${path})
        file(READ ${path} source)
        string(LENGTH "${source}" length)

        foreach (offset RANGE 0 ${length} 8000)
            string(SUBSTRING "${source}" ${offset} 8000 part)
            string(APPEND PATH_TRACER_LITERALS "    R\"source(${part})source\",\n")
            math(EXPR PATH_TRACER_PARTS "${PATH_TRACER_PARTS} + 1")
        endforeach()
    endforeach()

    configure_file(
        include/raytracer/Gpu/PathTracerSource.hpp.in
        generated/raytracer/Gpu/PathTracerSource.hpp
        @ONLY
    )

    target_sources(raytracer_core PRIVATE src/Gpu/GpuDevice.cpp src/Gpu/GpuScene.cpp)
    target_include_directories(raytracer_core PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
    target_compile_definitions(
        raytracer_core
        PUBLIC
            RAYTRACER_HAS_OPENCL
        PRIVATE
            CL_HPP_ENABLE_EXCEPTIONS
            CL_TARGET_OPENCL_VERSION=120
            CL_HPP_TARGET_OPENCL_VERSION=120
            CL_HPP_MINIMUM_OPENCL_VERSION=120
    )
    target_link_libraries(raytracer_core PRIVATE OpenCL::OpenCL)
endif()

add_executable(
    raytracer
    src/App/Options.cpp
    src/App/SceneList.cpp
    src/App/main.cpp
)
target_link_libraries(raytracer PRIVATE raytracer_core)

if (RAYTRACER_BUILD_VIEWER)
    find_package(glfw3 REQUIRED)
    find_package(OpenGL REQUIRED)

    FetchContent_Declare(
        imgui
        URL https://github.com/ocornut/imgui/archive/refs/tags/v1.92.5.tar.gz
        URL_HASH SHA256=0eb50fe9aeba1a51f96b5843c7f630a32ed2e9362d693c61b87e4fa870cf826d
    )
    FetchContent_MakeAvailable(imgui)

    add_library(
        raytracer_imgui
        STATIC
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        src/Viewer/Fonts.cpp
    )
    target_include_directories(raytracer_imgui SYSTEM PUBLIC ${imgui_SOURCE_DIR})
    target_include_directories(raytracer_imgui PRIVATE include)
    target_compile_definitions(raytracer_imgui PUBLIC IMGUI_DEFINE_MATH_OPERATORS)
    target_compile_options(raytracer_imgui PRIVATE -w --embed-dir=${PROJECT_SOURCE_DIR}/assets/fonts)
    target_link_libraries(raytracer_imgui PRIVATE glfw OpenGL::GL)
    set_target_properties(raytracer_imgui PROPERTIES CXX_CLANG_TIDY "")

    target_sources(
        raytracer
        PRIVATE
            src/Viewer/BoxTree.cpp
            src/Viewer/Explorer.cpp
            src/Viewer/FlyCamera.cpp
            src/Viewer/Handles.cpp
            src/Viewer/Keyboard.cpp
            src/Viewer/KeyMap.cpp
            src/Viewer/LiveRenderer.cpp
            src/Viewer/Pages/CameraPage.cpp
            src/Viewer/Pages/ControlsPage.cpp
            src/Viewer/Pages/LightPage.cpp
            src/Viewer/Pages/ObjectsPage.cpp
            src/Viewer/Pages/PathsPage.cpp
            src/Viewer/Pages/RenderPage.cpp
            src/Viewer/Pages/ScenesPage.cpp
            src/Viewer/PathDrawing.cpp
            src/Viewer/PathStory.cpp
            src/Viewer/PathView.cpp
            src/Viewer/Theme.cpp
            src/Viewer/Thumbnails.cpp
            src/Viewer/Viewer.cpp
            src/Viewer/Widgets.cpp
            src/Viewer/Window.cpp
            src/Viewer/Workspace.cpp
    )
    target_compile_definitions(raytracer PRIVATE RAYTRACER_HAS_VIEWER)
    target_link_libraries(
        raytracer
        PRIVATE
            OpenGL::GL
            glfw
            raytracer_imgui
    )
endif()

if (RAYTRACER_BUILD_BENCHMARK)
    add_subdirectory(benchmarks)
endif()

if (RAYTRACER_BUILD_WALKTHROUGH)
    add_subdirectory(walkthrough)
endif()

if (RAYTRACER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
