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
- **Window**: move the camera while the image refines, edit the scene file and see it reload
- **Shapes**: spheres, boxes, quads, triangles, cylinders, cones, tori and OBJ meshes
- **Materials**: diffuse, metal, glass, plastic, lights, fog and smoke
- **Textures**: images, normal maps, checkers, noise and marble
- **Lighting**: any object can be a light, and HDR images can light the scene
- **Output**: PNG, JPEG and HDR

## Build and run

Needs CMake 3.28, Ninja and libconfig++. Built with GCC 16 and Clang 22. The window needs GLFW and GLEW, the GPU needs the OpenCL headers and loader.

```sh
scripts/run.sh scenes --view
scripts/run.sh scenes/gallery/cornell-box.cfg
```

The first command opens a window on the scenes of the folder. The left and right arrows go from one to the next, and a scene reloads when you save its file. The second command writes `cornell-box.png` in the current folder.

`scripts/run.sh --help` lists the options and the window controls.

To build without the window or the GPU, set `RAYTRACER_BUILD_VIEWER` or `RAYTRACER_BUILD_GPU` to `OFF`.

```sh
cmake --preset release -DRAYTRACER_BUILD_VIEWER=OFF
cmake --build --preset release
```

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

`bonus/denoiser` is the denoiser of the first version, based on OpenCV's EDSR model. Download `EDSR_x4.pb` from [Saafke/EDSR_Tensorflow](https://github.com/Saafke/EDSR_Tensorflow/tree/master/models) into `bonus/denoiser/models/` to run it.

## Assets

The OBJ models in `assets/meshes/valve` and `assets/meshes/outerwilds` come from Valve's games and from Outer Wilds. They belong to their owners and are only used as test meshes.

The skies in `assets/environments` are [Studio Small 09](https://polyhaven.com/a/studio_small_09) and [Kloofendal 48d Partly Cloudy](https://polyhaven.com/a/kloofendal_48d_partly_cloudy_puresky) from Poly Haven, in the public domain.

## Credits

The first version followed the [Ray Tracing in One Weekend](https://raytracing.github.io/) series by Peter Shirley, Trevor David Black and Steve Hollasch: [In One Weekend](https://raytracing.github.io/books/RayTracingInOneWeekend.html), [The Next Week](https://raytracing.github.io/books/RayTracingTheNextWeek.html) and [The Rest of Your Life](https://raytracing.github.io/books/RayTracingTheRestOfYourLife.html).

## Authors

Augustin Grosnon, Leaf Guittré, Noé Tritsch and Fady Assem. MIT license.
