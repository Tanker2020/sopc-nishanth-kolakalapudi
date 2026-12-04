#!/usr/bin/env python3
"""Deliverable 5 benchmark runner (REQUIREMENTS5 D5-R15).

Builds every kernel in bench/kernels/ in five builds and writes
bench/results.md:

  none  topc -do              no optimization
  std   topc --no-sop-opt     LLVM's standard O2 pipeline
  t1    topc --no-sop-hoist   O2 + T1 only   (ablation)
  t2    topc --no-sop-bce     O2 + T2 only   (ablation)
  sop   topc                  O2 + T1 + T2   (the default)

For each kernel and build it reports the median wall-clock time of several
runs (after one warm-up run, with the builds interleaved within each round
so that a slow period affects every build alike), the spread of those runs, the index checks executed (a --count-checks build of the same
configuration), and the vector instructions in the optimized IR. It also
checks that every build prints the same output and exits the same way.

The IR is turned into machine code with `llc -O2` for every build. llc runs
no IR optimization pipeline, only code generation, so the builds still
differ only in what topc did;
the default clang link step (-O0 code generation) would mostly measure
register allocation instead.

  TOPCLANG=/path/to/clang bench/run.py            full run (a few minutes)
  TOPCLANG=/path/to/clang bench/run.py --quick    one short run per build,
                                                  outputs compared only
"""
import argparse
import os
import platform
import re
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
TOPC = Path(os.environ.get("TOPC", ROOT / "build" / "src" / "topc"))
RTLIB = ROOT / "build" / "rtlib" / "top_rtlib.bc"
CLANG = os.environ.get("TOPCLANG", "")
LLC = os.environ.get("LLC", str(Path(CLANG).with_name("llc")) if CLANG else "llc")

BUILDS = {
    "none": ["-do"],
    "std": ["--no-sop-opt"],
    "t1": ["--no-sop-hoist"],
    "t2": ["--no-sop-bce"],
    "sop": [],
}


def run(cmd, timeout=600, **kw):
    return subprocess.run([str(c) for c in cmd], capture_output=True, text=True,
                          timeout=timeout, **kw)


def sysroot():
    if sys.platform != "darwin":
        return []
    sdk = run(["xcrun", "--show-sdk-path"]).stdout.strip()
    return ["-isysroot", sdk] if sdk else []


def build(src: Path, flags, out: Path):
    """topc -> bitcode -> llc -O2 -> link. Returns the executable."""
    bc, obj = out.with_suffix(".bc"), out.with_suffix(".o")
    for cmd in ([TOPC, *flags, src, "-o", bc],
                [LLC, "-O2", "-filetype=obj", bc, "-o", obj],
                [CLANG, *sysroot(), obj, RTLIB, "-o", out]):
        r = run(cmd)
        if r.returncode != 0:
            sys.exit(f"failed: {' '.join(map(str, cmd))}\n{r.stderr}")
    return out


def vector_instructions(src: Path, flags, scratch: Path) -> int:
    ll = scratch / "v.ll"
    run([TOPC, "--asm", *flags, src, "-o", ll])
    # Instructions only (values and stores), not declarations or metadata.
    return sum(1 for line in ll.read_text().splitlines()
               if re.search(r"<\d+ x i64>", line) and line.startswith("  "))


def checks_executed(src: Path, flags, args, scratch: Path) -> int:
    exe = build(src, [*flags, "--count-checks"], scratch / "count")
    r = run([exe, *args])
    m = re.search(r"bounds checks executed: (\d+)", r.stderr)
    return int(m.group(1)) if m else -1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--quick", action="store_true", help="one short run per build")
    ap.add_argument("--n", type=int, default=4096, help="sequence length")
    ap.add_argument("--reps", type=int, default=20000, help="kernel repetitions")
    ap.add_argument("--runs", type=int, default=5, help="timed runs per build")
    args = ap.parse_args()
    if not CLANG:
        sys.exit("error: TOPCLANG must be set")
    if args.quick:
        args.n, args.reps, args.runs = 64, 3, 1

    kernels = sorted((HERE / "kernels").glob("*.top"))
    rows, failures = [], 0
    with tempfile.TemporaryDirectory() as tmp:
        scratch = Path(tmp)
        for src in kernels:
            prog_args = [str(args.n), str(args.reps)]
            exes = {name: build(src, flags, scratch / f"{src.stem}-{name}")
                    for name, flags in BUILDS.items()}
            # Every build must print what the unoptimized build prints, and
            # that build must succeed. This run doubles as the warm-up.
            results = {name: run([exe, *prog_args]) for name, exe in exes.items()}
            reference = results["none"]
            if reference.returncode != 0:
                failures += 1
                print(f"FAILED {src.stem} [none]: exit {reference.returncode}")
            for name, r in results.items():
                if (r.stdout, r.returncode) != (reference.stdout, reference.returncode):
                    failures += 1
                    print(f"MISMATCH {src.stem} [{name}]: exit {r.returncode}")
            if args.quick:
                print(f"ok {src.stem}" if failures == 0 else f"checked {src.stem}")
                continue
            times = {name: [] for name in exes}
            for _ in range(args.runs):
                for name, exe in exes.items():
                    t0 = time.perf_counter()
                    run([exe, *prog_args])
                    times[name].append(time.perf_counter() - t0)
            for name, flags in BUILDS.items():
                ts = times[name]
                rows.append((src.stem, name, statistics.median(ts),
                             max(ts) - min(ts),
                             checks_executed(src, flags, prog_args, scratch),
                             vector_instructions(src, flags, scratch)))
                print(f"{src.stem:8} {name:4} {rows[-1][2] * 1000:9.1f} ms "
                      f"(spread {rows[-1][3] * 1000:.1f}) checks={rows[-1][4]} "
                      f"vector={rows[-1][5]}", flush=True)

    if args.quick:
        print("all builds agree" if failures == 0 else f"{failures} mismatches")
        return 1 if failures else 0

    if failures:
        print(f"{failures} failures; results.md not written")
        return 1
    std = {k: t for k, b, t, *_ in rows if b == "std"}
    none = {k: t for k, b, t, *_ in rows if b == "none"}
    llvm = run([LLC, "--version"]).stdout
    version = re.search(r"LLVM version [\d.]+", llvm)
    lines = [
        "# Benchmark results",
        "",
        f"Generated by `bench/run.py` on {platform.machine()} "
        f"({platform.platform(terse=True)}, {version.group(0) if version else 'LLVM'}): "
        f"n = {args.n}, reps = {args.reps}, median of {args.runs} interleaved runs "
        f"after a warm-up, `llc -O2` code generation.",
        "Spread is the slowest run minus the fastest. "
        "`t1` and `t2` are ablations: the default build with only one transformation. "
        "These builds skip `bin/build.sh`'s link step, which generates code at `-O0`.",
        "",
        "| Kernel | Build | Time (ms) | Spread (ms) | vs `none` | vs `std` | Checks executed | Vector instructions |",
        "| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for kernel, b, t, spread, checks, vec in rows:
        lines.append(f"| {kernel} | {b} | {t * 1000:.1f} | {spread * 1000:.1f} "
                     f"| {none[kernel] / t:.2f}x | {std[kernel] / t:.2f}x "
                     f"| {checks:,} | {vec} |")
    (HERE / "results.md").write_text("\n".join(lines) + "\n")
    print(f"wrote {HERE / 'results.md'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
