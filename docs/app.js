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
  light: "Light",
  metal: "Metal",
  volume: "Volume",
  other: "Surface",
  "": "Nothing",
};
const EVENTS = {
  mixture: "Picks a new direction, either toward the light or around the surface normal",
  specular: "Reflects or refracts in one exact direction",
  emit: "Emits light and ends the path",
  miss: "Leaves the scene",
  depth: "Reaches the bounce limit",
};
const LINES = {
  depth: ["depth <= 0", "return Color(0, 0, 0)"],
  miss: ["world.hit", "return _background"],
  emit: ["world.hit", "emitted(", "!rec._mat->scatter", "return colorFromEmission;"],
  specular: ["world.hit", "emitted(", "_skipPdf)", "return srec._attenuation"],
  mixture: ["world.hit", "emitted(", "lightPtr", "MixturePdf p", "p.generate()", "p.value", "scatteringPdf(r", "sampleColor =", "colorFromScatter =", "return colorFromEmission + colorFromScatter"],
};

const state = { pixel: 0, path: 0, step: 0 };
const pathOf = () => T.pixels[state.pixel][state.path];
const bouncesOf = () => pathOf().bounces;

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

function point(bounce) {
  return [bounce.x * 1000, bounce.y * 1000];
}

function renderOverlay() {
  const host = $("overlay");
  host.replaceChildren();
  const bounces = bouncesOf();
  const drawn = bounces.map((bounce, index) => ({ bounce, index })).filter(({ bounce }) => bounce.x >= 0 || bounce.b === "miss");
  for (let k = 1; k < drawn.length; k++) {
    const [x1, y1] = point(drawn[k - 1].bounce);
    const [x2, y2] = point(drawn[k].bounce);
    const reached = drawn[k].index <= state.step;
    host.append(svg("line", { x1, y1, x2, y2, class: `ray${reached ? " on" : ""}`, "stroke-dasharray": drawn[k].bounce.b === "miss" ? "8 6" : "none" }));
  }
  for (const { bounce, index } of drawn) {
    if (bounce.b === "miss") {
      continue;
    }
    const [x, y] = point(bounce);
    const current = index === state.step;
    host.append(svg("circle", { cx: x, cy: y, r: current ? 16 : 12, class: `hit${index <= state.step ? " on" : ""}${current ? " current" : ""}` }));
    const label = svg("text", { x, y: y + 5, class: "num" });
    label.textContent = String(index + 1);
    host.append(label);
  }
}

function renderBounces() {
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
    ...bouncesOf().map((bounce, index) => {
      const values = [];
      if (bounce.b === "mixture" || bounce.b === "specular") {
        values.push(make("span", {}, "Keeps ", swatch(bounce.a), ` ${color(bounce.a)}`));
      }
      if (bounce.b === "emit") {
        values.push(make("span", {}, "Emits ", swatch(bounce.e), ` ${color(bounce.e)}`));
      }
      values.push(make("span", {}, "Returns ", swatch(bounce.r), ` ${color(bounce.r)}`));
      return make(
        "li",
        {
          tabIndex: 0,
          className: index === state.step ? "on" : "",
          onclick: () => go(index),
          onkeydown: (event) => (event.key === "Enter" || event.key === " ") && (event.preventDefault(), go(index)),
        },
        make("span", { className: "i", textContent: String(index + 1) }),
        make("span", { className: "what" }, make("b", { textContent: MATERIALS[bounce.m] || bounce.m }), make("span", { textContent: EVENTS[bounce.b] })),
        make("span", { className: "values" }, ...values),
      );
    }),
  );
}

function go(step) {
  state.step = Math.max(0, Math.min(bouncesOf().length - 1, step));
  render();
}

function renderStep() {
  const bounces = bouncesOf();
  const bounce = bounces[state.step];
  $("step").textContent = `Bounce ${state.step + 1} of ${bounces.length}`;
  $("back").disabled = state.step === 0;
  $("next").disabled = state.step === bounces.length - 1;

  const marks = LINES[bounce.b] || [];
  $("code").replaceChildren(
    ...D.code.map((text, index) =>
      make("span", { className: `ln${marks.some((mark) => text.includes(mark)) ? " on" : ""}` }, make("span", { className: "n", textContent: String(D.codeLine + index) }), text + "\n"),
    ),
  );

  const incoming = bounces[state.step + 1] ? bounces[state.step + 1].r : null;
  const formula = $("formula");
  if (bounce.b === "mixture" && incoming) {
    formula.textContent = `Returns emission + attenuation x scattering pdf x incoming / pdf = ${color(bounce.e)} + ${color(bounce.a)} x ${number(bounce.s)} x ${color(incoming)} / ${number(bounce.p)} = ${color(bounce.r)}`;
  } else if (bounce.b === "specular" && incoming) {
    formula.textContent = `Returns attenuation x incoming = ${color(bounce.a)} x ${color(incoming)} = ${color(bounce.r)}`;
  } else if (bounce.b === "emit") {
    formula.textContent = `Returns its emission, ${color(bounce.e)}, to the bounce before it.`;
  } else if (bounce.b === "miss") {
    formula.textContent = `Returns the background, ${color(bounce.r)}.`;
  } else {
    formula.textContent = "Returns black.";
  }
}

function render() {
  [...$("cells").children].forEach((cell, index) => cell.classList.toggle("on", index === state.pixel));
  renderOverlay();
  renderBounces();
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
    answer: "bonus/denoiser removes most of the remaining noise from a 1000-sample render.",
    left: ["phong-raw", "1000 samples per pixel"],
    right: ["phong", "Then bonus/denoiser"],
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
  const kinds = paths[0].bounces.map((bounce) => bounce.b);
  return kinds[0] === "specular" && kinds.includes("mixture") && kinds[kinds.length - 1] === "emit";
});
state.pixel = Math.max(0, start);
renderCells();
render();
renderGallery();
renderCompares();
$("trace-note").textContent =
  `Paths from docs/trace.cpp, which calls the project's own hit, scatter and sampling code on ${D.scene}. ` +
  `It traces ${T.pixels[0].length} random paths through the center of each of ${T.grid}x${T.grid} pixels. The render behind them averages ${T.samples} paths for each of its ${T.width}x${Math.round(T.width / T.aspect)} pixels.`;
$("made").textContent = `Paths and code generated by docs/generate.py on commit ${D.made.commit}, ${D.made.date}.`;
