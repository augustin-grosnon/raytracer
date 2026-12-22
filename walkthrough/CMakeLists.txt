add_executable(
    raytracer_walkthrough
    src/Boxes.cpp
    src/Figures.cpp
    src/Paths.cpp
    src/main.cpp
)
target_include_directories(raytracer_walkthrough PRIVATE include)
target_link_libraries(raytracer_walkthrough PRIVATE raytracer_core)
