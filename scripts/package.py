#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Makes a release package from a finished build and checks it.

usage: package.py --version 0.1.0 --platform linux-x86_64 [--clang build/out/bin/clang]

The result is build/release/llvm-ic10-VERSION-PLATFORM.tar.gz, or .zip for Windows.
Paths in it are the same as in the repository, so the commands in README.md work
with bin/clang instead of build/out/bin/clang.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CONTENTS = ["include", "sdk", "examples", "skills", "tests/ic10emu.py",
            "Package.swift", "README.md", "guide", "LICENSE"]
# In the sources of LLVM. The second list is code from others that has its license
# in a comment. The last one of them gets only into Clang for Windows.
LICENSES = ["llvm/LICENSE.TXT", "clang/LICENSE.TXT",
            "llvm/lib/Support/COPYRIGHT.regex",
            "llvm/lib/Support/BLAKE3/LICENSE"]
NOTICES = ["llvm/lib/Support/regcomp.c", "llvm/lib/Support/regstrlcpy.c",
           "llvm/lib/Support/xxhash.cpp", "llvm/lib/Support/MD5.cpp",
           "llvm/lib/Support/ConvertUTF.cpp",
           "llvm/lib/Support/UnicodeNameToCodepointGenerated.cpp",
           "llvm/include/llvm/WindowsDriver/MSVCSetupApi.h"]
# Every build of the compiler has to make exactly the program next to these.
SAMPLES = ["examples/thermostat.c", "examples/solar.c", "examples/average.cpp",
           "tests/sdk/macros.c", "tests/sdk/functions.c", "tests/sdk/run_time.c"]


def copy(path, folder):
    source, target = os.path.join(ROOT, path), os.path.join(folder, path)
    if os.path.isdir(source):
        shutil.copytree(source, target, ignore=shutil.ignore_patterns(
            "__pycache__", "*.pyc", ".DS_Store"))
    else:
        os.makedirs(os.path.dirname(target), exist_ok=True)
        shutil.copy2(source, target)


def copy_compiler(clang, folder):
    # Windows finds it as clang.EXE.
    exe = ".exe" if clang.lower().endswith(".exe") else ""
    target = os.path.join(folder, "bin", "clang" + exe)
    os.makedirs(os.path.dirname(target))
    shutil.copy2(clang, target)  # the file, not the link to clang-23
    if not exe:
        subprocess.run(["strip", target], check=True)
    # The headers, in the place where clang looks for them.
    resources = subprocess.run([clang, "-print-resource-dir"], check=True,
                               capture_output=True, text=True).stdout.strip()
    shutil.copytree(os.path.join(resources, "include"),
                    os.path.join(folder, "lib", "clang",
                                 os.path.basename(resources), "include"))


def write_licenses(folder):
    """The notices that have to go along with the binary of Clang."""
    sources = os.path.join(ROOT, "build", "llvm-project")
    with open(os.path.join(folder, "LICENSES-CLANG.txt"), "w",
              encoding="utf-8") as out:
        out.write("bin/clang and lib/clang are Clang with the changes of "
                  "llvm-ic10. The licenses\nof LLVM, of Clang and of the code "
                  "from others in them follow.\n")
        for path in LICENSES + NOTICES:
            with open(os.path.join(sources, path), encoding="utf-8") as f:
                text = f.read()
            if path in NOTICES:  # the comments before the code
                text = re.split(r"^#", text, maxsplit=1, flags=re.M)[0]
            out.write(f"\n{'=' * 78}\n{path}\n{'=' * 78}\n\n{text.strip()}\n")


def check(folder):
    """Compiles the samples with nothing but the package."""
    clang = os.path.join(folder, "bin", "clang")
    with tempfile.TemporaryDirectory() as tmp:
        out = os.path.join(tmp, "out.ic10")
        for sample in SAMPLES:
            subprocess.run([clang, "--target=ic10", "-Os", "-S", "-I",
                            os.path.join(folder, "include"),
                            os.path.join(ROOT, sample), "-o", out],
                           check=True, cwd=tmp)
            with open(out) as new, open(os.path.join(
                    ROOT, os.path.splitext(sample)[0] + ".ic10")) as old:
                if new.read() != old.read():
                    sys.exit(f"package.py: {sample} compiles to another program")
            print("ok  ", sample)


def main():
    ap = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--version", required=True)
    ap.add_argument("--platform", required=True)
    ap.add_argument("--clang", default=shutil.which(
        os.path.join(ROOT, "build", "out", "bin", "clang")))
    args = ap.parse_args()
    if not args.clang:
        sys.exit("package.py: no compiler, run scripts/build.sh")
    release = os.path.join(ROOT, "build", "release")
    name = f"llvm-ic10-{args.version}-{args.platform}"
    folder = os.path.join(release, name)
    shutil.rmtree(folder, ignore_errors=True)
    copy_compiler(os.path.abspath(args.clang), folder)
    write_licenses(folder)
    for path in CONTENTS:
        copy(path, folder)
    check(folder)
    kind = "zip" if args.platform.startswith("windows") else "gztar"
    print(shutil.make_archive(folder, kind, release, name))


if __name__ == "__main__":
    main()
