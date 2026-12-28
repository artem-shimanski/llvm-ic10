#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Builds clang and llc with the IC10 target.
#
#   scripts/build.sh                         downloads the sources of LLVM
#   scripts/build.sh /path/to/llvm-project   takes them from a clone
#
# Either way they end up in build/llvm-project, at the release that the patch
# was made for. A given clone supplies the history only: its working tree stays
# as it is, and build/llvm-project becomes a git worktree of it. The target
# there is a set of links to this repository, so edits here take effect with
# the next run.
#
# CMAKE_FLAGS may hold more options for cmake, separated by spaces.
set -eu

version=23.1.8
commit=8bd1f7f0e77138b8a5a310dd1d74e74510aa32a3 # llvmorg-23.1.8
url=https://github.com/llvm/llvm-project.git
root=$(cd "$(dirname "$0")/.." && pwd)
src=$root/build/llvm-project
out=$root/build/out

fail() {
  echo "build.sh: $*" >&2
  exit 1
}

for tool in git cmake ninja; do
  command -v "$tool" >/dev/null || fail "$tool is not installed"
done

if [ ! -e "$src/.git" ]; then
  if [ $# -ge 1 ]; then
    git -C "$1" cat-file -e "$commit^{commit}" 2>/dev/null || fail \
      "$1 does not contain LLVM $version, run: git -C '$1' fetch $url tag llvmorg-$version"
    git -C "$1" worktree add --detach "$src" "$commit"
  else
    git init -q "$src"
    git -C "$src" remote add origin "$url"
    # Git for Windows would change the line ends, and the patch would not fit.
    git -C "$src" config core.autocrlf false
  fi
fi
head=$(git -C "$src" rev-parse -q --verify HEAD || true)
if [ -z "$head" ]; then
  # Only the one commit, and of that only the directories that the build reads.
  echo "downloading LLVM $version"
  # The list goes through stdin, because Git for Windows takes an argument such
  # as /llvm/ for a path and changes it.
  git -C "$src" sparse-checkout set --no-cone --stdin <<'EOF'
/llvm/
/clang/
/cmake/
/third-party/
/libc/
!/llvm/test/
!/llvm/unittests/
!/clang/test/
!/clang/unittests/
!/libc/test/
EOF
  git -C "$src" fetch --depth 1 --filter=blob:none origin "$commit"
  git -C "$src" -c advice.detachedHead=false checkout -f "$commit"
elif [ "$head" != "$commit" ]; then
  fail "$src is not LLVM $version, delete it and $out and run this again"
fi

# Reversing works only if the patch is there already.
if ! git -C "$src" apply --reverse --check "$root/patches/llvm.patch" 2>/dev/null; then
  git -C "$src" apply "$root/patches/llvm.patch" || fail \
    "an older patch? Drop all changes in the sources of LLVM and run this again: git -C '$src' checkout ."
fi
for file in llvm/lib/Target/IC10 clang/lib/Basic/Targets/IC10.h \
            clang/lib/Basic/Targets/IC10.cpp clang/lib/CodeGen/Targets/IC10.cpp; do
  [ -e "$src/$file" ] || ln -s "$root/$file" "$src/$file"
done

if [ ! -e "$out/build.ninja" ]; then
  set -- ${CMAKE_FLAGS:-}
  if command -v ccache >/dev/null; then
    set -- "$@" -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
  fi
  cmake -G Ninja -S "$src/llvm" -B "$out" \
    -DCMAKE_BUILD_TYPE=Release \
    -DLLVM_ENABLE_ASSERTIONS=ON \
    -DLLVM_ENABLE_PROJECTS=clang \
    -DLLVM_TARGETS_TO_BUILD= \
    -DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=IC10 \
    -DLLVM_INCLUDE_TESTS=OFF \
    -DLLVM_INCLUDE_EXAMPLES=OFF \
    -DLLVM_INCLUDE_BENCHMARKS=OFF \
    -DCLANG_ENABLE_STATIC_ANALYZER=OFF \
    "$@"
fi
ninja -C "$out" clang llc

echo "ready: $out/bin/clang --target=ic10 -Os -S -I $root/include file.c -o file.ic10"
