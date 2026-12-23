include(GoogleTest)

find_package(GTest CONFIG QUIET)

if (NOT GTest_FOUND)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
    )
    FetchContent_MakeAvailable(googletest)
endif()

add_executable(
    raytracer_tests
    ${PROJECT_SOURCE_DIR}/src/App/SceneList.cpp
    ${PROJECT_SOURCE_DIR}/src/Viewer/BoxTree.cpp
    ${PROJECT_SOURCE_DIR}/src/Viewer/Explorer.cpp
    ${PROJECT_SOURCE_DIR}/src/Viewer/FlyCamera.cpp
    ${PROJECT_SOURCE_DIR}/src/Viewer/Handles.cpp
    ${PROJECT_SOURCE_DIR}/src/Viewer/KeyMap.cpp
    ${PROJECT_SOURCE_DIR}/src/Viewer/LiveRenderer.cpp
    ${PROJECT_SOURCE_DIR}/src/Viewer/PathStory.cpp
    BoxTreeTest.cpp
    BsdfTest.cpp
    BvhTest.cpp
    CausticTest.cpp
    DenoiserTest.cpp
    EditHistoryTest.cpp
    ExplorerTest.cpp
    FallbackDeviceTest.cpp
    FlyCameraTest.cpp
    GltfTest.cpp
    HandlesTest.cpp
    HistoryTest.cpp
    ImageTest.cpp
    KeyMapTest.cpp
    LightTreeTest.cpp
    LiquidTest.cpp
    LiveRendererTest.cpp
    MathTest.cpp
    MeshTest.cpp
    RenderTest.cpp
    SceneListTest.cpp
    SceneLoaderTest.cpp
    ShapeTest.cpp
    SkyTest.cpp
    Support.cpp
)
target_include_directories(raytracer_tests PRIVATE include)
target_compile_definitions(
    raytracer_tests
    PRIVATE
        PROJECT_DIRECTORY="${PROJECT_SOURCE_DIR}"
)
target_link_libraries(
    raytracer_tests
    PRIVATE
        raytracer_core
        GTest::gtest_main
)
gtest_discover_tests(
    raytracer_tests
    NO_PRETTY_VALUES
    DISCOVERY_MODE PRE_TEST
    PROPERTIES
        ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/leaks.supp"
)
