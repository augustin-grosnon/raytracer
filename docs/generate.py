import datetime
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build" / "walkthrough"
RENDERS = ROOT / "docs" / "renders"
PATH_TRACER = ROOT / "include" / "raytracer" / "Cpu" / "PathTracer.hpp"

PATHS_SCENE = "scenes/materials/refraction.cfg"
DENOISER_SCENE = "scenes/shapes/cone-cornell.cfg"
DENOISER_SAMPLES = 32

# The code shown for each event, as pairs of the first and last lines to show.
CODE = {
    "volume": [("if (const auto distance = mediumDistance", "density = uniformDensity;")],
    "escape": [("else if (hit.isMiss())", "break;")],
    "light": [("if (material.kind == MaterialKind::Light)", "break;")],
    "scatter": [
        ("if (!bsdf.isExact() && !isLast)", "result.radiance +="),
        ("const auto sample = bsdf.sample", "const auto sample = bsdf.sample"),
        ("throughput *= sample->weight;", "density = sample->isExact"),
    ],
    "specular": [
        ("const auto bsdf = Bsdf::from", "const auto out ="),
        ("const auto sample = bsdf.sample", "const auto sample = bsdf.sample"),
        ("throughput *= sample->weight;", "density = sample->isExact"),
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


def render(scene, name, *options):
    run(BUILD / "raytracer", scene, "--output", RENDERS / f"{name}.jpg", "--width", "800", *options)


def main():
    run("cmake", "-S", ".", "-B", BUILD, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", "-DRAYTRACER_BUILD_WALKTHROUGH=ON")
    run("cmake", "--build", BUILD)

    samples = ("--noise", "0", "--samples", str(DENOISER_SAMPLES))
    render(PATHS_SCENE, "path")
    render(DENOISER_SCENE, "noisy", *samples)
    render(DENOISER_SCENE, "denoised", *samples, "--denoise")

    data = {
        "scene": PATHS_SCENE,
        "trace": json.loads(run(BUILD / "docs" / "raytracer_walkthrough", PATHS_SCENE)),
        "code": code_blocks(),
        "denoiserSamples": DENOISER_SAMPLES,
        "made": {
            "commit": run("git", "rev-parse", "--short", "HEAD").strip(),
            "date": datetime.date.today().isoformat(),
        },
    }
    text = json.dumps(data, separators=(",", ":"))
    (ROOT / "docs" / "data.js").write_text(f"const RAYTRACER = {text};\n")


if __name__ == "__main__":
    main()
