"use strict";

const GROUPS = [
  ["Materials and textures", ["refraction", "transparency", "reflection", "image-texture", "checker", "perlin-noise", "perlin-waves", "no-normal-map", "normal-map"]],
  ["Lights", ["phong", "phong-raw", "ambient-light", "drop-shadow", "directional-lights", "colored-light"]],
  ["Shapes", ["sphere", "plane", "cylinder", "cone", "infinite-cylinder", "infinite-cone", "torus", "triangles"]],
  ["Fractals and curves", ["menger", "tanglecube", "moebius"]],
  ["Meshes", ["teapot", "mask"]],
  ["Transforms", ["translation", "rotation", "scale", "shear"]],
  ["Bonus", ["cylinder-cone"]],
];
const then = (name) => `renders/2024/${name}.jpg`;
const today = (name) => `renders/today/${name}.jpg`;

browser({
  groups: GROUPS,
  items: GROUPS.flatMap(([, names]) => names.map((name) => ({ name }))),
  imageOf: then,
  show: ({ name }) => {
    const hasBoth = DATA.scenes.includes(name);
    const stage = make("div", { className: "stage natural" });
    stage.append(...(hasBoth ? compare({ src: then(name), label: "2024" }, { src: today(name), label: "Now" }) : [make("img", { src: then(name), alt: "2024" }), make("span", { className: "tag start", textContent: "2024" })]));
    $("stage").replaceChildren(stage);
    $("note").textContent = hasBoth
      ? `Now: ${DATA.samples} samples per pixel and the denoiser, from scenes/2024/${name}.cfg. In 2024: most renders used 1000 samples per pixel.`
      : "The scene file of this render was not kept, so there is nothing to compare it with.";
  },
});
