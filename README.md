# Raytracer

A path tracer in C++20 that renders scenes described in libconfig files. Second-year Epitech project, built by a team of 4 over 4 weeks in 2024.

<p>
  <img src="docs/renders/phong.jpg" width="32%" alt="Nine glass spheres in a Cornell box">
  <img src="docs/renders/image-texture.jpg" width="32%" alt="Two spheres with an Earth texture">
  <img src="docs/renders/refraction.jpg" width="32%" alt="Two glass spheres refracting the walls">
</p>
<p>
  <img src="docs/renders/perlin-waves.jpg" width="32%" alt="A sphere with a Perlin wave texture">
  <img src="docs/renders/normal-map.jpg" width="32%" alt="A brick room with a normal map">
  <img src="docs/renders/triangles.jpg" width="32%" alt="Two triangles in a Cornell box">
</p>

Rendered by the team in 2024 from the scenes in `scenes/`. The [walkthrough page](https://augustin-grosnon.github.io/raytracer/) shows every render and follows real light paths through a scene.

## Features

- Path tracing with importance sampling toward lights (cosine, light and mixture PDFs)
- Materials: Lambertian, metal, dielectric (refraction), isotropic volumes, diffuse lights
- Primitives: sphere, plane, box, triangle, limited and unlimited cylinders and cones, torus, OBJ meshes
- Transformations by matrix: translation, rotation on X, Y and Z, scale, shear
- Textures: checker, Perlin noise, image files and normal maps
- Phong reflection, ambient occlusion and drop shadows
- Bounding volume hierarchy, with objects grouped in clusters before it is built
- Adaptive supersampling that spends more samples on noisy pixels
- One render thread per core
- Scenes that include other scene files
- Post-processing filters loaded at runtime as shared libraries (median and low-resolution filters)
- Live preview window with SFML, with a camera you can move

## Build and run

Needs g++, libconfig++ and SFML 2.

```sh
make
./raytracer scenes/could/light/phong/phong.cfg > phong.ppm
```

The image is written to standard output as PPM, unless the scene asks for the SFML preview.

`python3 docs/generate.py` rebuilds the light paths shown on the walkthrough page.

## Scene file

```cfg
image:
{
    aspectRatio = 1.0;
    imageWidth = 400;
    samplesPerPixel = 400;
    maxDepth = 50;
    adaptativeSupersampling = { activated = true; threshold = 10.0; };
}

camera:
{
    position = { x = 278.0; y = 278.0; z = -765.0; };
    observation_position = { x = 278.0; y = 278.0; z = 0.0; };
    fieldOfView = 40.0;
};

primitives:
{
    spheres = (
        { x = 190.0; y = 90.0; z = 190.0; r = 90.0; material = "Dielectric"; intensity = 1.5; }
    );
    quads = (
        { q = { x = 213.0; y = 554.0; z = 227.0; }; u = { x = 130.0; y = 0.0; z = 0.0; }; v = { x = 0.0; y = 0.0; z = 105.0; }; material = "DiffuseLight"; color = { r = 15.0; g = 15.0; b = 15.0; } }
    );
    lights = (
        { q = { x = 343.0; y = 554.0; z = 332.0; }; u = { x = -130.0; y = 0.0; z = 0.0; }; v = { x = 0.0; y = 0.0; z = -105.0; }; }
    );
}
```

More examples are in `scenes/`, grouped by the project's must, should and could requirements.

## Extending

- [Add a primitive](Doc/md/ADDING-HITTABLE.md)
- [Add a material](Doc/md/ADDING-MATERIAL.md)
- [Add a filter plugin](Doc/md/ADDING-PLUGIN.md)

`bonus/denoiser` upscales and smooths a render with OpenCV's EDSR model. Download `EDSR_x4.pb` from [Saafke/EDSR_Tensorflow](https://github.com/Saafke/EDSR_Tensorflow/tree/master/models) into `bonus/denoiser/models/` first.

## Assets

The OBJ models in `Assets/OBJs/valve` and `Assets/OBJs/outerwilds` come from Valve's games and from Outer Wilds. They belong to their owners and are only used as test meshes.

## Credits

The core follows the [Ray Tracing in One Weekend](https://raytracing.github.io/) series by Peter Shirley, Trevor David Black and Steve Hollasch: [In One Weekend](https://raytracing.github.io/books/RayTracingInOneWeekend.html), [The Next Week](https://raytracing.github.io/books/RayTracingTheNextWeek.html) and [The Rest of Your Life](https://raytracing.github.io/books/RayTracingTheRestOfYourLife.html).

## Authors

Augustin Grosnon, Florent Guittre, Noe Tritsch and Fady Assem. MIT license.
