"use strict";

const $ = (name) => document.querySelector(`[data-${name}]`);

const make = (tag, props = {}, ...children) => {
  const node = Object.assign(document.createElement(tag), props);
  node.append(...children.filter((child) => child !== null && child !== undefined));
  return node;
};

const svg = (tag, attributes = {}, text = "") => {
  const node = document.createElementNS("http://www.w3.org/2000/svg", tag);
  for (const [key, value] of Object.entries(attributes)) {
    node.setAttribute(key, value);
  }
  node.textContent = text;
  return node;
};

const count = (value) => value.toLocaleString("en-US");
const plural = (value, word) => `${count(value)} ${word}${value === 1 ? "" : word.endsWith("x") ? "es" : "s"}`;
const titleOf = (slug) => slug[0].toUpperCase() + slug.slice(1).replaceAll("-", " ");

function choice(host, options, current, onPick) {
  const buttons = options.map((option, index) =>
    make("button", { type: "button", role: "radio", onclick: () => pick(index) }, make("b", { textContent: option[0] }), make("span", { textContent: option[1] })),
  );
  const pick = (index) => {
    buttons.forEach((button, k) => (button.ariaChecked = String(k === index)));
    onPick(index);
  };
  host.replaceChildren(...buttons);
  pick(current);
}

function preload(sources) {
  for (const src of sources) {
    new Image().src = src;
  }
}

function compare(left, right) {
  const top = make("img", { src: right.src, alt: right.label, className: "over" });
  const line = make("i", { className: "divider" });
  const range = make("input", { type: "range", min: 0, max: 100, value: 50, step: 0.1, ariaLabel: `Line between ${left.label} and ${right.label}` });
  const update = () => {
    top.style.clipPath = `inset(0 0 0 ${range.value}%)`;
    line.style.left = `${range.value}%`;
  };
  range.oninput = update;
  update();
  return [
    make("img", { src: left.src, alt: left.label }),
    top,
    line,
    range,
    make("span", { className: "tag start", textContent: left.label }),
    make("span", { className: "tag end", textContent: right.label }),
  ];
}

function browser({ groups, items, show, imageOf }) {
  const names = items.map((item) => item.name);
  const groupOf = (name) => groups.find(([, members]) => members.includes(name))[0];
  const buttons = new Map();
  const select = make("select", { ariaLabel: "Scene", onchange: () => go(select.value) });

  $("list").replaceChildren(
    select,
    ...groups.map(([title, members]) => {
      select.append(make("optgroup", { label: title }, ...members.map((name) => make("option", { value: name, textContent: titleOf(name.split("/").pop()) }))));
      return make(
        "div",
        { className: "group" },
        make("h2", { textContent: title }),
        ...members.map((name) => {
          const button = make(
            "button",
            { type: "button", onclick: () => go(name) },
            make("img", { src: imageOf(name), alt: "", loading: "lazy" }),
            make("span", { textContent: titleOf(name.split("/").pop()) }),
          );
          buttons.set(name, button);
          return button;
        }),
      );
    }),
  );

  const render = () => {
    const asked = decodeURIComponent(location.hash.slice(1));
    const name = names.includes(asked) ? asked : names[0];
    const index = names.indexOf(name);
    for (const [key, button] of buttons) {
      button.ariaCurrent = String(key === name);
    }
    const button = buttons.get(name);
    const list = $("list");
    if (button.offsetTop < list.scrollTop || button.offsetTop + button.offsetHeight > list.scrollTop + list.clientHeight) {
      list.scrollTop = button.offsetTop - list.clientHeight / 2;
    }
    select.value = name;
    $("title").replaceChildren(make("span", { className: "note", textContent: groupOf(name) }), titleOf(name.split("/").pop()));
    $("back").onclick = () => go(names[(index + names.length - 1) % names.length]);
    $("next").onclick = () => go(names[(index + 1) % names.length]);
    show(items[index]);
  };
  const go = (name) => {
    history.replaceState(null, "", `#${name}`);
    render();
  };

  addEventListener("hashchange", render);
  addEventListener("keydown", (event) => {
    if (event.target.matches("input, select") || event.ctrlKey || event.metaKey || event.altKey) {
      return;
    }
    if (event.key === "ArrowLeft") {
      $("back").click();
    } else if (event.key === "ArrowRight") {
      $("next").click();
    }
  });
  render();
}
