# Changelog

## Unreleased

### Breaking

- **Scenes**: files use a new format, described in the [scene reference](docs/scenes.md). `scenes/2024` holds the old scenes, converted.
- **Command line**: the image goes to a file instead of the standard output, and the options are new. `raytracer --help` lists them.
- **Build**: uses CMake instead of a Makefile. SFML is no longer needed.

### Added

- **Window**: opens a folder of scenes and edits objects, materials, lights, lens and quality. The result is saved as an image or a new scene file.
- **Objects**: can be added, duplicated and deleted in the window. Handles move, turn and resize the selected one.
- **Undo**: every edit can be undone and brought back.
- **Keys**: a page lists the controls and changes them. Moving uses the same places on every keyboard layout.
- **Paths of light**: a page follows light in 3D, one bounce at a time, and shows how boxes save a ray from checking every triangle.
- **GPU**: renders on any OpenCL 1.2 GPU, and falls back to the CPU when it stops responding.
- **Lighting**: HDR images, a sky with a sun, and bright patterns under glass and mirrors, also when seen through water or a mirror.
- **Materials**: water and other liquids, wax, plastic, velvet, paper, metals with their real color, brushed metal, colored films, dispersion, thin glass and rough glass.
- **Shapes**: Menger sponge, Sierpinski pyramid, tanglecube and Moebius strip, computed exactly instead of loaded from a 3D model. Water with waves.
- **Scenes**: a gallery of larger scenes, such as a golden pyramid on a lake, a sunlit temple, a pool and cut jewels.
- **Fog**: can absorb light and scatter it in a preferred direction.
- **Meshes**: smooth shading, and glTF files with their materials.
- **Camera**: lenses with straight sides, and a cut to look through walls.
- **Image**: denoiser, exposure, tone mapping, and PNG, JPEG and HDR output.
- **Website**: shows every scene and compares the 2024 renders with today's.

### Changed

- **Speed**: the same quality takes 7 to 20 times less time on the CPU and 23 to 71 times less on the GPU, in the scenes listed in the README.

### Removed

- **Filters**: the median and low-resolution filters, and the plugins that loaded them.
- **Upscaling**: the denoiser that used OpenCV.

### Fixed

- **Torus**: has its real shape. It was a sphere cut to a flat ring.

### Internal

- **Code**: rewritten in C++23, checked by clang-tidy and cppcheck.
- **Tests**: cover the renderer on both devices, with the address and undefined behavior sanitizers.
- **CI**: GitHub runs the format, lint and test scripts on pull requests and on `main`.
