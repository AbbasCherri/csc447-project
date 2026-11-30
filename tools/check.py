"""Correctness checks for Project 4 (run outside any timed interval).

1. check_app4: the Creative Space operation examples for Project 4 (dataset.json app4),
   every output pixel compared with the expected value.
2. omp_variants on all 8 Creative Space samples (incl. 1x17, 17x1, 257x129 edge cases):
   every OpenMP-task output must be bit-identical to the sequential pass.
3. seq_variants (standalone sequential program, no OpenMP) vs omp_variants: every output
   file must be byte-identical.
4. The same with 1 thread and with an odd thread count, so agreement does not depend on
   how tasks happen to be scheduled.

Usage: python tools/check.py [--threads N] [--variants V]
"""
import argparse
import filecmp
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SAMPLES = ["constant", "impulse", "thin-horizontal", "thin-vertical", "odd-gradient",
           "small", "large", "checker"]


def exe(name):
    for p in (ROOT / "build" / name, ROOT / "build" / (name + ".exe")):
        if p.exists():
            return str(p)
    sys.exit(f"build/{name} not found - run 'make' first")


def run(cmd):
    print("$", " ".join(Path(c).name if i == 0 else c for i, c in enumerate(cmd)), flush=True)
    r = subprocess.run(cmd, cwd=ROOT, env={**os.environ, "REPS": "1"})
    return r.returncode == 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--threads", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--variants", type=int, default=12)
    a = ap.parse_args()

    if not (ROOT / "inputs" / "constant.ppm").exists():
        subprocess.run([sys.executable, str(ROOT / "tools" / "prepare_inputs.py")], check=True)
    inputs = [f"inputs/{s}.ppm" for s in SAMPLES]
    out = ROOT / "run_out" / "check"
    results = []

    results.append(("app4 expected pixels (dataset.json)",
                    run([exe("check_app4"), "inputs/constant.ppm"])))
    for t in sorted({a.threads, 1, 3}):
        results.append((f"omp tasks == sequential, {t} thread(s)",
                        run([exe("omp_variants"), str(out / f"t{t}"), str(t), str(a.variants)] + inputs)))

    seq_dir = out / "standalone_seq"
    ok = run([exe("seq_variants"), str(seq_dir), str(a.variants)] + inputs)
    omp_dir = out / f"t{a.threads}" / "omp"
    files = sorted(p.name for p in omp_dir.glob("out-*.ppm"))
    differing = [f for f in files if not filecmp.cmp(omp_dir / f, seq_dir / f, shallow=False)]
    expected = len(SAMPLES) * a.variants
    print(f"seq_variants vs omp_variants: {len(files) - len(differing)}/{len(files)} files "
          f"byte-identical (expected {expected} files)")
    results.append(("seq_variants files == omp_variants files",
                    ok and not differing and len(files) == expected))

    print("\nSummary:")
    for name, passed in results:
        print(f"  [{'PASS' if passed else 'FAIL'}] {name}")
    sys.exit(0 if all(p for _, p in results) else 1)


if __name__ == "__main__":
    main()
