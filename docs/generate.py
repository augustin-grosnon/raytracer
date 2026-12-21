import datetime
import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCENE = "scenes/could/material/material_refrac.cfg"
GRID = 16
PATHS = 3


def run(command, **extra):
    result = subprocess.run(command, capture_output=True, text=True, cwd=ROOT, **extra)
    if result.returncode != 0:
        sys.exit(result.stderr)
    return result.stdout


def ray_color_source():
    lines = (ROOT / "Src" / "Camera.cpp").read_text().splitlines()
    start = next(index for index, line in enumerate(lines) if "Color Camera::rayColor" in line)
    end = next(index for index in range(start, len(lines)) if lines[index] == "    }")
    return [line[4:] for line in lines[start : end + 1]], start + 1


def main():
    run(["make", "-j4"])
    objects = sorted(str(path.relative_to(ROOT)) for path in (ROOT / "build").rglob("*.o") if path.name != "main.o" or path.parent != ROOT / "build")
    with tempfile.TemporaryDirectory() as scratch:
        program = Path(scratch) / "trace"
        run(["g++", "-std=c++20", "-O2", "-flto", "-I./Includes", "docs/trace.cpp", *objects, "-o", str(program), "-lsfml-graphics", "-lsfml-window", "-lsfml-system", "-lconfig++"])
        paths = json.loads(run([str(program), SCENE, str(GRID), str(PATHS)]))
    source, first = ray_color_source()
    data = {
        "scene": SCENE,
        "trace": paths,
        "code": source,
        "codeLine": first,
        "made": {
            "commit": run(["git", "rev-parse", "--short", "HEAD"]).strip(),
            "date": datetime.date.today().isoformat(),
        },
    }
    (ROOT / "docs" / "data.js").write_text("const RAYTRACER = " + json.dumps(data, separators=(",", ":")) + ";\n")


if __name__ == "__main__":
    main()
