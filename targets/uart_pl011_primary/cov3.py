#!/usr/bin/env python3
"""Driver-file line/branch coverage for each harness under a results folder.
Usage: python3 cov3.py <results folder, e.g. output or output/openrouter_...>"""
import glob, json, os, shutil, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = Path(sys.argv[1]).resolve()

def tool(name):
    for n in [name] + [f"{name}-{v}" for v in range(21, 13, -1)]:
        if shutil.which(n):
            return n
    sys.exit(f"{name} not found")

PROFDATA, COV = tool("llvm-profdata"), tool("llvm-cov")

for t in ("pl011_poll_in", "pl011_poll_out", "pl011_isr"):
    w = Path(tempfile.mkdtemp())
    (w / "corpus").mkdir()
    exe = str(w / t)
    build = subprocess.run(
        ["clang++", "-g", "-fsanitize=fuzzer,address", "-fprofile-instr-generate", "-fcoverage-mapping",
         f"-I{HERE}", f"-I{HERE}/../../harnesses/include_isolated",
         str(ROOT / t / f"fuzz_{t}.cpp"), str(HERE / f"{t}.c"), "-o", exe], capture_output=True, text=True)
    if build.returncode:
        print(t, "BUILD_FAILED")
        continue
    def run(args, prof):
        try:
            return subprocess.run([exe] + args, env={**os.environ, "LLVM_PROFILE_FILE": str(w / prof)},
                                  capture_output=True, timeout=600).returncode
        except subprocess.TimeoutExpired:
            return "wall-timeout"
    rc = run(["-runs=300000", "-seed=1", "-max_len=512", "-timeout=5", f"-artifact_prefix={w}/", str(w / "corpus")], "fuzz.profraw")
    run(["-runs=0", "-timeout=5", f"-artifact_prefix={w}/", str(w / "corpus")], "replay.profraw")
    raws = [p for p in glob.glob(str(w / "*.profraw")) if os.path.getsize(p)]
    if not raws:
        print(t, "NO_PROFILE", "fuzz_exit", rc)
        continue
    subprocess.run([PROFDATA, "merge", *raws, "-o", str(w / "m.profdata")], check=True)
    out = subprocess.run([COV, "export", exe, f"-instr-profile={w}/m.profdata", str(HERE / f"{t}.c"), "-summary-only"],
                         capture_output=True, text=True, check=True).stdout
    s = json.loads(out)["data"][0]["totals"]
    print(t, "lines", f"{s['lines']['covered']}/{s['lines']['count']}",
          "branches", f"{s['branches']['covered']}/{s['branches']['count']}", "fuzz_exit", rc)
