"""Live-demo sequence for the presentation (the spec's demo requirements):
same Creative Space input through the sequential and the OpenMP program, output agreement,
and a change in thread count.

  1. seq_variants on inputs/large.ppm (24 variants)
  2. omp_variants with 2 threads      (prints speedup + "check: all outputs identical")
  3. omp_variants with all threads    (higher speedup, tasks per thread)
  4. every output of the separate sequential program == the OpenMP output (SHA-256)
  5. check_app4: dataset.json Project 4 cases, every pixel

Usage: python tools/demo.py [--threads N] [--variants V] [--reps R] [--input FILE]
"""
import argparse
import hashlib
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def exe(name):
    for p in (ROOT / "build" / name, ROOT / "build" / (name + ".exe")):
        if p.exists():
            return str(p)
    sys.exit(f"build/{name} not found - run 'make' first")


def step(n, title, cmd, env):
    print(f"\n=== Step {n}: {title} ===")
    print("$ " + " ".join(["build/" + Path(cmd[0]).name] + cmd[1:]), flush=True)
    if subprocess.run(cmd, cwd=ROOT, env=env).returncode != 0:
        sys.exit(f"Step {n} failed")


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--threads", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--variants", type=int, default=24)
    ap.add_argument("--reps", type=int, default=3)
    ap.add_argument("--input", default="inputs/large.ppm")
    a = ap.parse_args()
    env = {**os.environ, "REPS": str(a.reps)}
    v, src = str(a.variants), a.input

    step(1, f"sequential program, {src}, {v} variants (median of {a.reps})",
         [exe("seq_variants"), "run_out/demo_seq", v, src], env)
    step(2, "OpenMP tasks, 2 threads",
         [exe("omp_variants"), "run_out/demo", "2", v, src], env)
    step(3, f"OpenMP tasks, {a.threads} threads (same input)",
         [exe("omp_variants"), "run_out/demo", str(a.threads), v, src], env)

    print("\n=== Step 4: separate sequential program vs OpenMP outputs (SHA-256) ===")
    seq_dir, omp_dir = ROOT / "run_out" / "demo_seq", ROOT / "run_out" / "demo" / "omp"
    names = sorted(p.name for p in seq_dir.glob("out-*.ppm"))
    same = [n for n in names if (omp_dir / n).exists() and sha256(seq_dir / n) == sha256(omp_dir / n)]
    last = names[-1]
    print(f"  {sha256(seq_dir / last)}  run_out/demo_seq/{last}")
    print(f"  {sha256(omp_dir / last)}  run_out/demo/omp/{last}")
    print(f"  {len(same)}/{len(names)} output files identical")
    if len(same) != len(names):
        sys.exit("Step 4 failed: outputs differ")

    step(5, "dataset.json Project 4 cases, every pixel",
         [exe("check_app4"), "inputs/constant.ppm"], env)
    print("\nDemo finished: all steps passed.")


if __name__ == "__main__":
    main()
