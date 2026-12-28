#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Builds an IC10 program for this machine and runs it on virtual devices.

usage: sim.py examples/thermostat.c [--ticks 1000] [--chip examples/thermostat.ic10]

The SIMULATION block of the program, if there is one, plays the world around
the chip. With --chip or --clang the same block then drives the compiled program
in the IC10 emulator. --scenarios takes several cases from a separate file.

Programs in Swift need swiftc: from $SWIFTC or PATH.
"""
import argparse
import os
import shlex
import subprocess
import sys

import swiftc

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FLAGS = ["-g", "-O0", "-ffp-contract=off", "-fsigned-char",
         "-I", os.path.join(ROOT, "include")]
CPP = (".cpp", ".cc", ".cxx")
SWIFT = ".swift"


def compiler(cpp):
    return shlex.split(os.environ.get("CXX", "c++") if cpp
                       else os.environ.get("CC", "cc"))


def build(program, scenarios, out):
    """Compiles everything into the executable `out`. `scenarios` may be None."""
    os.makedirs(os.path.dirname(out), exist_ok=True)
    chip = os.path.join(ROOT, "sdk", "chip.py")
    quote = lambda s: '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'
    sources = {
        os.path.join(ROOT, "sdk", "runtime.c"): (
            "runtime", [f"-DIC10_CHIP={quote(chip)}",
                        f"-DIC10_PYTHON={quote(sys.executable)}"]),
    }
    if not program.endswith(SWIFT):
        sources[program] = ("program", [])
    if scenarios:
        sources[scenarios] = ("scenarios", [])
    objects = []
    for source, (part, extra) in sources.items():
        obj = f"{out}.{part}.o"
        cmd = compiler(source.endswith(CPP)) + FLAGS + extra
        if subprocess.run(cmd + ["-c", source, "-o", obj]).returncode:
            sys.exit(f"sim.py: {source} does not compile")
        objects.append(obj)
    link = compiler(any(s.endswith(CPP) for s in sources))
    if program.endswith(SWIFT):
        link = swiftc.compiler()
        try:
            objects += swiftc.build_native(program, f"{out}.swift")
        except swiftc.Failed as e:
            sys.exit(f"sim.py: {program} does not compile: {e}")
    if subprocess.run(link + objects +
                      ["-o", out, "-lm", "-lpthread"]).returncode:
        sys.exit("sim.py: linking failed")


def compile_chip(program, out, clang):
    """Returns whether it worked."""
    if program.endswith(SWIFT):
        try:
            swiftc.build_chip(program, out, clang)
            return True
        except swiftc.Failed:
            return False
    return not subprocess.run(
        [clang, "--target=ic10", "-Os", "-S", "-I",
         os.path.join(ROOT, "include"), program, "-o", out]).returncode


def main():
    ap = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("program")
    ap.add_argument("names", nargs="*", help="scenarios to run, default: all")
    ap.add_argument("--scenarios", metavar="FILE", help="file with SCENARIO blocks "
                    "to run instead of SIMULATION")
    ap.add_argument("--ticks", type=int, default=200, help="length of a run "
                    "without scenarios, default: 200 (100 s)")
    ap.add_argument("--chip", metavar="IC10", help="compiled program to run too")
    ap.add_argument("--clang", help="clang with the IC10 target: compile the "
                    "program with -Os and run the result too")
    ap.add_argument("--trace", action="store_true", help="print every "
                    "device write, not only changes")
    ap.add_argument("--build-only", action="store_true")
    args = ap.parse_args()

    if args.names and not args.scenarios:
        ap.error("names of scenarios need --scenarios")
    stem = os.path.splitext(os.path.basename(args.program))[0]
    exe = os.path.join(ROOT, "build", "sim", stem)
    build(args.program, args.scenarios, exe)
    chip = args.chip
    if args.clang:
        chip = exe + ".ic10"
        if not compile_chip(args.program, chip, args.clang):
            sys.exit(f"sim.py: {args.program} does not compile for IC10")
    if args.build_only:
        print(exe)
        return
    options = (["--trace"] if args.trace else []) + \
        ["--ticks", str(args.ticks)] + args.names
    print("native:", flush=True)
    failed = subprocess.run([exe] + options).returncode
    if chip:
        print(f"{chip}:", flush=True)
        failed |= subprocess.run([exe, "--chip", chip] + options).returncode
    sys.exit(failed != 0)


if __name__ == "__main__":
    main()
