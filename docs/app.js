"use strict";

const D = RAYTRACER;
const T = D.trace;
const $ = (name) => document.querySelector(`[data-${name}]`);
const make = (tag, props = {}, ...children) => {
  const node = Object.assign(document.createElement(tag), props);
  node.append(...children.filter((child) => child !== null && child !== undefined));
  return node;
};
const svg = (tag, attributes = {}) => {
  const node = document.createElementNS("http://www.w3.org/2000/svg", tag);
  for (const [key, value] of Object.entries(attributes)) {
    node.setAttribute(key, value);
  }
  return node;
};

const MATERIALS = {
  diffuse: "Diffuse surface",
  glass: "Glass",
  metal: "Metal",
  plastic: "Plastic",
};
const TITLES = { light: "Light", escape: "Nothing", volume: "Volume" };
const EVENTS = {
  scatter: "Adds the light that reaches this point directly, then picks a new direction",
  specular: "Reflects or refracts in one exact direction",
  volume: "Adds the light that reaches this point directly, then leaves in any direction",
  light: "Adds the light's color and ends the path",
  escape: "Adds the environment's color and ends the path",
};
const ENDS = ["light", "escape"];
const titleOf = (step) => TITLES[step.event] || MATERIALS[step.material];

const state = { pixel: 0, path: 0, step: 0 };
const pathOf = () => T.pixels[state.pixel][state.path];
const stepsOf = () => pathOf().steps;

const number = (value) => {
  const rounded = Math.abs(value) >= 10 ? value.toFixed(1) : Math.abs(value) >= 0.01 || value === 0 ? value.toFixed(3) : value.toExponential(1);
  return rounded.replace(/\.?0+$/, "") || "0";
};
const color = (rgb) => (rgb[0] === rgb[1] && rgb[1] === rgb[2] ? number(rgb[0]) : `(${rgb.map(number).join(", ")})`);
const swatch = (rgb) => {
  const channel = (value) => Math.round(255 * Math.sqrt(Math.min(1, Math.max(0, value))));
  return make("i", { className: "swatch", style: `background: rgb(${rgb.map(channel).join(",")})` });
};

function renderCells() {
  const host = $("cells");
  host.style.gridTemplateColumns = `repeat(${T.grid}, 1fr)`;
  host.replaceChildren(
    ...T.pixels.map((_, index) => {
      const row = Math.floor(index / T.grid);
      const column = index % T.grid;
      return make("button", {
        type: "button",
        className: index === state.pixel ? "on" : "",
        ariaLabel: `Pixel row ${row + 1}, column ${column + 1}`,
        onclick: () => pick(index),
        onkeydown: (event) => {
          const moves = { ArrowLeft: -1, ArrowRight: 1, ArrowUp: -T.grid, ArrowDown: T.grid };
          if (event.key in moves) {
            event.preventDefault();
            const next = index + moves[event.key];
            if (next >= 0 && next < T.pixels.length) {
              pick(next);
              host.children[next].focus();
            }
          }
        },
      });
    }),
  );
}

function pick(index) {
  Object.assign(state, { pixel: index, path: 0, step: 0 });
  render();
}

function renderOverlay() {
  const host = $("overlay");
  host.replaceChildren();
  const steps = stepsOf();
  const drawn = steps.flatMap((step, index) => (step.at ? [{ step, index, x: step.at[0] * 1000, y: step.at[1] * 1000 }] : []));
  for (let k = 1; k < drawn.length; k++) {
    const [from, to] = [drawn[k - 1], drawn[k]];
    const reached = to.index <= state.step;
    host.append(svg("line", { x1: from.x, y1: from.y, x2: to.x, y2: to.y, class: `ray${reached ? " on" : ""}`, "stroke-dasharray": to.step.event === "escape" ? "8 6" : "none" }));
  }
  for (const { step, index, x, y } of drawn) {
    if (step.event === "escape") {
      continue;
    }
    const current = index === state.step;
    host.append(svg("circle", { cx: x, cy: y, r: current ? 16 : 12, class: `hit${index <= state.step ? " on" : ""}${current ? " current" : ""}` }));
    const label = svg("text", { x, y: y + 5, class: "num" });
    label.textContent = String(index + 1);
    host.append(label);
  }
}

const figure = (label, rgb) => make("span", {}, `${label} `, swatch(rgb), ` ${color(rgb)}`);

function renderSteps() {
  const row = Math.floor(state.pixel / T.grid);
  const column = state.pixel % T.grid;
  $("pixel").textContent = `row ${row + 1}, column ${column + 1}`;
  $("paths").replaceChildren(
    ...T.pixels[state.pixel].map((_, index) =>
      make("button", {
        type: "button",
        role: "radio",
        textContent: `Path ${index + 1}`,
        ariaChecked: String(index === state.path),
        onclick: () => {
          Object.assign(state, { path: index, step: 0 });
          render();
        },
      }),
    ),
  );
  $("bounces").replaceChildren(
    ...stepsOf().map((step, index) =>
      make(
        "li",
        {
          tabIndex: 0,
          className: index === state.step ? "on" : "",
          onclick: () => go(index),
          onkeydown: (event) => (event.key === "Enter" || event.key === " ") && (event.preventDefault(), go(index)),
        },
        make("span", { className: "i", textContent: String(index + 1) }),
        make("span", { className: "what" }, make("b", { textContent: titleOf(step) }), make("span", { textContent: EVENTS[step.event] })),
        make("span", { className: "values" }, figure("Path keeps", step.carried), step.event === "specular" ? null : figure("Adds", step.added)),
      ),
    ),
  );
}

function go(step) {
  state.step = Math.max(0, Math.min(stepsOf().length - 1, step));
  render();
}

function renderStep() {
  const steps = stepsOf();
  const step = steps[state.step];
  $("step").textContent = `Step ${state.step + 1} of ${steps.length}`;
  $("back").disabled = state.step === 0;
  $("next").disabled = state.step === steps.length - 1;

  $("code").replaceChildren(
    ...D.code[step.event].map((block) =>
      make(
        "span",
        { className: "block" },
        ...block.text.map((text, index) => make("span", { className: "ln" }, make("span", { className: "n", textContent: String(block.line + index) }), text + "\n")),
      ),
    ),
  );

  const sum = steps.slice(0, state.step + 1).reduce((total, { added }) => total.map((value, k) => value + added[k]), [0, 0, 0]);
  const isLast = state.step === steps.length - 1;
  const stopped = isLast && !ENDS.includes(step.event) ? " The path stops here." : "";
  $("formula").replaceChildren(`${isLast ? "Color of this path" : "Color so far"} `, swatch(sum), ` ${color(sum)}.${stopped}`);
}

function render() {
  [...$("cells").children].forEach((cell, index) => cell.classList.toggle("on", index === state.pixel));
  renderOverlay();
  renderSteps();
  renderStep();
}

const GALLERY = [
  ["Primitives", [
    ["sphere", "Sphere"],
    ["plane", "Plane"],
    ["cylinder", "Cylinder"],
    ["cone", "Cone"],
    ["infinite-cylinder", "Infinite cylinder"],
    ["infinite-cone", "Infinite cone"],
    ["torus", "Torus"],
    ["triangles", "Triangles"],
    ["teapot", "OBJ mesh, Utah teapot"],
    ["menger", "OBJ mesh, Menger sponge"],
    ["moebius", "Moebius strip"],
    ["tanglecube", "Tanglecube"],
  ]],
  ["Transformations", [
    ["translation", "Translation"],
    ["rotation", "Rotation"],
    ["scale", "Scale"],
    ["shear", "Shear"],
  ]],
  ["Lights", [
    ["ambient-light", "Ambient light"],
    ["drop-shadow", "Drop shadows"],
    ["directional-lights", "Directional lights"],
    ["colored-light", "Colored light"],
    ["phong", "Phong reflection, denoised"],
  ]],
  ["Materials and textures", [
    ["transparency", "Transparency"],
    ["refraction", "Refraction"],
    ["reflection", "Reflection"],
    ["image-texture", "Image texture"],
    ["checker", "Checker texture"],
    ["perlin-noise", "Perlin noise"],
    ["perlin-waves", "Perlin waves"],
    ["normal-map", "Normal map"],
  ]],
  ["Bonus", [
    ["mask", "OBJ mask, denoised"],
    ["cylinder-cone", "Cylinder and cone, 1920x1078", true],
  ]],
];
const FLAT = GALLERY.flatMap(([group, items]) => items.map(([slug, title, wide]) => ({ group, slug, title, wide })));
let viewing = -1;

function renderGallery() {
  $("gallery").replaceChildren(
    ...GALLERY.map(([group]) =>
      make(
        "div",
        { className: "group" },
        make("h3", { textContent: group }),
        make(
          "div",
          { className: "sheet" },
          ...FLAT.map((item, index) => ({ item, index }))
            .filter(({ item }) => item.group === group)
            .map(({ item, index }) =>
              make(
                "button",
                { type: "button", className: `shot${item.wide ? " wide" : ""}`, onclick: () => view(index) },
                make("img", { src: `renders/${item.slug}.jpg`, alt: item.title, loading: "lazy" }),
                make("span", { textContent: item.title }),
              ),
            ),
        ),
      ),
    ),
  );
}

function view(index) {
  viewing = (index + FLAT.length) % FLAT.length;
  const item = FLAT[viewing];
  $("viewer").hidden = false;
  $("viewer-img").src = `renders/${item.slug}.jpg`;
  $("viewer-img").alt = item.title;
  $("viewer-title").textContent = `${item.group}: ${item.title} (${viewing + 1} of ${FLAT.length})`;
  $("viewer-close").focus();
}

function closeViewer() {
  $("viewer").hidden = true;
  viewing = -1;
}

const COMPARES = [
  {
    title: "Normal map",
    answer: "The normal map gives the bricks relief without any extra geometry.",
    left: ["no-normal-map", "Brick texture"],
    right: ["normal-map", "Brick texture and normal map"],
  },
  {
    title: "Denoiser",
    answer: "The denoiser removes leftover noise and keeps the edges sharp.",
    left: ["noisy", `${D.denoiserSamples} samples per pixel`],
    right: ["denoised", "Same samples with --denoise"],
  },
];

function renderCompares() {
  $("compares").replaceChildren(
    ...COMPARES.map((entry) => {
      const top = make("img", { src: `renders/${entry.right[0]}.jpg`, alt: entry.right[1], className: "after" });
      const handle = make("span", { className: "handle" });
      const range = make("input", { type: "range", min: 0, max: 100, value: 50, ariaLabel: `Split between ${entry.left[1]} and ${entry.right[1]}` });
      const update = () => {
        top.style.clipPath = `inset(0 0 0 ${range.value}%)`;
        handle.style.left = `${range.value}%`;
      };
      range.oninput = update;
      update();
      return make(
        "figure",
        { className: "compare" },
        make("h3", { textContent: entry.title }),
        make("p", { textContent: entry.answer }),
        make("div", { className: "split" }, make("img", { src: `renders/${entry.left[0]}.jpg`, alt: entry.left[1] }), top, handle, range),
        make("figcaption", {}, make("span", { textContent: entry.left[1] }), make("span", { textContent: entry.right[1] })),
      );
    }),
  );
}

$("back").onclick = () => go(state.step - 1);
$("next").onclick = () => go(state.step + 1);
$("viewer-back").onclick = () => view(viewing - 1);
$("viewer-next").onclick = () => view(viewing + 1);
$("viewer-close").onclick = closeViewer;
$("viewer").onclick = (event) => event.target === $("viewer") && closeViewer();
document.addEventListener("keydown", (event) => {
  if (viewing < 0) {
    return;
  }
  if (event.key === "Escape") {
    closeViewer();
  } else if (event.key === "ArrowLeft") {
    view(viewing - 1);
  } else if (event.key === "ArrowRight") {
    view(viewing + 1);
  }
});

const start = T.pixels.findIndex((paths) => {
  const events = paths[0].steps.map((step) => step.event);
  return events[0] === "specular" && events.includes("scatter") && events.length > 3 && events.length < 7;
});
state.pixel = Math.max(0, start);
renderCells();
render();
renderGallery();
renderCompares();
$("trace-note").textContent =
  `Traced by the renderer itself on ${D.scene}, through docs/trace.cpp. These are the first ${T.pixels[0].length} paths of ${T.grid}x${T.grid} pixels spread over the image. ` +
  `The render behind them averages up to ${T.samples} paths for each of its pixels.`;
$("made").textContent = `Paths, code and the two noise renders generated by docs/generate.py on commit ${D.made.commit}, ${D.made.date}.`;
