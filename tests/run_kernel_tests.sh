#!/bin/sh
# Compile and run the host-free Zero Chorus DSP kernel tests.
# Works on Linux (g++) and macOS (clang++). AddressSanitizer checks leaks
# and reads past the end of an input block.
set -eu
ROOT="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

CXX="${CXX:-g++}"
if ! command -v "$CXX" >/dev/null 2>&1; then
    CXX=clang++
fi

"$CXX" -std=c++17 -DKERNEL_TEST \
    -fsanitize=address,undefined -fno-omit-frame-pointer -g \
    -I"$ROOT/tests/shim" \
    -I"$ROOT/ZeroChorus/AudioUnit/ZeroFXChorusFramework" \
    -x c++ "$ROOT/tests/kernel_block_test.cpp" \
    -x c++ "$ROOT/ZeroChorus/AudioUnit/ZeroFXChorusFramework/chorus.cpp" \
    -x c++ "$ROOT/ZeroChorus/AudioUnit/ZeroFXChorusFramework/circular.cpp" \
    -x c++ "$ROOT/ZeroChorus/AudioUnit/ZeroFXChorusFramework/vcf.cpp" \
    -x c++ "$ROOT/ZeroChorus/AudioUnit/ZeroFXChorusFramework/resample.cpp" \
    -x c++ "$ROOT/ZeroChorus/AudioUnit/ZeroFXChorusFramework/DSPKernel.mm" \
    -lm \
    -o /tmp/zerochorus_kernel_block_test

/tmp/zerochorus_kernel_block_test
