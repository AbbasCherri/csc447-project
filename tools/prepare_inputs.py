"""Prepare benchmark/test inputs in inputs/ (binary RGB PPM, P6).

1. Converts every Creative Space sample PNG listed in dataset.json to inputs/<name>.ppm,
   after checking its SHA-256 against dataset.json. Uses Pillow only for decoding.
2. Generates deterministic synthetic sources with build/gen_ppm at standard resolutions:
   inputs/synth-<W>x<H>-<seed>.ppm  (seeds 1 and 2, so multi-source runs use distinct images).

Usage: python tools/prepare_inputs.py
"""
import hashlib
import json
import subprocess
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "inputs"
SYNTH_SIZES = [(640, 480), (1280, 720), (1920, 1080), (2560, 1440), (3840, 2160)]
SEEDS = [1, 2]


def find_tool(name):
    for candidate in (ROOT / "build" / name, ROOT / "build" / (name + ".exe")):
        if candidate.exists():
            return candidate
    sys.exit(f"build/{name} not found - run 'make' first")


def write_ppm(img, path):
    img = img.convert("RGB")
    with open(path, "wb") as f:
        f.write(b"P6\n%d %d\n255\n" % img.size)
        f.write(img.tobytes())


def main():
    OUT.mkdir(exist_ok=True)
    dataset = json.loads((ROOT / "dataset.json").read_text())
    for entry in dataset["images"]:
        png = ROOT / entry["file"]
        digest = hashlib.sha256(png.read_bytes()).hexdigest()
        if digest != entry["sha256"]:
            sys.exit(f"{png.name}: SHA-256 mismatch with dataset.json")
        img = Image.open(png)
        if list(img.size) != entry["dimensions"]:
            sys.exit(f"{png.name}: size {img.size} != dataset.json {entry['dimensions']}")
        write_ppm(img, OUT / f"{entry['name']}.ppm")
        print(f"converted {png.name:20s} {img.size[0]}x{img.size[1]} -> inputs/{entry['name']}.ppm")

    gen = find_tool("gen_ppm")
    for w, h in SYNTH_SIZES:
        for seed in SEEDS:
            path = OUT / f"synth-{w}x{h}-{seed}.ppm"
            if not path.exists():
                subprocess.run([str(gen), str(w), str(h), str(seed), str(path)], check=True)
            print(f"synthetic {w}x{h} seed {seed} -> inputs/{path.name}")


if __name__ == "__main__":
    main()
