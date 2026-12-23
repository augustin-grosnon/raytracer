# Scene reference

Scenes are [libconfig](https://hyperrealm.github.io/libconfig/libconfig_manual.html#Configuration-Files) files. Colors and positions are written `[x, y, z]`, and angles are in degrees. The Y axis points up. File paths are looked up in the folder of the scene file, then in each parent folder.

An unknown setting is an error that names the file and the line.

`scenes/` has an example of every setting in this page, in the folder of the same name. `scripts/run.sh scenes` opens a window to browse them.

## Sections

| Section | Content |
| --- | --- |
| `include` | List of scene files to load first |
| `image` | Size, sampling and colors of the image |
| `camera` | Point of view |
| `environment` | Light that comes from around the scene |
| `materials` | Materials that objects can share by name |
| `objects` | List of objects |
| `placements` | Objects to move, turn, resize or remove |

A file can override the `image`, `camera`, `environment` and `materials` of the files it includes. The included objects use the new materials, and the file adds its own objects to them. A material written inside an object is named after the type and the place of the object, so `sphere-3` replaces the material of the third object when it is a sphere.

`placements` uses the same names to change objects, included ones too. The window writes them when it saves a scene.

```cfg
placements = {
    sphere-3 = { move = [0.0, 1.0, 0.0]; turn = 45.0; size = 1.5; };
};
```

| Setting | Default | Meaning |
| --- | --- | --- |
| `move` | `[0, 0, 0]` | How far the object moves |
| `turn` | 0 | Angle around the vertical axis that goes through its center |
| `size` | 1 | Scale around its center |
| `removed` | false | Leaves the object out. The other objects keep their names |

## Image

| Setting | Default | Meaning |
| --- | --- | --- |
| `width`, `height` | 800 | Size in pixels |
| `samples` | 256 | Paths traced per pixel |
| `depth` | 50 | Most bounces in a path |
| `noiseThreshold` | 0 | Stops sampling an area once its noise is below this level, such as 0.05. 0 samples every pixel equally |
| `denoise` | false | Smooths the remaining noise |
| `exposure` | 0 | Brightness in stops. Each step up doubles it, each step down halves it |
| `toneMapping` | `"clip"` | `"clip"` cuts bright colors, `"aces"` compresses them like film |

## Camera

| Setting | Default | Meaning |
| --- | --- | --- |
| `position` | `[0, 0, 1]` | Where the camera is |
| `target` | `[0, 0, 0]` | What it looks at |
| `up` | `[0, 1, 0]` | Direction of the top of the image |
| `fieldOfView` | 40 | Vertical angle |
| `aperture` | 0 | Diameter of the lens. Larger values blur what is out of focus |
| `blades` | Round lens | Number of sides of the lens. Blurred lamps take its shape |
| `focusDistance` | Distance to the target | Distance that stays sharp |
| `cut` | 0 | Distance from the camera where the view starts, to look through a wall |

## Environment

| Setting | Meaning |
| --- | --- |
| `color` | Color of the light. Black when nothing is set |
| `image` | Path of an equirectangular HDR image, multiplied by `color` |
| `sky` | Sun and sky of the Earth, multiplied by `color` |
| `rotation` | Turns the image or the sky around the Y axis |

`sky` is a group. `sky = {};` is a clear morning.

| Setting | Default | Meaning |
| --- | --- | --- |
| `sunHeight` | 35 | Angle of the sun, from 0 at the horizon to 90 |
| `sunSize` | 0.53 | Angle that the sun covers, up to 20. A larger one softens the shadows |
| `haze` | 1 | Dust in the air. 0 is a deep blue sky, 5 a white one |

## Materials

A material is a group with a `type`. An object either contains one or names one from `materials`.

| Type | Result | Own settings |
| --- | --- | --- |
| `diffuse` | Matte surface | `roughness` |
| `metal` | Reflective surface | `roughness`, `brushed`, `strokes`, `film` |
| `gold`, `silver`, `copper`, `aluminium`, `iron` | Metal with its real color | Same as `metal` |
| `glass` | Refracts and reflects | `roughness`, `refractiveIndex`, `dispersion`, `thin`, `film` |
| `liquid` | Water, or another liquid with other settings | `distance`, `cloudiness`, `roughness`, `refractiveIndex`, `film` |
| `wax` | Liquid already set to look like a candle. Also for jade, soap or marble | Same as `liquid` |
| `plastic` | Matte surface under a glossy coat | `roughness`, `refractiveIndex` |
| `velvet` | Matte surface with brighter edges | `roughness` |
| `paper` | Thin sheet that lets light through, for lampshades and leaves | `through` |
| `light` | Emits light from its front side | `intensity` |

| Setting | Default | Meaning |
| --- | --- | --- |
| `roughness` | 0 | From 0 to 1. Blurs reflections, frosts glass and flattens the shading of a matte surface |
| `refractiveIndex` | 1.5, 1.33 for a liquid | How much light bends, 1 for air, 1.33 for water, 2.4 for diamond |
| `dispersion` | 0 | How much more blue bends than red, 0.044 for diamond. Splits white light into colors |
| `thin` | false | Glass that light crosses without bending, for windows and bubbles |
| `film` | None | Layer that colors reflections, `{ thickness = 400.0; refractiveIndex = 1.33; }`, with the thickness in nanometers |
| `distance` | 1 | How far light goes in a liquid before it takes the `color` of the liquid |
| `cloudiness` | 0 | How much a liquid scatters light. 0 is clear, 12 looks like milk in an object 2 units wide |
| `brushed` | 0 | From 0 to 1. Stretches the reflections of a rough metal, as if it had been brushed |
| `strokes` | `[0, 1, 0]` | Direction of the brush |
| `through` | 0.5 | Share of the light that crosses paper |
| `intensity` | 1 | Brightness of a light |

Every type also takes a `color` and a `normalMap`, the path of an image.

### Liquids

```cfg
materials = {
    water = { type = "liquid"; };
    wine = { type = "liquid"; refractiveIndex = 1.35; color = [0.45, 0.02, 0.06]; distance = 0.7; };
    milk = { type = "liquid"; refractiveIndex = 1.35; color = [0.97, 0.95, 0.88]; cloudiness = 12.0; };
};
```

A liquid fills a closed object, such as `waves`. Make it go a little through the walls of what holds it, so that no gap shows. It has one plain color, and counts as one of the 32 fogs of the scene.

Dark plastic with an index of 1.33 also looks like water from far away, and renders 1.5 to 3 times faster. It hides everything below the surface. `materials/water` shows both.

## Textures

`color` takes a plain color or one of these groups.

| Type | Settings |
| --- | --- |
| `image` | `path` |
| `checker` | `size` of a cell, `even` and `odd`, which are colors or textures |
| `noise`, `turbulence`, `marble` | `frequency` |

`image`, `noise`, `turbulence` and `marble` also take a `color` that multiplies the texture.

```cfg
materials = {
    floor = {
        type = "plastic";
        roughness = 0.3;
        color = { type = "checker"; size = 0.5; even = [0.1, 0.1, 0.1]; odd = [0.9, 0.9, 0.9]; };
    };
};
```

## Objects

| Type | Settings |
| --- | --- |
| `sphere` | `center`, `radius` |
| `box` | `from` and `to`, two opposite corners |
| `waves` | A box whose top has waves. `from` and `to`, `height` of the waves, 0.1 by default, `length` between the longest ones, 2 by default, and `seed`, a number that changes their shape |
| `quad` | `corner` and its two sides, `u` and `v` |
| `triangle` | `a`, `b`, `c` |
| `cylinder`, `cone` | `center` of the base, `radius`, `height` |
| `torus` | `center`, `radius`, `tubeRadius` |
| `menger` | `center`, `size`, `levels` from 1 to 5, 4 by default |
| `sierpinski` | `center` of the base, `size` of an edge, `levels` from 1 to 8, 6 by default |
| `tanglecube` | `center`, `size` |
| `moebius` | `center`, `radius`, `width` of the strip, less than twice the radius |
| `infiniteCylinder` | `center`, `radius` |
| `infiniteCone` | `center`, the tip |
| `mesh` | `path` of an OBJ or glTF file, `smooth` to round the shading of an OBJ file |
| `copy` | `of`, the name of an earlier object like `sphere-3`. It has the same material and takes no other setting |

Cylinders and cones stand along the Y axis, and a torus faces the Z axis. The front of a quad or a triangle is the side from which `u` turns to `v`, or `a`, `b`, `c` turn, counterclockwise.

### glTF files

A `.gltf` or `.glb` mesh brings its own materials when the object has no `material` and no `medium`. They are named after the object, so `mesh-3-1` replaces the first material of `mesh-3`.

An image inside the file has a path too. `model.glb#0` is the first one. A texture that tells which parts are metal is ignored, and the whole material becomes plastic. Compressed meshes, animations, cameras and lights are not read.

### Transforms

`transforms` is a list applied in order.

| Step | Effect |
| --- | --- |
| `{ translate = [x, y, z]; }` | Moves |
| `{ rotate = 45.0; axis = "y"; }` | Turns around an axis, `"x"`, `"y"`, `"z"` or a vector |
| `{ scale = 2.0; }` | Resizes, by a number or `[x, y, z]` |
| `{ shear = [0.5, 0.0, 0.0]; axis = "y"; }` | Slides the object along `shear` as it goes up the axis |

Rotations, scales and shears keep the center of the object in place, or the origin for a mesh. `pivot` sets another fixed point.

### Fog and smoke

`medium` fills an object with fog. The object keeps its surface when it also has a material.

```cfg
objects = (
    { type = "sphere"; center = [0.0, 1.0, 0.0]; radius = 1.0; medium = { density = 0.8; color = [0.9, 0.9, 0.9]; }; }
);
```

| Setting | Default | Meaning |
| --- | --- | --- |
| `density` | Required without `absorption` | How much light the fog scatters. Higher is thicker |
| `color` | White | Color of the scattered light, or a texture |
| `forward` | 0 | From -1, scatters light back, to 1, scatters it straight on. Real fog is about 0.8 |
| `absorption` | `[0, 0, 0]` | Red, green and blue removed per unit of length. Colors glass by its thickness |

A scene can have 32 of them.

When fog fills a room, make its box go a little through the floor and walls. Faces in the same plane leave streaks.
