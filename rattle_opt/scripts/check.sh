#!/usr/bin/env bash
# On rattle-opt, supply a clean copy of the candidate source tree.
set -euo pipefail
cd "$(dirname "$0")/.."
candidate=$(realpath "${1:?pass the path to the patched oneDPL tree}")
out=$(realpath -m "${2:-build/check}")
mkdir -p "$out"
flags=(--jobs=2 --disk_cache="$HOME/.cache/rattle-bazel-disk-cache")
trap 'bazel shutdown' EXIT
bazel test "${flags[@]}" --nocache_test_results //base:onedpl_base_test //opt:onedpl_opt_test
bazel build "${flags[@]}" //:onedpl_bridge //:libonedpl_rattle.so
common=(-std=c++17 -O3 -DNDEBUG -Wall -Wextra-semi -Werror -fopenmp-simd)
serial=(-DONEDPL_USE_TBB_BACKEND=0 -DONEDPL_USE_OPENMP_BACKEND=0)
bridge=(-Iinclude -Lbazel-bin -Wl,-rpath,"$PWD/bazel-bin" -lonedpl_rattle)
for arm in base opt; do
    inc=../include
    if [[ $arm == opt ]]; then inc="$candidate/include"; fi
    for cc in g++ clang++; do
        "$cc" "${common[@]}" "${serial[@]}" -I"$inc" harness/oracle_freeze.cpp -o "$out/oracle"
        "$out/oracle" "$out/$cc-$arm.bin"
        echo "bf71d472e5773dc4028686622dc2f4f0b021548fdd77ef2c2ecc312739a70ea8  $out/$cc-$arm.bin" | sha256sum -c -
        "$cc" "${common[@]}" -I"$inc" -fPIC -shared -fvisibility=hidden -DONEDPL_USE_TBB_BACKEND=1 \
            harness/bench_arm.cpp -ltbb -o "$out/$cc-$arm.so"
    done
    g++ "${common[@]}" "${serial[@]}" -I"$inc" harness/test_rattle_ffi.cpp "${bridge[@]}" -o "$out/ffi"
    "$out/ffi"
done
g++ -std=c++17 -O3 harness/bench_interleaved.cpp "${bridge[@]}" -ldl -o "$out/multi"
for mode in fallback sanitize; do
    opts=(-U__SIZEOF_INT128__)
    if [[ $mode == sanitize ]]; then opts=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all); fi
    g++ "${common[@]}" "${serial[@]}" "${opts[@]}" -I"$candidate/include" harness/oracle_freeze.cpp -o "$out/$mode"
    "$out/$mode" "$out/$mode.bin"
    cmp "$out/g++-base.bin" "$out/$mode.bin"
done
for backend in tbb omp serial; do
    cmake -S "$candidate" -B "$out/build-$backend" -G Ninja -DCMAKE_BUILD_TYPE=Release -DONEDPL_BACKEND="$backend" \
        -DCMAKE_CXX_FLAGS="-Wall -Wextra-semi -Werror -Wno-error=sign-compare"
    cmake --build "$out/build-$backend" --target histogram.pass -j2
    OMP_NUM_THREADS=2 ctest --test-dir "$out/build-$backend" --no-tests=error --output-on-failure -R '^histogram\.pass$'
done
