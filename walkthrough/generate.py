import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build" / "walkthrough"
DOCS = ROOT / "docs"
SCENES = ROOT / "scenes"
PATH_TRACER = ROOT / "include" / "raytracer" / "Cpu" / "PathTracer.hpp"

STILL_LIFE = SCENES / "gallery" / "still-life.cfg"
TEAPOT = ROOT / "walkthrough" / "scenes" / "teapot.cfg"
LIT_TEAPOT = ROOT / "walkthrough" / "scenes" / "teapot-lit.cfg"
TODAY_SAMPLES = 256

GROUPS = ["gallery", "image", "camera", "environment", "lights", "materials", "textures", "shapes", "transforms", "fog", "include"]

# The code shown for each event, as pairs of the first and last lines to show.
CODE = {
    "volume": [
        ("const auto point = ray.at(distance);", "const auto color ="),
        ("throughput *= color;", "result.radiance +="),
        ("const auto next = scatter", "ray = "),
    ],
    "escape": [("const auto color = environmentColor", "result.radiance +=")],
    "light": [("const auto emitted =", "result.radiance +=")],
    "scatter": [
        ("const auto [added, check] = lightOnSurface", "result.radiance +="),
        ("const auto sample = bsdf.sample", "const auto sample = bsdf.sample"),
        ("throughput *= sample->weight;", "std::optional(sample->density)"),
    ],
    "specular": [
        ("const auto split = splitColors", "const auto out ="),
        ("const auto sample = bsdf.sample", "const auto sample = bsdf.sample"),
        ("throughput *= sample->weight;", "std::optional(sample->density)"),
    ],
}


def run(*command):
    result = subprocess.run(command, capture_output=True, text=True, cwd=ROOT)
    if result.returncode != 0:
        sys.exit(result.stderr or result.stdout)
    return result.stdout


def find(lines, text, start=0):
    for index in range(start, len(lines)):
        if text in lines[index]:
            return index
    sys.exit(f"{PATH_TRACER.name} has no line with: {text}")


def code_blocks():
    lines = PATH_TRACER.read_text().splitlines()
    blocks = {}
    for event, ranges in CODE.items():
        blocks[event] = []
        for first, last in ranges:
            begin = find(lines, first)
            end = find(lines, last, begin)
            shown = lines[begin : end + 1]
            indent = min(len(line) - len(line.lstrip()) for line in shown if line)
            blocks[event].append({"line": begin + 1, "text": [line[indent:] for line in shown]})
    return blocks


def write(name, data):
    text = json.dumps(data, separators=(",", ":"), ensure_ascii=False)
    folder = DOCS / "data"
    folder.mkdir(exist_ok=True)
    (folder / f"{name}.js").write_text(f"const DATA = {text};\n")


def render(scene, output, *options):
    output.parent.mkdir(parents=True, exist_ok=True)
    run(BUILD / "raytracer", scene, "--output", output, *options)


def make_steps():
    program = BUILD / "walkthrough" / "raytracer_walkthrough"
    data = json.loads(run(program, STILL_LIFE, TEAPOT, DOCS / "renders" / "steps"))
    render(LIT_TEAPOT, DOCS / "renders" / "steps" / "teapot.jpg")
    write("steps", {**data, "code": code_blocks()})


def make_scenes():
    scenes = []
    for group in GROUPS:
        for path in sorted((SCENES / group).glob("*.cfg")):
            comment, text = re.fullmatch(r"((?://[^\n]*\n)+)\n*(.*)", path.read_text(), re.S).groups()
            name = f"{group}/{path.stem}"
            render(path, DOCS / "renders" / "scenes" / f"{name}.jpg")
            about = [line.removeprefix("//").strip() for line in comment.splitlines()]
            scenes.append({"name": name, "about": about, "text": text.rstrip()})
    write("scenes", scenes)


def make_2024():
    names = []
    for path in sorted((SCENES / "2024").glob("*.cfg")):
        output = DOCS / "renders" / "today" / f"{path.stem}.jpg"
        render(path, output, "--width", "800", "--samples", str(TODAY_SAMPLES), "--denoise")
        names.append(path.stem)
    write("2024", {"scenes": names, "samples": TODAY_SAMPLES})


PARTS = {"steps": make_steps, "scenes": make_scenes, "2024": make_2024}


def main():
    parts = sys.argv[1:] or list(PARTS)
    if unknown := [part for part in parts if part not in PARTS]:
        sys.exit(f"Unknown part {unknown[0]}. The parts are {', '.join(PARTS)}")

    run("cmake", "-S", ".", "-B", BUILD, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", "-DRAYTRACER_BUILD_WALKTHROUGH=ON")
    run("cmake", "--build", BUILD)
    for part in parts:
        PARTS[part]()


if __name__ == "__main__":
    main()
