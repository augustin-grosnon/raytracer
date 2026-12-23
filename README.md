# Raytracer

A path tracer in C++23 that renders scenes described in text files, on the CPU or the GPU. It started in 2024 as a second-year Epitech project by a team of 4 and has since been rewritten.

<p>
  <img src="docs/renders/2024/phong.jpg" width="32%" alt="Nine glass spheres in a Cornell box">
  <img src="docs/renders/2024/image-texture.jpg" width="32%" alt="Two spheres with an Earth texture">
  <img src="docs/renders/2024/refraction.jpg" width="32%" alt="Two glass spheres refracting the walls">
</p>
<p>
  <img src="docs/renders/2024/perlin-waves.jpg" width="32%" alt="A sphere with a Perlin wave texture">
  <img src="docs/renders/2024/normal-map.jpg" width="32%" alt="A brick room with a normal map">
  <img src="docs/renders/2024/triangles.jpg" width="32%" alt="Two triangles in a Cornell box">
</p>

Rendered by the team in 2024 with the first version. The [website](https://augustin-grosnon.github.io/raytracer/) explains how an image is made with real light paths, shows every scene and compares these renders with today's.

## Features

- **Rendering**: path tracing with light sampling, adaptive sampling and a denoiser
- **Devices**: every CPU core with AVX2 or AVX-512 when available, or any OpenCL 1.2 GPU
- **Window**: browse the scenes, move the camera in real time, edit the objects, the light and the lens, then save the scene or the image
- **Light paths**: follow in 3D how a pixel gets its color, one bounce at a time
- **Shapes**: spheres, boxes, quads, triangles, cylinders, cones, tori, Menger sponges, Sierpinski pyramids, tanglecubes, Moebius strips and water with waves
- **Meshes**: OBJ and glTF files
- **Materials**: diffuse, plain and brushed metals, glass, water and other liquids, wax, plastic, velvet, paper, colored films, fog and smoke
- **Textures**: images, normal maps, checkers, noise and marble
- **Lighting**: any object can be a light, and HDR images or a sky with a sun can light the scene
- **Output**: PNG, JPEG and HDR

## Speed

Time to render the same scene to the same noise as the 2024 version, at 400x400 pixels:

| Scene | 2024 | CPU | GPU | CPU gain | GPU gain |
| --- | --- | --- | --- | --- | --- |
| Refraction | 3.28 s | 0.16 s | 0.05 s | 20x | 61x |
| Directional lights | 2.92 s | 0.20 s | 0.04 s | 15x | 71x |
| Perlin noise | 2.99 s | 0.23 s | 0.05 s | 13x | 60x |
| Checker | 2.30 s | 0.27 s | 0.07 s | 9x | 32x |
| Image texture | 1.91 s | 0.22 s | 0.09 s | 9x | 23x |
| Mask | 5.29 s | 0.73 s | 0.21 s | 7x | 25x |

Most of the gain on the CPU comes from needing fewer paths, because each one finds the lamps sooner. Refraction gains the most there, because light focused by glass is traced from the lamps.

Paths traced per second, at 512x512 pixels:

| Scene | CPU | GPU |
| --- | --- | --- |
| `environment/image` | 6.1 million | 32 million |
| `gallery/cornell-box` | 3.8 million | 13 million |
| `gallery/teapots` | 3.6 million | 10 million |
| `gallery/fractal` | 2.8 million | 9.4 million |
| `gallery/evening` | 3.0 million | 6.4 million |

Scenes with glass or mirrors also trace light from the lamps, which these figures do not count.

Measured in December 2026 on a laptop with an Intel Core i5-1135G7 and its Iris Xe GPU. Times leave out loading the scene and compiling the GPU program. `scripts/benchmark.sh` measures the paths per second on your machine.

## Build and run

Needs CMake 3.28, Ninja and libconfig++. Built with GCC 16 and Clang 22. The window needs GLFW and OpenGL 3.3, and its first build downloads Dear ImGui. The GPU needs the OpenCL headers and loader.

```sh
scripts/run.sh scenes
scripts/run.sh scenes/gallery/cornell-box.cfg
```

The first command opens a window on the scenes of the folder. The second one writes `cornell-box.png` in the current folder.

`scripts/run.sh --help` lists the options and the window controls.

To build without the window or the GPU, set `RAYTRACER_BUILD_VIEWER` or `RAYTRACER_BUILD_GPU` to `OFF`.

```sh
cmake --preset release -DRAYTRACER_BUILD_VIEWER=OFF
cmake --build --preset release
```

## Window

<p>
  <img src="docs/renders/window/objects.jpg" width="49%" alt="A selected teapot, with sliders to move it and change its material">
  <img src="docs/renders/window/paths.jpg" width="49%" alt="A path of light that leaves the camera, bounces three times in a Cornell box and looks at the lamp">
</p>

The icons on the left open its pages, and so do the keys 1 to 7.

| Page | What it does |
| --- | --- |
| Scenes | Opens a scene. A scene file dropped on the window opens too, and an OBJ or glTF file is added to the scene |
| Camera | Field of view, blur, focus and speed |
| Light | Color, sky or photo around the scene, and the lamps. Click a lamp in the image to find and move it |
| Objects | Adds objects. Moves, turns, resizes, duplicates or deletes the one you click, and changes its material |
| Render | Quality, colors and device. Saves the image, or the edited scene in a new file |
| Paths of light | Shows the camera inside the scene, the paths that light follows and the boxes that a ray opens to find what it hits |
| Controls | Every key. Click one, then press the key you want |

You move with the keys at the place of W A S D, whatever the layout of the keyboard, and Shift makes it 4 times faster. Your keys are kept in `~/.config/raytracer/keys`.

Ctrl+Z undoes an edit and Ctrl+Shift+Z brings it back. Moving the camera is not an edit.

While something moves, the window shows small images that reuse the previous ones. The full image starts once you stop. A scene also reloads when its file changes.

## Scenes

```cfg
image = { width = 800; height = 800; samples = 200; };

camera = {
    position = [0.0, 2.5, 9.0];
    target = [0.0, 1.0, 0.0];
};

environment = { color = [0.05, 0.07, 0.1]; };

materials = {
    floor = { type = "diffuse"; color = [0.5, 0.5, 0.5]; };
    lamp = { type = "light"; intensity = 12.0; };
};

objects = (
    { type = "sphere"; center = [-1.2, 1.0, 0.0]; radius = 1.0; material = { type = "glass"; }; },
    {
        type = "sphere";
        center = [1.2, 1.0, 0.0];
        radius = 1.0;
        material = { type = "plastic"; roughness = 0.2; color = [0.8, 0.1, 0.1]; };
    },
    { type = "quad"; corner = [-9.0, 0.0, 9.0]; u = [18.0, 0.0, 0.0]; v = [0.0, 0.0, -18.0]; material = "floor"; },
    { type = "sphere"; center = [-2.0, 5.0, 2.0]; radius = 0.7; material = "lamp"; }
);
```

The [scene reference](docs/scenes.md) lists every setting. `scenes/` has a small scene for each, sorted by subject, with a comment that says what to look at and what to change.

`scenes/2024` holds the scenes of the first version, converted to the current format.

## Development

- `scripts/test.sh` runs the tests with the address and undefined behavior sanitizers
- `scripts/lint.sh` runs clang-tidy and cppcheck
- `scripts/format.sh` formats the code
- `scripts/check.sh` runs all three
- `scripts/benchmark.sh` compares the speed of the CPU and the GPU
- `python3 walkthrough/generate.py` rebuilds the renders and the data of the website

The [architecture guide](docs/architecture.md) explains how the code is organized and how to add a shape or a material.

## Assets

The OBJ models in `assets/meshes/valve` and `assets/meshes/outerwilds` come from Valve's games and from Outer Wilds. They belong to their owners and are only used as test meshes.

The skies in `assets/environments` are [Studio Small 09](https://polyhaven.com/a/studio_small_09) and [Kloofendal 48d Partly Cloudy](https://polyhaven.com/a/kloofendal_48d_partly_cloudy_puresky) from Poly Haven, in the public domain.

The [Inter](https://rsms.me/inter/) font in `assets/fonts` is under the SIL Open Font License.

## Credits

The window uses [Dear ImGui](https://github.com/ocornut/imgui). glTF files are read with [cgltf](https://github.com/jkuhlmann/cgltf).

The first version followed the [Ray Tracing in One Weekend](https://raytracing.github.io/) series by Peter Shirley, Trevor David Black and Steve Hollasch: [In One Weekend](https://raytracing.github.io/books/RayTracingInOneWeekend.html), [The Next Week](https://raytracing.github.io/books/RayTracingTheNextWeek.html) and [The Rest of Your Life](https://raytracing.github.io/books/RayTracingTheRestOfYourLife.html).

## Authors

Augustin Grosnon, Leaf Guittré, Noé Tritsch and Fady Assem. MIT license.
