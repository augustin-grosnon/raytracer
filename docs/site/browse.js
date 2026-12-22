"use strict";

const withCode = (text) => text.split("`").map((part, index) => (index % 2 ? make("code", { textContent: part }) : part));

function highlight(text, keys) {
  if (keys.length === 0) {
    return [text];
  }
  const value = String.raw`(?:\[[^\]]*\]|"[^"]*"|-?[\w.]+);?`;
  const pattern = new RegExp(String.raw`(\b(?:${keys.join("|")})(?: = (?:${value})?)|"(?:${keys.join("|")})")`, "g");
  return text.split(pattern).map((part, index) => (index % 2 ? make("mark", { textContent: part }) : part));
}

const groups = Object.entries(Object.groupBy(DATA, ({ name }) => name.split("/")[0])).map(([group, items]) => [titleOf(group), items.map(({ name }) => name)]);
const imageOf = (name) => `renders/scenes/${name}.jpg`;

browser({
  groups,
  items: DATA,
  imageOf,
  show: ({ name, about, text }) => {
    const keys = [...about.join(" ").matchAll(/`([^`]+)`/g)].map((match) => match[1]);
    const command = `scripts/run.sh scenes/${name}.cfg --view`;
    $("image").src = imageOf(name);
    $("image").alt = about[0].replaceAll("`", "");
    $("about").replaceChildren(...about.map((line) => make("p", {}, ...withCode(line))));
    $("command").textContent = command;
    $("copy").textContent = "Copy";
    $("copy").onclick = async () => {
      await navigator.clipboard.writeText(command);
      $("copy").textContent = "Copied";
    };
    $("file").replaceChildren(...highlight(text, keys));
  },
});
