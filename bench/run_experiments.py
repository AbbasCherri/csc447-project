"""Project 4 experiments: sequential vs OpenMP-task variant generation.

Runs build/omp_variants (which times its sequential pass and its task pass on the same
inputs, alternating, REPS times each, and reports MEDIANS), collects its RESULT lines and
writes:
  results/results.csv      one row per configuration
  results/results.md       system info + compact tables (paste into the report)
  results/time_vs_threads.png, results/speedup_vs_threads.png,
  results/speedup_vs_variants.png, results/throughput_vs_resolution.png

Experiments
  A threads    : 2 sources @1920x1080, 24 variants each, threads 1,2,4,6,8,10,12 (capped at cores)
  B variants   : 2 sources @1920x1080, 12..60 variants each, all cores
  C resolution : 2 sources at 640x480, 1024x768 (Creative Space large.png), 1280x720,
                 1920x1080, 2560x1440, 3840x2160; 12 variants each, all cores
  D samples    : all 8 Creative Space sample images, 12 variants each, all cores

Usage: python bench/run_experiments.py [--reps 7] [--max-threads N] [--quick]
"""
import argparse
import csv
import os
import platform
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RESULTS = ROOT / "results"
SAMPLES = ["constant", "impulse", "thin-horizontal", "thin-vertical", "odd-gradient",
           "small", "large", "checker"]
FIELDS = ["experiment", "label", "sources", "src_w", "src_h", "variants", "threads", "reps",
          "seq_ms", "par_ms", "speedup", "seq_tput", "par_tput", "status"]

SEQ_COLOR, PAR_COLOR, REF_COLOR = "#f47230", "#257de0", "#9c9c9c"


def exe(name):
    for p in (ROOT / "build" / name, ROOT / "build" / (name + ".exe")):
        if p.exists():
            return str(p)
    sys.exit(f"build/{name} not found - run 'make' first")


def synth(w, h):
    return [f"inputs/synth-{w}x{h}-1.ppm", f"inputs/synth-{w}x{h}-2.ppm"]


def run_config(experiment, label, inputs, variants, threads, reps):
    out = ROOT / "run_out" / "bench"
    cmd = [exe("omp_variants"), str(out), str(threads), str(variants)] + inputs
    r = subprocess.run(cmd, cwd=ROOT, env={**os.environ, "REPS": str(reps)},
                       capture_output=True, text=True)
    line = next((l for l in r.stdout.splitlines() if l.startswith("RESULT,")), None)
    if line is None:
        sys.exit(f"omp_variants failed for {label}:\n{r.stdout}\n{r.stderr}")
    v = line.split(",")[1:]
    row = dict(experiment=experiment, label=label, sources=int(v[0]), src_w=int(v[1]),
               src_h=int(v[2]), variants=int(v[3]), threads=int(v[4]), reps=int(v[5]),
               seq_ms=float(v[6]), par_ms=float(v[7]), speedup=float(v[8]),
               seq_tput=float(v[9]), par_tput=float(v[10]), status=v[11])
    print(f"  [{experiment}] {label:28s} threads={row['threads']:2d} variants={row['variants']:2d} "
          f"seq {row['seq_ms']:8.1f} ms  par {row['par_ms']:8.1f} ms  "
          f"speedup {row['speedup']:5.2f}x  {row['par_tput']:7.1f} var/s  {row['status']}",
          flush=True)
    return row


def system_info(threads):
    cpu = platform.processor()
    try:
        if platform.system() == "Windows":
            cpu = subprocess.run(["powershell", "-NoProfile", "-Command",
                                  "(Get-CimInstance Win32_Processor).Name"],
                                 capture_output=True, text=True).stdout.strip() or cpu
        elif Path("/proc/cpuinfo").exists():
            for l in Path("/proc/cpuinfo").read_text().splitlines():
                if l.startswith("model name"):
                    cpu = l.split(":", 1)[1].strip()
                    break
    except OSError:
        pass
    cc = subprocess.run(["gcc", "--version"], capture_output=True, text=True).stdout
    return {
        "CPU": cpu,
        "Logical cores": os.cpu_count(),
        "Max threads used": threads,
        "OS": platform.platform(),
        "Compiler": cc.splitlines()[0] if cc else "unknown",
        "Flags": "-std=c17 -O2 -ffp-contract=off -fopenmp",
    }


def legend_row(ax):
    """Legend as one row between the title and the plot, so it never covers data."""
    ax.legend(frameon=False, loc="lower left", bbox_to_anchor=(0, 1.0), ncol=3,
              borderaxespad=0.2, handlelength=2.2, fontsize=9)


def style(ax, title, xlabel, ylabel):
    ax.set_title(title, loc="left", fontsize=11, pad=24)
    ax.set_xlabel(xlabel)
    ax.set_ylabel(ylabel)
    ax.grid(True, color="#e6e6e6", linewidth=0.8)
    ax.set_axisbelow(True)
    for s in ("top", "right"):
        ax.spines[s].set_visible(False)
    for s in ("left", "bottom"):
        ax.spines[s].set_color("#9c9c9c")
    ax.tick_params(colors="#555555")
    ax.set_ylim(bottom=0, top=ax.get_ylim()[1] * 1.08)


def line(ax, x, y, color, label, dashed=False):
    ax.plot(x, y, color=color, linewidth=2, linestyle="--" if dashed else "-",
            marker=None if dashed else "o", markersize=7, markeredgecolor="white",
            markeredgewidth=1.5, label=label)
    if not dashed:  # direct label at the line end
        ax.annotate(label, (x[-1], y[-1]), xytext=(6, 0), textcoords="offset points",
                    va="center", fontsize=9, color="#333333")


def plots(rows):
    """Draws the 4 PNG plots. Returns False (and draws nothing) if matplotlib is missing,
    e.g. on a machine without Pillow; the CSV and markdown tables are still written."""
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print("matplotlib not installed: skipping plots (results.csv and results.md are written)")
        return False

    def save(fig, name):
        fig.tight_layout()
        fig.savefig(RESULTS / name, dpi=200)
        plt.close(fig)

    A = sorted((r for r in rows if r["experiment"] == "A"), key=lambda r: r["threads"])
    if A:
        t = [r["threads"] for r in A]
        fig, ax = plt.subplots(figsize=(6, 3.6))
        line(ax, t, [r["seq_ms"] / 1000 for r in A], SEQ_COLOR, "Sequential")
        line(ax, t, [r["par_ms"] / 1000 for r in A], PAR_COLOR, "OpenMP tasks")
        style(ax, f"Elapsed time vs threads ({A[0]['sources']}x{A[0]['src_w']}x{A[0]['src_h']}, "
                  f"{A[0]['variants']} variants/source)", "OpenMP threads", "Median time (s)")
        ax.set_xticks(t)
        legend_row(ax)
        ax.set_xlim(right=max(t) * 1.18)
        save(fig, "time_vs_threads.png")

        fig, ax = plt.subplots(figsize=(6, 3.6))
        line(ax, t, t, REF_COLOR, "Ideal (linear)", dashed=True)
        line(ax, t, [r["speedup"] for r in A], PAR_COLOR, "Measured")
        style(ax, "Speedup vs threads (median seq / median tasks)", "OpenMP threads", "Speedup (x)")
        ax.set_xticks(t)
        legend_row(ax)
        ax.set_xlim(right=max(t) * 1.15)
        save(fig, "speedup_vs_threads.png")

    B = sorted((r for r in rows if r["experiment"] == "B"), key=lambda r: r["variants"])
    if B:
        x = [r["variants"] for r in B]
        fig, ax = plt.subplots(figsize=(6, 3.6))
        line(ax, x, [r["speedup"] for r in B], PAR_COLOR, "Speedup")
        style(ax, f"Speedup vs variants per source ({B[0]['threads']} threads, "
                  f"2 x {B[0]['src_w']}x{B[0]['src_h']})", "Variants per source", "Speedup (x)")
        ax.set_title(ax.get_title(loc="left"), loc="left", fontsize=11, pad=8)
        ax.set_xticks(x)
        ax.set_xlim(right=max(x) * 1.12)
        save(fig, "speedup_vs_variants.png")

    C = sorted((r for r in rows if r["experiment"] == "C"), key=lambda r: r["src_w"] * r["src_h"])
    if C:
        mp = [r["src_w"] * r["src_h"] / 1e6 for r in C]
        fig, ax = plt.subplots(figsize=(6, 3.6))
        line(ax, mp, [r["seq_tput"] for r in C], SEQ_COLOR, "Sequential")
        line(ax, mp, [r["par_tput"] for r in C], PAR_COLOR, "OpenMP tasks")
        style(ax, f"Throughput vs source resolution ({C[0]['threads']} threads, "
                  f"{C[0]['variants']} variants/source)", "Source image size (megapixels)",
              "Variants per second")
        legend_row(ax)
        ax.set_xlim(right=max(mp) * 1.2)
        save(fig, "throughput_vs_resolution.png")
    return True


def markdown(rows, info):
    out = ["# Project 4 results (medians)", "", "## System", ""]
    out += [f"- **{k}:** {v}" for k, v in info.items()]
    titles = {"A": "A. Threads (strong scaling)", "B": "B. Variants per source",
              "C": "C. Source resolution", "D": "D. Creative Space sample set"}
    for exp, title in titles.items():
        sub = [r for r in rows if r["experiment"] == exp]
        if not sub:
            continue
        out += ["", f"## {title}", "",
                "| Workload | Threads | Outputs | Seq (s) | Tasks (s) | Speedup | Seq var/s | Tasks var/s | Check |",
                "|---|---:|---:|---:|---:|---:|---:|---:|---|"]
        for r in sub:
            out.append(f"| {r['label']} | {r['threads']} | {r['sources'] * r['variants']} | "
                       f"{r['seq_ms'] / 1000:.3f} | {r['par_ms'] / 1000:.3f} | {r['speedup']:.2f} | "
                       f"{r['seq_tput']:.1f} | {r['par_tput']:.1f} | {r['status']} |")
    out += ["", f"Each value is the median of {rows[0]['reps']} repetitions; the timer runs from "
            "before the first source is loaded until every variant is saved (task creation and "
            "taskwait included; verification, manifest writing and printing excluded)."]
    return "\n".join(out) + "\n"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--reps", type=int, default=7)
    ap.add_argument("--max-threads", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--quick", action="store_true", help="REPS=1, fewer points (smoke test)")
    ap.add_argument("--plot-only", action="store_true",
                    help="redraw plots and results.md from results/results.csv without running")
    a = ap.parse_args()
    if a.plot_only:
        with open(RESULTS / "results.csv", newline="") as f:
            rows = [{k: (v if k in ("experiment", "label", "status") else
                         float(v) if "." in v else int(v)) for k, v in r.items()}
                    for r in csv.DictReader(f)]
        P = max(r["threads"] for r in rows)
        (RESULTS / "results.md").write_text(markdown(rows, system_info(P)))
        plots(rows)
        print("Redrew results/results.md and plots from results/results.csv")
        return
    reps = 1 if a.quick else a.reps
    P = a.max_threads

    if not (ROOT / "inputs" / "synth-1920x1080-1.ppm").exists():
        subprocess.run([sys.executable, str(ROOT / "tools" / "prepare_inputs.py")], check=True)
    RESULTS.mkdir(exist_ok=True)

    thread_list = sorted({t for t in [1, 2, 4, 6, 8, 10, 12, 16, 24, 32] if t <= P} | {P})
    variant_list = [12, 24, 36, 48, 60]
    res_list = [(640, 480), (1024, 768), (1280, 720), (1920, 1080), (2560, 1440), (3840, 2160)]
    if a.quick:
        thread_list = sorted({1, 2, P})
        variant_list = [12, 60]
        res_list = [(640, 480), (1920, 1080)]

    rows = []
    print("Experiment A: threads")
    for t in thread_list:
        rows.append(run_config("A", "2 x 1920x1080, 24 var", synth(1920, 1080), 24, t, reps))
    print("Experiment B: variants per source")
    for nv in variant_list:
        rows.append(run_config("B", f"2 x 1920x1080, {nv} var", synth(1920, 1080), nv, P, reps))
    print("Experiment C: source resolution")
    for w, h in res_list:
        if (w, h) == (1024, 768):  # the Creative Space sample, used twice as two sources
            rows.append(run_config("C", "2 x 1024x768 (large.png)",
                                   ["inputs/large.ppm", "inputs/large.ppm"], 12, P, reps))
        else:
            rows.append(run_config("C", f"2 x {w}x{h}", synth(w, h), 12, P, reps))
    print("Experiment D: Creative Space samples")
    rows.append(run_config("D", "8 Creative Space samples", [f"inputs/{s}.ppm" for s in SAMPLES],
                           12, P, reps))

    with open(RESULTS / "results.csv", "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=FIELDS)
        w.writeheader()
        w.writerows(rows)
    info = system_info(P)
    md = markdown(rows, info)
    (RESULTS / "results.md").write_text(md)
    drew = plots(rows)
    print("\n" + md)
    print("Wrote results/results.csv, results/results.md" + (" and 4 plots" if drew else "")
          + " in results/")
    if any(r["status"] != "OK" for r in rows):
        sys.exit("Some configuration produced outputs that differ from sequential!")


if __name__ == "__main__":
    main()
