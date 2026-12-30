#!/usr/bin/env python3
"""Tests of the SDK: scenarios must pass natively and in the emulator with the
same device writes, and broken programs must be reported.

usage: sdk.py [--clang build/out/bin/clang]

Without --clang the compiled programs next to the sources are used. Programs in
Swift are tested if there is a compiler: $SWIFTC or swiftc in PATH.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "sdk"))
import build
import sim
import swiftc

SAME = [("examples/thermostat.c", "tests/sdk/thermostat.sim.c"),
        ("examples/solar.c", "tests/sdk/solar.sim.c"),
        # Without scenarios: the SIMULATION block, or none in average.cpp.
        ("examples/thermostat.c", None),
        ("examples/solar.c", None),
        ("examples/average.cpp", None),
        ("examples/average.cpp", "tests/sdk/average.sim.cpp"),
        ("tests/sdk/macros.c", "tests/sdk/macros.sim.c"),
        ("tests/sdk/functions.c", "tests/sdk/macros.sim.c"),
        ("tests/sdk/run_time.c", None),
        ("tests/sdk/ports.c", None)]
SWIFT = [("examples/swift/thermostat.swift", "tests/sdk/thermostat.sim.c"),
         ("examples/swift/thermostat.swift", None),
         ("tests/sdk/devices.swift", "tests/sdk/macros.sim.c"),
         ("tests/sdk/enums.swift", None),
         ("tests/sdk/values.swift", None)]
# Folders with several chips.
PROJECTS = ["examples/mixer", "tests/sdk/chips/cpp"]
SWIFT_PROJECTS = ["examples/swift/mixer", "tests/sdk/chips/swift"]
C_CHIP = "CHIP(a) { for (;;) { yield(); %s } }\n"
SWIFT_CHIP = ("struct A: Chip {\n  %s\n  mutating func run() "
              "{ while true { yield(); %s } }\n}\n")
# Files of projects that must not compile for the chip, and with True not even
# for the simulator.
BAD_PROJECTS = [
    ("a.c", "static int n;\n" + C_CHIP % "store(d0, On, ++n);",
     "a.c:2: variable 'n' keeps its value outside of a chip", False),
    ("a.c", C_CHIP % "static double n; n += 1; store(d0, On, n);",
     "variable 'n' keeps its value outside of a chip", False),
    ("a.c", "static double n[2] = {1, 2};\nstatic void f(double *x) { *x = 3; }\n"
     + C_CHIP % "f(&n[1]); store(d0, On, n[(int)load(d0, On)]);",
     "variable 'n' keeps its value outside of a chip", False),
    ("a.c", "typedef struct { double *p; } P;\n" +
     C_CHIP % "P p = {0}; publish(p);", "cannot contain a pointer", False),
    ("a.c", C_CHIP % "int i = 1; double x = 1; publish(i); publish(x);",
     "values of one type only", False),
    ("a.c", "int f(void) { return 1; }\n", "there are no chips in", True),
    ("A.swift", "var n = 0.0\n" + SWIFT_CHIP % ("", "n += 1; d0.setting = n"),
     "var 'n' is not concurrency-safe", True),
    ("A.swift", SWIFT_CHIP % ("static var n = 0.0", "d0.setting = A.n"),
     "static property 'n' is not concurrency-safe", True),
    ("A.swift", SWIFT_CHIP % ("struct Output { var x: Double? }",
                              "publish(Output(x: d0.setting))"),
     "cannot contain an optional", False),
    ("A.swift", SWIFT_CHIP % ("let pump = Device(\"Pump\", named: \"A\")",
                              "pump.slot(0).lock = true"),
     "a device that is chosen by name does not support", False),
]
# The same, but these are fine.
GOOD_PROJECTS = [
    ("a.c", "static double n[2] = {1, 2};\nstatic int other;\n"
     "int unused(void) { return ++other; }\n" +
     C_CHIP % "store(d0, On, n[(int)load(d0, On)]);"),
    ("A.swift", "let n = 2.0\n" + SWIFT_CHIP % ("", "d0.setting = n")),
]
# Programs that must not compile for the chip.
REJECTED = [("while true { yield(); d1.setting = d0[d2.on ? .on : .mode] }",
             "bad.swift:2:"),
            ("yield()\nDevice(port: 7).on = true", "there is no port 7"),
            ("final class A { var x = 1.0 }\nlet a = A()\n"
             "while true { yield(); a.x += d0.setting; d1.setting = a.x }",
             "needs a heap"),
            ("while true { yield(); d1.on = d0.setting.sign == .minus }",
             "the bits of a floating-point value")]
CHIP_FAULTS = [("l r0 d0 Temperature", "nothing is connected to d0"),
               ("l r0 d1 Temprature", "cannot read Temprature"),
               ("hcf", "unknown instruction hcf"),
               ("yield\n" * 129, "the chip takes 128")]
NATIVE_FAULTS = {1: "bad.c:6: nothing is connected to d0",
                 2: "bad.c:8: cannot read Temprature",
                 3: "an endless loop?",
                 5: "works only on the chip"}

BLOCK_FAULTS = {1: "are for the program", 2: "check failed: calls < 3",
                3: "sim_tick and sim_run are for SCENARIO",
                4: "nothing is connected to d2"}

failed = 0


def report(name, problem):
    global failed
    failed += bool(problem)
    print(f"FAIL {name}: {problem}" if problem else f"ok   {name}", flush=True)


def run(*cmd):
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       text=True)
    return p.returncode, p.stdout


def writes(text):
    return [l for l in text.splitlines() if l.startswith("  tick")]


def compare(native, chip):
    if native[0]:
        return "native:\n" + native[1][-1500:]
    if chip[0]:
        return "emulator:\n" + chip[1][-1500:]
    a, b = writes(native[1]), writes(chip[1])
    if not a:
        return "no writes"
    for x, y in zip(a, b):
        if x != y:
            return f"native `{x}`, emulator `{y}`"
    return f"{len(a)} and {len(b)} writes" if len(a) != len(b) else None


def must_say(result, text):
    if not result[0]:
        return "passed, but must fail"
    return None if text in result[1] else f"no `{text}` in:\n{result[1]}"


def test_projects(tmp, clang, has_swift):
    for name in PROJECTS + (SWIFT_PROJECTS if has_swift else []):
        folder = os.path.join(ROOT, name)
        exe = os.path.join(tmp, "project")
        try:
            project = build.Project(folder)
            sim.build_project(project, exe)
            chips = []
            for chip in project.chips:
                program = os.path.join(folder, chip + ".ic10")
                if clang:
                    program = os.path.join(tmp, chip + ".ic10")
                    project.compile(chip, program, clang)
                chips += ["--chip", f"{chip}={program}"]
        except swiftc.Failed as e:
            report(name, str(e))
            continue
        report(name, compare(run(exe, "--trace"), run(exe, "--trace", *chips)))

    builder = os.path.join(ROOT, "sdk", "build.py")
    for i, (file, text, *bad) in enumerate(BAD_PROJECTS + GOOD_PROJECTS):
        is_swift = file.endswith(".swift")
        if not clang or (is_swift and not has_swift):
            continue
        folder = os.path.join(tmp, f"files{i}")
        os.mkdir(folder)
        with open(os.path.join(folder, file), "w") as f:
            f.write(("import IC10\n" if is_swift else '#include "ic10.h"\n') +
                    text)
        result = run(sys.executable, builder, folder, "--clang", clang)
        if not bad:
            report(f"project {i}: {file}", result[1] if result[0] else None)
            continue
        message, everywhere = bad
        report(f"project: {message}", must_say(result, message))
        if everywhere:
            with open(os.path.join(folder, "main" + os.path.splitext(file)[1]),
                      "w") as f:
                f.write("import IC10\n" if is_swift
                        else "int main(void) { return 0; }\n")
            report(f"simulated project: {message}", must_say(
                run(sys.executable, os.path.join(ROOT, "sdk", "sim.py"), folder),
                message))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--clang")
    args = ap.parse_args()
    path = lambda p: os.path.join(ROOT, p)
    has_swift = shutil.which(swiftc.compiler()[0])
    if not has_swift:
        print("skip Swift: no swiftc, set SWIFTC")
    with tempfile.TemporaryDirectory() as tmp:
        for program, scenarios in SAME + (SWIFT if has_swift else []):
            exe = os.path.join(tmp, "same")
            sim.build(path(program), scenarios and path(scenarios), exe)
            name = f"{program}, {scenarios or 'no scenarios'}"
            chip = os.path.splitext(path(program))[0] + ".ic10"
            if args.clang:
                chip = exe + ".ic10"
                if not sim.compile_chip(path(program), chip, args.clang):
                    report(name, "does not compile")
                    continue
            report(name, compare(run(exe, "--trace"),
                                 run(exe, "--trace", "--chip", chip)))

        test_projects(tmp, args.clang, has_swift)

        for text, message in REJECTED if has_swift and args.clang else []:
            program = os.path.join(tmp, "bad.swift")
            with open(program, "w") as f:
                f.write(f"import IC10\n{text}\n")
            report(f"Swift: {message}",
                   must_say(run(sys.executable, path("sdk/swiftc.py"), program,
                                "--clang", args.clang), message))

        # The world must not get into the program for the chip.
        asm = os.path.join(tmp, "block.s")
        # A host compiler knows no IC10 assembly, and gcc -O0 keeps unused
        # functions, unlike clang.
        cc = [args.clang, "--target=ic10", "-O0"] if args.clang else \
            sim.compiler(False) + ["-D__ic10__", "-DNO_MAIN", "-O1"]
        code, text = run(*cc, "-Wall", "-Werror", "-S", "-I",
                         path("include"), path("tests/sdk/block.c"), "-o", asm)
        if not code:
            with open(asm) as f:
                text = f.read()
            code = any(w in text for w in ("sim_", "level", "Tank"))
        report("SIMULATION is not in the chip program", text if code else None)

        flags = list(sim.FLAGS)
        for case in range(1, 6):
            sim.FLAGS[:] = flags + [f"-DCASE={case}", "-DNATIVE_CPU_SECONDS=1"]
            exe = os.path.join(tmp, f"bad{case}")
            sim.build(path("tests/sdk/bad.c"), path("tests/sdk/bad.sim.c"), exe)
            result = run(exe)
            if case == 4:  # legal, but loses the rest of the tick
                report("poll without yield",
                       result[1] if result[0] or "128 device" not in result[1]
                       else None)
            else:
                report(f"native fault {case}",
                       must_say(result, NATIVE_FAULTS[case]))
        for case, message in BLOCK_FAULTS.items():
            sim.FLAGS[:] = flags + [f"-DCASE={case}"]
            block = os.path.join(tmp, f"block{case}")
            sim.build(path("tests/sdk/block.c"), None, block)
            report(f"block fault: {message}", must_say(run(block), message))
        for text, message in CHIP_FAULTS:
            chip = os.path.join(tmp, "bad.ic10")
            with open(chip, "w") as f:
                f.write(text + "\n")
            report(f"chip fault: {message}",
                   must_say(run(exe, "--chip", chip), message))
        with open(chip, "w") as f:
            f.write("l r0 db On\nbeqz r0 0\ns db Setting 1\nyield\nj 3\n")
        code, text = run(exe, "--chip", chip)
        report("chip: poll without yield",
               text if code or "128 lines" not in text else None)
    sys.exit(failed != 0)


if __name__ == "__main__":
    main()
