"""Prepare benchmark/test inputs in inputs/ (binary RGB PPM, P6).

1. Converts every Creative Space sample PNG listed in dataset.json to inputs/<name>.ppm,
   after checking its SHA-256 against dataset.json. PNG decoding uses only the Python
   standard library (zlib), so no Pillow is needed.
2. Generates deterministic synthetic sources with build/gen_ppm at standard resolutions:
   inputs/synth-<W>x<H>-<seed>.ppm  (seeds 1 and 2, so multi-source runs use distinct images).

Usage: python tools/prepare_inputs.py
"""
import hashlib
import json
import struct
import subprocess
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "inputs"
SYNTH_SIZES = [(640, 480), (1280, 720), (1920, 1080), (2560, 1440), (3840, 2160)]
SEEDS = [1, 2]


def find_tool(name):
    for candidate in (ROOT / "build" / name, ROOT / "build" / (name + ".exe")):
        if candidate.exists():
            return candidate
    sys.exit(f"build/{name} not found - run 'make' first")


def read_png_rgb(path):
    """Decodes a non-interlaced 8-bit PNG (gray, RGB, gray+alpha or RGBA) to (w, h, RGB bytes).
    Alpha is dropped. Enough for the Creative Space samples, which are all 8-bit RGB."""
    data = Path(path).read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        sys.exit(f"{path}: not a PNG file")
    pos, idat, w = 8, b"", None
    while pos < len(data):
        length, ctype = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            w, h, depth, color, _, _, interlace = struct.unpack(">IIBBBBB", body)
        elif ctype == b"IDAT":
            idat += body
        elif ctype == b"IEND":
            break
    channels = {0: 1, 2: 3, 4: 2, 6: 4}.get(color) if w else None
    if w is None or depth != 8 or interlace != 0 or channels is None:
        sys.exit(f"{path}: only non-interlaced 8-bit gray/RGB/RGBA PNGs are supported")

    raw, stride = zlib.decompress(idat), w * channels
    prev, rows, i = bytearray(stride), [], 0
    for _ in range(h):
        ftype, line = raw[i], bytearray(raw[i + 1:i + 1 + stride])
        i += 1 + stride
        for x in range(stride):  # undo the per-row PNG filter
            a = line[x - channels] if x >= channels else 0
            b = prev[x]
            c = prev[x - channels] if x >= channels else 0
            if ftype == 1:
                line[x] = (line[x] + a) & 255
            elif ftype == 2:
                line[x] = (line[x] + b) & 255
            elif ftype == 3:
                line[x] = (line[x] + (a + b) // 2) & 255
            elif ftype == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(bytes(line))
        prev = line

    pixels = bytearray()
    for row in rows:
        for x in range(w):
            px = row[x * channels:(x + 1) * channels]
            pixels += px[:1] * 3 if channels <= 2 else px[:3]
    return w, h, bytes(pixels)


def write_ppm(w, h, pixels, path):
    with open(path, "wb") as f:
        f.write(b"P6\n%d %d\n255\n" % (w, h))
        f.write(pixels)


def main():
    OUT.mkdir(exist_ok=True)
    dataset = json.loads((ROOT / "dataset.json").read_text())
    for entry in dataset["images"]:
        png = ROOT / entry["file"]
        digest = hashlib.sha256(png.read_bytes()).hexdigest()
        if digest != entry["sha256"]:
            sys.exit(f"{png.name}: SHA-256 mismatch with dataset.json")
        w, h, pixels = read_png_rgb(png)
        if [w, h] != entry["dimensions"]:
            sys.exit(f"{png.name}: size {w}x{h} != dataset.json {entry['dimensions']}")
        write_ppm(w, h, pixels, OUT / f"{entry['name']}.ppm")
        print(f"converted {png.name:20s} {w}x{h} -> inputs/{entry['name']}.ppm")

    gen = find_tool("gen_ppm")
    for w, h in SYNTH_SIZES:
        for seed in SEEDS:
            path = OUT / f"synth-{w}x{h}-{seed}.ppm"
            if not path.exists():
                subprocess.run([str(gen), str(w), str(h), str(seed), str(path)], check=True)
            print(f"synthetic {w}x{h} seed {seed} -> inputs/{path.name}")


if __name__ == "__main__":
    main()
