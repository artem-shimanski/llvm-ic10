#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Compiles a program in Swift to IC10.

usage: swiftc.py examples/swift/thermostat.swift [-o thermostat.ic10]

An unmodified Swift compiler makes LLVM IR for a 32-bit chip without an
operating system (Embedded Swift), and clang with the IC10 target makes IC10 of
that. Needs a toolchain from swift.org: the one in Xcode has no Embedded Swift
for such chips. It is taken from --swiftc, $SWIFTC or PATH.
"""
import argparse
import glob
import os
import shlex
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MODULE = os.path.join(ROOT, "sdk", "swift")
# In a release package and in a build of the repository.
CLANG = os.path.join(ROOT, "bin", "clang")
if not shutil.which(CLANG):
    CLANG = os.path.join(ROOT, "build", "out", "bin", "clang")
# Int has 32 bits and nothing depends on the instruction set.
BORROWED_TARGET = "riscv32-none-none-eabi"


class Failed(Exception):
    pass


def run(cmd):
    try:
        if subprocess.run(cmd).returncode:
            raise Failed(f"{os.path.basename(cmd[0])} has failed")
    except OSError as e:
        raise Failed(f"cannot run {cmd[0]}: {e.strerror}")


def compiler(swiftc=None):
    return shlex.split(swiftc or os.environ.get("SWIFTC", "swiftc"))


def build_module(cmd, out, extra=()):
    """Compiles the module IC10 into the directory `out`."""
    os.makedirs(out, exist_ok=True)
    run(cmd + ["-parse-as-library", "-module-name", "IC10", "-emit-module",
               "-emit-module-path", os.path.join(out, "IC10.swiftmodule"),
               *extra] + sorted(glob.glob(os.path.join(MODULE, "*.swift"))))


def build_native(program, out, swiftc=None):
    """Objects for the simulator, in the directory `out`. The entry of the
    program becomes `ic10_main`."""
    cmd = compiler(swiftc) + ["-g", "-Onone", "-wmo", "-I", MODULE]
    library = os.path.join(out, "devices.o")
    build_module(cmd, out, ["-emit-object", "-o", library])
    obj = os.path.join(out, "program.o")
    run(cmd + ["-I", out, "-module-name", "Program", "-emit-object",
               "-Xfrontend", "-entry-point-function-name",
               "-Xfrontend", "ic10_main", program, "-o", obj])
    return [obj, library]


def build_chip(program, out, clang=None, swiftc=None, unchecked=False):
    """Writes the IC10 program to the file `out`."""
    build = os.path.join(ROOT, "build", "swift-chip")
    cmd = compiler(swiftc) + [
        "-target", BORROWED_TARGET, "-enable-experimental-feature", "Embedded",
        "-wmo", "-Ounchecked" if unchecked else "-Osize",
        "-gline-tables-only", "-D", "IC10", "-I", MODULE]
    build_module(cmd, build)
    ir = os.path.join(build, "program.ll")
    # Before LLVM's optimizer: that has to know the real target.
    run(cmd + ["-I", build, "-module-name", "Program", "-emit-irgen", program,
               "-o", ir])
    run([clang or CLANG, "--target=ic10", "-Os", "-S", "-Wno-override-module",
         "-x", "ir", ir, "-o", out])


def main():
    ap = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("program")
    ap.add_argument("-o", metavar="IC10", help="default: next to the program")
    ap.add_argument("--swiftc")
    ap.add_argument("--clang", help="default: bin/clang of a "
                    "release package or build/out/bin/clang")
    ap.add_argument("--unchecked", action="store_true", help="leave out the "
                    "tests for overflow and the like, which stop the chip")
    args = ap.parse_args()
    out = args.o or os.path.splitext(args.program)[0] + ".ic10"
    try:
        build_chip(args.program, out, args.clang, args.swiftc, args.unchecked)
    except Failed as e:
        sys.exit(f"swiftc.py: {e}")


if __name__ == "__main__":
    main()
