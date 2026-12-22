# Architecture

`include/raytracer/` holds the headers and `src/` the sources, with the same folders in both.

| Folder | Content |
| --- | --- |
| `Math` | Vectors, transforms, bounds and random sampling |
| `Image` | Images, tone mapping, reading and writing files |
| `Scene` | What a scene contains, and `Scene/Loading` to read it from a file |
| `Accel` | Bounding volume hierarchy, built once and shaped for each device |
| `Cpu` | Path tracer for the CPU, with one traversal per instruction set |
| `Gpu` | Path tracer for the GPU, written in OpenCL C in `src/Gpu/Kernel/` |
| `Render` | Devices, progressive renderer and denoiser |
| `Viewer` | Window and fly camera |
| `App` | Command line |

`walkthrough/` holds the program and the script that produce the data of the website in `docs/`.

## From a file to an image

1. `loadScene` reads the file into a `Scene`, which holds only data.
2. `PreparedScene` lists the lights and measures their power. With 16 lights or fewer, each point then prefers those that are close and face it.
3. `createDevice` picks a `Device`, which traces paths and adds them to a `Film`.
4. `Renderer` asks the device for more samples until the image is done. It skips the tiles whose noise is already below the threshold.
5. `denoise` and `Display` turn the film into the final image.

The command line and the window both use this sequence.

## Devices

`CpuDevice` and `GpuDevice` implement the same algorithm and must give the same image. `tests/RenderTest.cpp` compares them.

The GPU program is compiled for each scene, with only the features that the scene uses. `GpuScene::buildOptions` decides which ones. Scene structures are copied to the GPU as they are, so a structure that changes in C++ must change in `Kernel/Types.cl` too. A different size stops the compilation.

When no device is requested, `FallbackDevice` replays the render on the CPU if the GPU stops responding.

## Add a shape

1. Add it to `ShapeKind` in `Scene/Shape.hpp`, and give its bounds in `Shape.cpp`.
2. Add its intersection, normal and inside test in `Scene/ShapeIntersection.cpp`. A shape is defined at unit size around the origin, and transforms place it.
3. Do the same in `Gpu/Kernel/Shapes.cl`, and add it in `Gpu/Kernel/Types.cl`, in the same order in the `enum`.
4. Read its settings in `ObjectReader::read`.
5. Add it to the cases of `tests/ShapeTest.cpp` and `tests/BvhTest.cpp`.

## Add a material

1. Add it to `MaterialKind` in `Scene/Material.hpp`.
2. Describe how it reflects light in `Cpu/Bsdf.cpp`. `sample` picks a direction, and `evaluate` gives the color and the density of any direction.
3. Do the same in `Gpu/Kernel/Bsdf.cl`, and add it in `Gpu/Kernel/Types.cl`, in the same order in the `enum`.
4. Add its name in `MaterialReader::readMaterial`.
5. Add it to the cases of `tests/BsdfTest.cpp`, which checks that `sample` and `evaluate` agree and that no light is created.
