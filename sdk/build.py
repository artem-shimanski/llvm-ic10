#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Compiles a project of several chips to IC10, one program for each of them.

usage: build.py examples/mixer [--chip dosing] [-o folder]

A project is a folder with files in Swift or in C and C++. Its chips are

    struct Dosing: Chip { ... }        in Swift
    struct Dosing : Chip { ... };      in C++
    CHIP(dosing) { ... }               in C and C++

The main of the project (main.swift, main.c or main.cpp) is the simulation for
sim.py and does not get into the programs. A program is DIR/NAME.ic10, by default
in the folder of the project.

In C and C++ there is no linker for the chip. A program consists of the file with
the chip and of the files without any chip, so what two chips have in common
belongs into a header or into such a file. A class may be in a header, too.
"""
import argparse
import glob
import os
import re
import sys

import swiftc
from swiftc import Failed

INCLUDE = os.path.join(swiftc.ROOT, "include")
C, CPP, SWIFT = (".c",), (".cpp", ".cc", ".cxx"), (".swift",)
HEADER = (".h", ".hh", ".hpp")
NOT_CODE = re.compile(
    r'"(?:\\.|[^"\\\n])*"|//[^\n]*|/\*.*?\*/', re.S)
CHIPS = {
    SWIFT: [r"\bstruct\s+(\w+)\s*:[^{]*\bChip\b[^{]*\{",
            r"\bextension\s+(\w+)\s*:[^{]*\bChip\b[^{]*\{"],
    CPP: [r"\b(?:struct|class)\s+(\w+)\s*(?:final\s*)?:[^{;]*\bChip\b[^{;]*\{",
          r"\bCHIP\s*\(\s*(\w+)\s*\)\s*\{"],
    C: [r"\bCHIP\s*\(\s*(\w+)\s*\)\s*\{"],
}


def code(path):
    with open(path, encoding="utf-8") as f:
        return NOT_CODE.sub(" ", f.read())


def chips_in(path):
    """Names of the chips in a file. True for those that are functions."""
    text = code(path)
    ending = os.path.splitext(path)[1]
    patterns = next((p for kind, p in CHIPS.items() if ending in kind),
                    CHIPS[CPP])
    return {m[1]: "CHIP" in pattern for pattern in patterns
            for m in re.finditer(pattern, text)}


class Project:
    def __init__(self, folder):
        self.folder = os.path.abspath(folder)
        self.name = os.path.basename(self.folder)
        everything = sorted(glob.glob(os.path.join(
            glob.escape(self.folder), "*")))
        files = [p for p in everything if p.endswith(C + CPP + SWIFT)]
        headers = [] if any(p.endswith(SWIFT) for p in files) else \
            [p for p in everything if p.endswith(HEADER)]
        self.is_swift = any(p.endswith(SWIFT) for p in files)
        if self.is_swift and not all(p.endswith(SWIFT) for p in files):
            raise Failed(f"{folder} has files both in Swift and in C")
        is_main = lambda p: os.path.splitext(os.path.basename(p))[0] == "main"
        mains = [p for p in files if is_main(p)]
        if len(mains) > 1:
            raise Failed(f"{folder} has more than one main")
        self.main = mains[0] if mains else None
        self.sources = [p for p in files if not is_main(p)]
        self.chips = {}  # name: (file, is a function)
        for path in self.sources + headers:
            for name, is_function in chips_in(path).items():
                if path in headers:  # Its run may be in a source.
                    path = next((p for p in self.sources if re.search(
                        rf"\b{name}\s*::\s*run\s*\(", code(p))), path)
                if name in self.chips:
                    raise Failed(f"{folder} has two chips {name}")
                self.chips[name] = path, is_function
        if not self.chips:
            raise Failed(f"there are no chips in {folder}. A chip looks like " +
                         ("struct Dosing: Chip { ... }" if self.is_swift
                          else "CHIP(dosing) { ... }") +
                         (", and not in main" if self.main else ""))

    def compile(self, chip, out, clang=None, swift_compiler=None,
                unchecked=False, flags=(), fast_minmax=False):
        """Writes the program of one chip to the file `out`."""
        if chip not in self.chips:
            raise Failed(f"there is no chip {chip}, only " +
                         ", ".join(self.chips))
        build = os.path.join(swiftc.ROOT, "build", "project", self.name)
        os.makedirs(build, exist_ok=True)
        path, is_function = self.chips[chip]
        if self.is_swift:
            entry = os.path.join(build, "main.swift")
            with open(entry, "w", encoding="utf-8") as f:
                f.write(f"func run() {{\n  var chip = {chip}()\n  chip.run()\n}}\n"
                        "run()\n")
            swiftc.build_chip(self.sources + [entry], out, clang,
                              swift_compiler, unchecked, fast_minmax)
            return
        with_chips = {p for p, _ in self.chips.values()}
        files = [path] + [p for p in self.sources if p not in with_chips]
        is_cpp = not all(p.endswith(C) for p in files)
        entry = os.path.join(build, f"{chip}.cpp" if is_cpp else f"{chip}.c")
        with open(entry, "w", encoding="utf-8") as f:
            for p in files:
                f.write('#include "%s"\n' % p.replace("\\", "/"))
            body = f"{chip}();" if is_function else f"{chip} chip; chip.run();"
            f.write(f"int main() {{ {body} }}\n")
        swiftc.run([clang or swiftc.CLANG, "--target=ic10", "-Os", "-S",
                    "-g", "-mllvm", "-ic10-project",
                    *(swiftc.FAST_MINMAX if fast_minmax else ()),
                    "-I", INCLUDE, "-I", self.folder, *flags, entry, "-o", out])


def main(argv=None):
    ap = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("project")
    ap.add_argument("--chip", metavar="NAME", help="only this one, default: all")
    ap.add_argument("-o", metavar="DIR", help="folder for the programs, default: "
                    "the one of the project")
    ap.add_argument("--clang", help="default: bin/clang of a "
                    "release package or build/out/bin/clang")
    ap.add_argument("--swiftc")
    ap.add_argument("--unchecked", action="store_true", help="Swift: leave out "
                    "the tests for overflow and the like, which stop the chip")
    ap.add_argument("--fast-minmax", action="store_true", help="shorter code for "
                    "minimum and maximum, if no value there can be NaN")
    ap.add_argument("--flag", action="append", default=[], metavar="FLAG",
                    help="C and C++: one more flag for clang, such as "
                    "--flag=-ffinite-math-only")
    args = ap.parse_args(argv)
    try:
        project = Project(args.project)
        folder = args.o or project.folder
        os.makedirs(folder, exist_ok=True)
        for chip in [args.chip] if args.chip else project.chips:
            out = os.path.join(folder, chip + ".ic10")
            project.compile(chip, out, args.clang, args.swiftc, args.unchecked,
                            args.flag, args.fast_minmax)
            with open(out) as f:
                text = f.read()
            # The editor counts a line break as two characters.
            print(f"{text.count(chr(10)):4} of 128 lines, "
                  f"{len(text) + text.count(chr(10)):5} of 4096 bytes  {out}")
    except Failed as e:
        return f"build.py: {e}"
    return 0


if __name__ == "__main__":
    sys.exit(main())
