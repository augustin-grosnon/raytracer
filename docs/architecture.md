# Architecture

`include/raytracer/` holds the headers and `src/` the sources, with the same folders in both.

| Folder | Content |
| --- | --- |
| `Math` | Vectors, transforms, bounds and random sampling |
| `Image` | Images, tone mapping, reading and writing files |
| `Scene` | What a scene contains, `Scene/Loading` to read it from a file and `SceneWriter` to save edits |
| `Accel` | Bounding volume hierarchy, built once and shaped for each device |
| `Cpu` | Path tracer for the CPU, with one traversal per instruction set |
| `Gpu` | Path tracer for the GPU, written in OpenCL C in `src/Gpu/Kernel/` |
| `Render` | Devices, progressive renderer, denoiser and reuse of previous frames |
| `Viewer` | Window, its pages and the view of light paths |
| `App` | Command line |

`walkthrough/` holds the program and the script that produce the data of the website in `docs/`.

## From a file to an image

1. `loadScene` reads the file into a `Scene`, which holds only data. `Geometry` keeps the primitives as the file describes them, and `arrangeObjects` places the objects that are not removed.
2. `PreparedScene` lists the lights and measures their power. Each point then prefers those that are close and face it. A `LightTree` finds them quickly when there are many.
3. `createDevice` picks a `Device`, which traces paths and adds them to a `Film`.
4. `Renderer` asks the device for more samples until the image is done. It skips the tiles whose noise is already below the threshold.
5. `denoise` and `Display` turn the film into the final image.

The command line and the window both use this sequence.

## The window

`Viewer` draws the window and sends the input to the parts below.

- `Workspace` holds the open scene and its edits. Pages change the scene through it.
- `EditHistory` keeps the states to undo. A state holds materials, objects and settings, and never the triangles, which come back from `Geometry`.
- `Handles` places the arrows around the selected object and turns a drag into a `Placement`.
- `LiveRenderer` renders on two threads of its own. One prepares scenes and devices, the other renders. The window only takes the last frame, so it never waits.
- While the camera or the scene changes, each frame has one sample per pixel. `History` adds what earlier frames saw at the same place, then the denoiser smooths the result. The size of the frames follows the speed of the device.
- `Explorer` answers questions about the scene, such as which material is under the mouse.
- `KeyMap` links each action to a key, and `Keyboard` finds where that key is on the current layout.
- `PathView` draws paths. They come from the same `PathTracer` as the image, which reports each bounce to an observer.

To add a page, write its `draw` function in `Viewer/Pages/`, declare it in `Pages.hpp` and add its icon in `Viewer.cpp`.

## Devices

`CpuDevice` and `GpuDevice` implement the same algorithm and must give the same image. `tests/RenderTest.cpp` compares them.

The GPU program is compiled with only the features that the scene uses, and kept for the next scenes that use the same ones. `GpuScene::buildOptions` decides which ones. Scene structures are copied to the GPU as they are, so a structure that changes in C++ must change in `Kernel/Types.cl` too. A different size stops the compilation.

Lamps seen through glass or in a mirror are too hard to find from the camera, so devices also trace paths from the lamps. `CausticFilm` receives what the camera sees directly. `LightGrid` keeps the light that reaches surfaces and fog in small cells, and camera paths read it after they cross glass or water.

When no device is requested, `FallbackDevice` replays the render on the CPU if the GPU stops responding.

## Add a shape

1. Add it to `ShapeKind` in `Scene/Shape.hpp`, and give its bounds in `Shape.cpp`.
2. Add its intersection, normal and inside test in `Scene/ShapeIntersection.cpp`, or in a file of its own like `Scene/Fractal.cpp`. A shape is defined at unit size around the origin, and transforms place it.
3. Do the same in `Gpu/Kernel/`, and add it in `Gpu/Kernel/Types.cl`, in the same order in the `enum`.
4. Read its settings in `ObjectReader::read`.
5. Add it to the cases of `tests/ShapeTest.cpp` and `tests/BvhTest.cpp`.

## Add a material

1. Add it to `MaterialKind` in `Scene/Material.hpp`.
2. Describe how it reflects light in `Cpu/Bsdf.cpp`. `sample` picks a direction, and `evaluate` gives the color and the density of any direction.
3. Do the same in `Gpu/Kernel/Bsdf.cl`, and add it in `Gpu/Kernel/Types.cl`, in the same order in the `enum`.
4. Add its name in `MaterialReader::readMaterial`.
5. Add it to the cases of `tests/BsdfTest.cpp`, which checks that `sample` and `evaluate` agree and that no light is created.
