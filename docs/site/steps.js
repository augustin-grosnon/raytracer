"use strict";

const step = (name) => `renders/steps/${name}.jpg`;
const VIEW = { width: 1600, height: 900 };

function chapters() {
  const links = new Map([...document.querySelectorAll(".chapters a")].map((link) => [link.hash.slice(1), link]));
  const visible = new Set();
  const observer = new IntersectionObserver(
    (entries) => {
      for (const { target, isIntersecting } of entries) {
        visible[isIntersecting ? "add" : "delete"](target.id);
      }
      const current = [...links.keys()].find((id) => visible.has(id));
      for (const [id, link] of links) {
        link.ariaCurrent = String(id === current);
      }
    },
    { rootMargin: "-30% 0px -60% 0px" },
  );
  for (const id of links.keys()) {
    observer.observe(document.getElementById(id));
  }
}

function paths() {
  const MATERIALS = { diffuse: "Matte surface", glass: "Glass", metal: "Metal", plastic: "Plastic" };
  const TITLES = { light: "Lamp", escape: "Sky", volume: "Fog" };
  const EVENTS = {
    scatter: "Collects the light that reaches it directly, then leaves in a random direction",
    specular: "Reflects or refracts in one exact direction",
    volume: "Collects the light that reaches it directly, then leaves in any direction",
    light: "Collects the light of the lamp and ends",
    escape: "Collects the light of the sky and ends",
  };
  const { columns, rows, pixels } = DATA.paths;
  const state = { pixel: 0, path: 0, step: 0 };
  const stepsOf = (path) =>
    path.map(([event, material, x, y, ...light]) => ({
      event,
      title: TITLES[event] || MATERIALS[material],
      at: x === null ? null : [x * VIEW.width, y * VIEW.height],
      keeps: light.slice(0, 3),
      adds: light.slice(3),
    }));
  const current = () => stepsOf(pixels[state.pixel][state.path]);

  const number = (value) => {
    if (value !== 0 && Math.abs(value) < 0.001) {
      return "<0.001";
    }
    return Number(value.toFixed(Math.abs(value) >= 10 ? 1 : 3)).toString();
  };
  const color = (rgb) => (rgb[0] === rgb[1] && rgb[1] === rgb[2] ? number(rgb[0]) : `(${rgb.map(number).join(", ")})`);
  const swatch = (rgb) => {
    const channel = (value) => Math.round(255 * Math.min(1, Math.max(0, value)) ** (1 / 2.2));
    return make("i", { className: "swatch", style: `background: rgb(${rgb.map(channel).join(",")})` });
  };
  const figure = (label, rgb) => make("span", {}, `${label} `, swatch(rgb), ` ${color(rgb)}`);

  const cells = pixels.map((_, index) =>
    make("button", {
      type: "button",
      tabIndex: -1,
      ariaLabel: `Row ${Math.floor(index / columns) + 1}, column ${(index % columns) + 1}`,
      onclick: () => update({ pixel: index, path: 0, step: 0 }),
      onkeydown: (event) => {
        const move = { ArrowLeft: -1, ArrowRight: 1, ArrowUp: -columns, ArrowDown: columns }[event.key];
        if (move) {
          event.preventDefault();
          const next = index + move;
          if (next >= 0 && next < pixels.length) {
            update({ pixel: next, path: 0, step: 0 });
            cells[next].focus();
          }
        }
      },
    }),
  );
  $("cells").style.gridTemplateColumns = `repeat(${columns}, 1fr)`;
  $("cells").style.gridTemplateRows = `repeat(${rows}, 1fr)`;
  $("cells").replaceChildren(...cells);

  function draw(steps) {
    const host = $("overlay");
    host.replaceChildren();
    const shown = steps.map((item, index) => ({ ...item, index })).filter(({ at }) => at);
    shown.slice(1).forEach(({ at, event, index }, k) => {
      const from = shown[k].at;
      const reached = index <= state.step ? " on" : "";
      host.append(svg("line", { x1: from[0], y1: from[1], x2: at[0], y2: at[1], class: `ray${reached}`, "stroke-dasharray": event === "escape" ? "10 8" : "none" }));
    });
    for (const { at, event, index } of shown.toReversed()) {
      if (event !== "escape") {
        const isCurrent = index === state.step;
        const dot = svg("g", { class: `hit${index <= state.step ? " on" : ""}${isCurrent ? " current" : ""}` });
        dot.append(svg("circle", { cx: at[0], cy: at[1], r: 20 }), svg("text", { x: at[0], y: at[1] + 8 }, String(index + 1)));
        host.append(dot);
      }
    }
    host.append(...host.querySelectorAll(".current"));
  }

  function update(change) {
    Object.assign(state, change);
    const steps = current();
    const active = steps[state.step];
    cells.forEach((cell, index) => {
      cell.classList.toggle("on", index === state.pixel);
      cell.tabIndex = index === state.pixel ? 0 : -1;
    });
    draw(steps);

    $("pixel").textContent = `Pixel in row ${Math.floor(state.pixel / columns) + 1}, column ${(state.pixel % columns) + 1}`;
    $("paths").replaceChildren(
      ...pixels[state.pixel].map((_, index) =>
        make("button", { type: "button", role: "radio", textContent: `Path ${index + 1}`, ariaChecked: String(index === state.path), onclick: () => update({ path: index, step: 0 }) }),
      ),
    );
    $("step").textContent = `Step ${state.step + 1} of ${steps.length}`;
    $("back").disabled = state.step === 0;
    $("next").disabled = state.step === steps.length - 1;

    const items = steps.map((item, index) =>
      make(
        "li",
        { ariaCurrent: String(index === state.step) },
        make(
          "button",
          { type: "button", onclick: () => update({ step: index }) },
          make("span", { className: "index", textContent: String(index + 1) }),
          make("b", { textContent: item.title }),
          make("span", { className: "what", textContent: EVENTS[item.event] }),
          make("span", { className: "values" }, figure("Path still carries", item.keeps), item.event === "specular" ? null : figure("Adds", item.adds)),
        ),
      ),
    );
    const list = $("bounces");
    list.replaceChildren(...items);
    const item = items[state.step];
    list.scrollTop = Math.max(0, item.offsetTop - (list.clientHeight - item.offsetHeight) / 2);

    const isLast = state.step === steps.length - 1;
    const sum = steps.slice(0, state.step + 1).reduce((total, { adds }) => total.map((value, k) => value + adds[k]), [0, 0, 0]);
    $("total").replaceChildren(make("b", {}, figure(isLast ? "Color of this path" : "Color so far", sum)));

    $("code").replaceChildren(
      ...DATA.code[active.event].map(({ line, text }) =>
        make("span", { className: "block" }, ...text.map((content, index) => make("span", { className: "ln" }, make("i", { textContent: String(line + index) }), `${content}\n`))),
      ),
    );
  }

  $("back").onclick = () => update({ step: state.step - 1 });
  $("next").onclick = () => update({ step: state.step + 1 });

  const isInView = ({ at }) => at && at[0] > 0 && at[0] < VIEW.width && at[1] > 0 && at[1] < VIEW.height;
  const isColored = ({ keeps }) => Math.max(...keeps) > 2 * Math.min(...keeps);
  const scoreOf = (steps) => {
    const kinds = new Set(steps.map(({ title }) => title)).size;
    const light = steps.reduce((sum, { adds }) => sum + adds[0], 0);
    const isReadable = steps.length >= 4 && steps.length <= 6 && steps.every(isInView);
    return 8 * isReadable + 4 * (steps[0].title === "Glass") + 2 * (light > 0.1) + 2 * steps.some(isColored) + kinds;
  };
  const candidates = pixels.flatMap((samples, pixel) => samples.map((sample, path) => ({ pixel, path, score: scoreOf(stepsOf(sample)) })));
  const { pixel, path } = candidates.reduce((best, candidate) => (candidate.score > best.score ? candidate : best));
  update({ pixel, path });
}

function averages() {
  const { steps, reference } = DATA.figures.samples;
  const most = Math.max(...steps.map(({ noise }) => noise));
  const rows = steps.map(({ samples, noise }, index) =>
    make(
      "button",
      { type: "button", role: "radio", onclick: () => pick(index) },
      make("span", { textContent: count(samples) }),
      make("i", { style: `--part: ${noise / most}` }),
      make("span", { textContent: `${noise.toFixed(1)} noise` }),
    ),
  );
  const pick = (index) => {
    rows.forEach((row, k) => (row.ariaChecked = String(k === index)));
    $("average-image").src = step(`samples-${steps[index].samples}`);
    $("average-image").alt = `The scene with ${plural(steps[index].samples, "path")} per pixel`;
  };
  $("average").replaceChildren(...rows);
  $("average-note").textContent = `Noise is the root mean square difference with a render that averages ${count(reference)} other paths per pixel, on a scale of 0 to 255.`;
  preload(steps.map(({ samples }) => step(`samples-${samples}`)));
  pick(2);
}

function depths() {
  const TEXTS = {
    1: "Only what shines is visible. The lamp is out of view, so the image is black.",
    2: "Light from the lamp reaches objects directly. Paths that enter glass or bounce on metal end too soon.",
    3: "Light bounces off one more object. Shadows get lighter and metal shows what is around it.",
    4: "Paths go in and out of glass. It becomes transparent and focuses light on the ground.",
    6: "Longer reflections brighten the edge of the glass and the marble next to it.",
    50: "The default. Few paths get this far, as those that carry little light stop at random.",
  };
  const values = DATA.figures.depths;
  preload(values.map((value) => step(`depth-${value}`)));
  choice($("depth"), values.map((value) => [String(value), TEXTS[value]]), 1, (index) => {
    $("depth-image").src = step(`depth-${values[index]}`);
    $("depth-image").alt = `The scene with paths of ${plural(values[index], "segment")} at most`;
  });
}

function boxes() {
  const { origin, corner, stepX, stepY, width, height, levels } = DATA.boxes;
  const nodes = DATA.boxes.boxes.map(([level, isLast, triangles, ...bounds]) => ({ level, isLast, triangles, lower: bounds.slice(0, 3), upper: bounds.slice(3) }));
  const total = nodes[0].triangles;
  const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  const forward = [stepX[1] * stepY[2] - stepX[2] * stepY[1], stepX[2] * stepY[0] - stepX[0] * stepY[2], stepX[0] * stepY[1] - stepX[1] * stepY[0]];
  const scale = VIEW.width / width;
  const state = { x: 0.47, y: 0.5 };

  const project = (point) => {
    const offset = point.map((value, k) => value - origin[k]);
    const depth = dot(offset, forward) / dot(corner, forward);
    const onPlane = offset.map((value, k) => value / depth - corner[k]);
    return [(dot(onPlane, stepX) / dot(stepX, stepX)) * scale, (dot(onPlane, stepY) / dot(stepY, stepY)) * scale];
  };
  const outline = ({ lower, upper }) => {
    const at = [...Array(8).keys()].map((index) => project([0, 1, 2].map((axis) => ((index >> axis) & 1 ? upper : lower)[axis])).map(Math.round).join(" "));
    return [[0, 1], [2, 3], [4, 5], [6, 7], [0, 2], [1, 3], [4, 6], [5, 7], [0, 4], [1, 5], [2, 6], [3, 7]].map(([a, b]) => `M${at[a]}L${at[b]}`).join("");
  };
  const isEntered = ({ lower, upper }, direction) => {
    let near = 0;
    let far = Infinity;
    for (let axis = 0; axis < 3; axis++) {
      const a = (lower[axis] - origin[axis]) / direction[axis];
      const b = (upper[axis] - origin[axis]) / direction[axis];
      near = Math.max(near, Math.min(a, b));
      far = Math.min(far, Math.max(a, b));
    }
    return near <= far;
  };

  const range = $("level");
  range.max = levels - 1;
  const missed = svg("path", { class: "box" });
  const entered = svg("path", { class: "box on" });
  const target = svg("g", { class: "target" });
  target.append(svg("circle", { r: 12 }), svg("circle", { r: 3 }));
  $("boxes").replaceChildren(missed, entered, target);

  function render() {
    const level = Number(range.value);
    const shown = nodes.filter((node) => node.level === level || (node.isLast && node.level < level));
    const direction = corner.map((value, k) => value + stepX[k] * state.x * width + stepY[k] * state.y * height);
    const hit = shown.filter((node) => isEntered(node, direction));
    const left = hit.reduce((sum, { triangles }) => sum + triangles, 0);
    missed.setAttribute("d", shown.filter((node) => !hit.includes(node)).map(outline).join(""));
    entered.setAttribute("d", hit.map(outline).join(""));
    target.setAttribute("transform", `translate(${state.x * VIEW.width} ${state.y * VIEW.height})`);
    $("level-name").textContent = level === 0 ? "One box around everything" : `Split ${plural(level, "time")}`;
    $("left").textContent = count(left);
    $("left-text").textContent = `of ${count(total)} triangles left to test`;
    $("entered").textContent = `The ray enters ${count(hit.length)} of ${plural(shown.length, "box")}.`;
  }

  const stage = $("aim");
  const aim = (event) => {
    const box = stage.getBoundingClientRect();
    state.x = Math.min(1, Math.max(0, (event.clientX - box.left) / box.width));
    state.y = Math.min(1, Math.max(0, (event.clientY - box.top) / box.height));
    render();
  };
  stage.onpointermove = aim;
  stage.onpointerdown = aim;
  stage.onkeydown = (event) => {
    const move = { ArrowLeft: [-0.02, 0], ArrowRight: [0.02, 0], ArrowUp: [0, -0.03], ArrowDown: [0, 0.03] }[event.key];
    if (move) {
      event.preventDefault();
      state.x = Math.min(1, Math.max(0, state.x + move[0]));
      state.y = Math.min(1, Math.max(0, state.y + move[1]));
      render();
    }
  };
  range.oninput = render;
  render();
}

function adaptive() {
  const { fewest, most, average, limit, threshold } = DATA.figures.adaptive;
  $("adaptive").replaceChildren(...compare({ src: step("adaptive-render"), label: "Render" }, { src: step("adaptive-map"), label: "Paths per pixel" }));
  $("average-samples").textContent = count(average);
  $("adaptive-text").textContent = `Giving every pixel the limit of ${count(limit)} would take ${Math.round(limit / average)} times more paths. The threshold here is ${threshold}.`;
  $("fewest").textContent = count(fewest);
  $("most").textContent = count(most);
}

function denoiser() {
  const samples = DATA.figures.denoiser.samples;
  const OPTIONS = [
    ["Noisy image", "denoiser-before", `The average of ${samples} paths per pixel.`],
    ["Colors", "denoiser-colors", "The color of the first surface behind each pixel, without any light or shadow."],
    ["Directions", "denoiser-normals", "The way each surface faces, shown as a color. Red is right, green is up and blue is toward the camera."],
    ["Result", "denoiser-after", `The same ${samples} paths per pixel, once smoothed. Edges stay sharp because neighbors on another surface are left out.`],
  ];
  preload(OPTIONS.map(([, name]) => step(name)));
  choice($("denoise"), OPTIONS.map(([name, , text]) => [name, text]), 0, (index) => {
    const [name, file] = OPTIONS[index];
    $("denoise-image").src = step(file);
    $("denoise-image").alt = name;
  });
}

chapters();
paths();
averages();
depths();
boxes();
adaptive();
denoiser();
