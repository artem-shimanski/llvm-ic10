#!/usr/bin/env python3
"""Compiles tests/run/* for IC10 and for this machine and compares results.

usage: run.py --clang build/bin/clang [--host-cc clang --host-cxx clang++] [name ...]
"""
import argparse
import math
import os
import random
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ic10emu import Chip, Fault

HERE = os.path.dirname(os.path.abspath(__file__))
LEVELS = ["-O0", "-O1", "-O2", "-Os", "-Oz"]

INTS = [0, 1, -1, 2, 5, 7, -8, 31, 100, 255, 256, 32767, -32768, 65536,
        2147483647, -2147483648, 1234567890, -987654321]
REALS = [0.0, 1.0, -1.0, 0.5, 2.5, -2.5, 3.7, -1e10, 1e-9, 100.25, 273.15,
         math.inf, -math.inf, math.nan]


def vectors(count):
    rng = random.Random(1)
    for i in range(count):
        if i % 3 == 2:
            ints = [rng.randint(-2**31, 2**31 - 1) for _ in range(2)]
            reals = [rng.uniform(-1000, 1000) for _ in range(2)]
        else:
            ints = [rng.choice(INTS) for _ in range(2)]
            reals = [rng.choice(REALS) for _ in range(2)]
        yield [float(x) for x in ints + reals]


def same(a, b):
    if a != a or b != b:
        return a != a and b != b
    return a == b or abs(a - b) <= 1e-13 * max(abs(a), abs(b))


def options(name):
    """What a test asks for in a comment of its own: more flags for the chip and
    instructions that must be in the program at -Os."""
    with open(os.path.join(HERE, "run", name)) as f:
        text = f.read()
    return [w[1].split() if (w := re.search(rf"^/\* {key}: (.*) \*/$", text, re.M))
            else [] for key in ("flags", "instructions")]


def check(args, name, level, expected, inputs, tmp):
    src = os.path.join(HERE, "run", name)
    out = os.path.join(tmp, f"{name}{level}.ic10")
    flags, instructions = options(name)
    p = subprocess.run([args.clang, "--target=ic10", level, *flags, "-S", "-o",
                        out, "-I", HERE, src], capture_output=True, text=True)
    if p.returncode:
        return f"does not compile\n{p.stderr[-1500:]}"
    text = open(out).read()
    lines = text.count("\n")
    if level == "-Os":
        used = {line.split()[0] for line in text.splitlines()}
        for word in instructions:
            if (word.lstrip("!") in used) == word.startswith("!"):
                return f"instructions: expected {word}\n{text}"
    for want, vec in zip(expected, inputs):
        ports = {f"d{i}": {"Setting": x} for i, x in enumerate(vec)}
        try:
            got = [v for _, _, v in Chip(text, ports).run()]
        except Fault as e:
            return f"{lines} lines, input {vec}: {e}"
        if len(got) != len(want):
            return f"{lines} lines, input {vec}: {len(got)} results, not {len(want)}"
        for i, (g, w) in enumerate(zip(got, want)):
            if not same(g, w):
                return f"{lines} lines, input {vec}: result {i} is {g}, not {w}"
    return lines


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--clang", required=True)
    ap.add_argument("--host-cc", default="cc")
    ap.add_argument("--host-cxx", default="c++")
    ap.add_argument("--vectors", type=int, default=60)
    ap.add_argument("names", nargs="*")
    args = ap.parse_args()
    names = args.names or sorted(os.listdir(os.path.join(HERE, "run")))
    inputs = list(vectors(args.vectors))
    failed = total = 0
    with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor() as pool:
        for name in names:
            exe = os.path.join(tmp, name + ".host")
            host = args.host_cxx if name.endswith(".cpp") else args.host_cc
            subprocess.run([host, "-O1", "-ffp-contract=off", "-w", "-fsigned-char",
                            "-I", HERE, "-o", exe,
                            os.path.join(HERE, "run", name), "-lm"],
                           check=True)
            # One process per vector: tests may change globals.
            expected = []
            for vec in inputs:
                text = subprocess.run([exe] + [repr(x) for x in vec],
                                      capture_output=True, text=True,
                                      check=True).stdout
                expected.append([float(x) if x in ("nan", "-nan", "inf", "-inf")
                                 else float.fromhex(x)
                                 for x in text.split()[:-1]])
            jobs = {lv: pool.submit(check, args, name, lv, expected, inputs, tmp)
                    for lv in LEVELS}
            sizes = []
            for level, job in jobs.items():
                total += 1
                result = job.result()
                if isinstance(result, int):
                    sizes.append(f"{level} {result}")
                else:
                    failed += 1
                    print(f"FAIL {name} {level}: {result}")
            print(f"{name}: lines {', '.join(sizes)}", flush=True)
    print(f"{total - failed} of {total} passed")
    sys.exit(failed != 0)


if __name__ == "__main__":
    main()
