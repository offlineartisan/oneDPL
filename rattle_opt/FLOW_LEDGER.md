# Flow Ledger: `uxlfoundation/oneDPL`

## Stage 1: Policy, Oracle & Baseline

- **Date:** 2026-12-27
- **Upstream commit:** `d28257f` (`upstream/main`)
- **Host CPU:** AMD Ryzen 9 7900X3D 12-Core Processor (x86-64 Linux)
- **Compilers:** GCC 16.2.1 (`g++`), Clang 23.1.5 (`clang++`), `zig` 0.17.1 + `qemu-aarch64-static`, `clang-format` 23.1.5
- **License audit:** Root `LICENSE.txt` and all target headers carry `SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception` (permissive).
- **AI policy:** None present in `CONTRIBUTING.md`, `README.md`, `MAINTAINERS.md`, `CODE_OF_CONDUCT.md`, or `.github/`.
- **Open PR check:** Open PRs `#2975`–`#2979` touch scan headers/tests; none touch `histogram_binhash_utils.h`, `histogram_impl.h`, `parallel_backend_sycl_histogram.h`, or `__dpl_mul_hi_u64` in `utils.h`.
- **Upstream test baseline:** `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DONEDPL_BACKEND=omp -DCMAKE_CXX_FLAGS="-Wall -Wextra-semi -Werror -Wno-error=sign-compare"` -> `histogram.pass` **PASSED 1/1** (`69.53s`).
- **Frozen golden oracle (`rattle_opt/harness/oracle_freeze.cpp`):**
  - 11 full histograms (`int8_t`, `int16_t`, `int32_t`, `uint32_t`, `int64_t`, `uint64_t`, small/mid/large/full/q>0 ranges) + 28,999 extreme bin-edge checks (including `range = 1..UINT64_MAX`, `num_bins = 1..INT32_MAX-1`).
  - Verified 0 differences between unmodified upstream and independent exact 128-bit integer reference `(u128(offset) * num_bins) / range`.
  - Golden SHA-256: `bf71d472e5773dc4028686622dc2f4f0b021548fdd77ef2c2ecc312739a70ea8`
- **Baseline stack usage (`g++ -O3 -fstack-usage`):** `call_h32`: `48 B` static, `call_h64`: `96 B` static.
- **Jev proof match check:** Local `jev_proof_match.py` errored (`failed to locate body for pub fn load_f64x4`); pre-computed Jev score `1.01` (`3. Partial`, closest family `none`). Inspected `proofs/dsp_core/lemmas/ExactSmallDiv.antt` directly; general 64-bit/128-bit ceiling-reciprocal histogram binning is new and belongs in `rattle_opt/` (with cleanroom `dsp_core` candidate noted at the end).

## Prototype Pinned Exploration (`rattle_opt/harness/proto_bench2.cpp`, idle core `taskset -c 3`, 25 rounds)

| Workload (N=1M unless noted, `seq`) | GCC 16 up (us) | GCC 16 opt (us) | GCC speedup | Clang 23 up (us) | Clang 23 opt (us) | Clang speedup |
|---|---:|---:|---:|---:|---:|---:|
| `i32 in-range bins=256` | 1519.91 | 1050.80 | **1.45x** | 1618.40 | 1030.35 | **1.57x** |
| `i32 in-range bins=4096` | 1558.67 | 1070.70 | **1.46x** | 1582.18 | 981.07 | **1.61x** |
| `i32 5%-oor bins=256` | 1539.42 | 1301.56 | **1.18x** | 1743.32 | 1378.40 | **1.26x** |
| `u32 full bins=256` | 1531.02 | 1007.18 | **1.52x** | 1628.08 | 1192.80 | **1.36x** |
| `i64_small in-range bins=256` | 1541.77 | 921.41 | **1.67x** | 1811.50 | 1338.11 | **1.35x** |
| `i64_mid [0,1e12) bins=256` | 1534.38 | 1207.98 | **1.27x** | 1674.48 | 1631.29 | **1.03x** |
| `u64_large bins=256` | 4420.51 | 1415.16 | **3.12x** | 1672.44 | 1644.41 | **1.02x** |
| `u64_large bins=4096` | 4745.98 | 1554.53 | **3.05x** | 1551.47 | 1480.56 | **1.05x** |
| `i64_full [I64_MIN,I64_MAX) bins=256` | 4326.78 | 1366.28 | **3.17x** | 1313.09 | 1305.12 | **1.01x** |
| `u64_large N=1024 bins=64` | 4.48 | 1.36 | **3.29x** | 1.37 | 1.29 | **1.06x** |
| `i32 q>0 bins=1000 [0,100)` | 1530.07 | 963.56 | **1.59x** | 1541.02 | 1293.69 | **1.19x** |
| `i64 q>0 bins=1000 [0,100)` | 1550.04 | 1029.72 | **1.51x** | 1508.93 | 1045.53 | **1.44x** |

## Rattle and native parity

The x86-64 Linux Rattle contracts specify an exact integer histogram fold. The
optimized version uses a shifted reciprocal for ranges below 2^32 and two words
for larger ranges. The native candidate uses only the large-range optimization
when range times bin count would overflow a 64-bit unsigned integer. The native
patch and the C++ harnesses are outside the proof.

- Both tests passed with the default proof checks. The bridge and shared object built.
- Changing each histogram increment from 1 to 0 in each crate made all three
  corresponding loop proofs fail. Restored both source files and reran both tests.
- The duplicate scan reported no matches. The two ud2 instructions in the linked
  image are in the runtime's _overflow and _panic stubs, outside the histogram loops.
- The C++ harness found no differences for u32, u64 or i64 against unmodified oneDPL
  and independent unsigned 128-bit division.

Run from this directory with local Bazel overrides for Rattle and rattle_dsp_proofs.

```sh
bazel test --jobs=2 --nocache_test_results //base:onedpl_base_test //opt:onedpl_opt_test
bazel build --jobs=2 //:onedpl_bridge //:libonedpl_rattle.so
g++ -std=c++17 -O3 -fopenmp-simd -I../include -Iinclude -DONEDPL_USE_TBB_BACKEND=0 -DONEDPL_USE_OPENMP_BACKEND=0 harness/test_rattle_ffi.cpp -Lbazel-bin -lonedpl_rattle -Wl,-rpath,"$PWD/bazel-bin" -o build/ffi
build/ffi
```

## Native large-range candidate

On x86-64 Linux, AMD Ryzen 9 7900X3D, the table reports oneDPL execution::seq
with the TBB backend enabled. All inputs are uint64_t xorshift samples in
[0, UINT64_MAX). Times are nanoseconds per complete histogram, including setup.
Each cell is the median of three CPU-0 runs. Each run rotates four implementations,
discards seven warmups and takes the median of 25 rounds. The last column gives
the minimum and maximum of the three upstream-to-native ratios. All four
outputs matched independent 128-bit division on each round.

GCC 16.2.1 and Clang 23.1.5 used -std=c++17 -O3 -DNDEBUG -fopenmp-simd
-fPIC -shared -fvisibility=hidden -DONEDPL_USE_TBB_BACKEND=1. The Rattle
libraries use the same x86-64 Linux image in both runs. The compiler column
applies to the two native implementations.

| Compiler | Samples | Bins | Upstream | Candidate | Rattle base | Rattle opt | Speedup |
|---|---:|---:|---:|---:|---:|---:|---:|
| g++ | 1000000 | 256 | 4053997.00 | 1384271.00 | 1550144.00 | 1249868.00 | 2.73–2.93 |
| g++ | 1000000 | 4096 | 4158154.00 | 1540946.00 | 1611690.00 | 1358443.00 | 2.67–2.72 |
| g++ | 1024 | 64 | 2893.08 | 1046.21 | 1494.46 | 834.77 | 2.77–3.03 |
| g++ | 16 | 64 | 129.48 | 24.74 | 30.33 | 25.74 | 5.23–6.06 |
| g++ | 1000000 | 1 | 1468670.00 | 1471706.00 | 1030303.00 | 769592.00 | 1.00–1.00 |
| clang++ | 1000000 | 256 | 1241141.00 | 1052956.00 | 1516611.00 | 838422.00 | 1.11–1.19 |
| clang++ | 1000000 | 4096 | 1305392.00 | 1107419.00 | 1561696.00 | 892384.00 | 1.09–1.18 |
| clang++ | 1024 | 64 | 1720.67 | 1406.46 | 1526.69 | 1173.87 | 1.21–1.28 |
| clang++ | 16 | 64 | 208.62 | 38.83 | 47.67 | 40.97 | 5.35–5.70 |
| clang++ | 1000000 | 1 | 1631869.00 | 1586082.00 | 1375284.00 | 1175657.00 | 1.00–1.03 |

The single-bin control stays on the original division path. The changed
host constructor calls compiler runtime helpers for wide division.
Linked text for the uint64_t shared wrapper grew from 1670 to 1740 bytes
with GCC and 1629 to 1680 bytes with Clang. GCC -O3 -fstack-usage reported
96 to 112 bytes for the wrapper.

Run scripts/check.sh with the patched source root and an output directory.
From that directory run the following three times for each compiler.

```sh
taskset -c 0 ./multi ./g++-base.so ./g++-opt.so
taskset -c 0 ./multi ./clang++-base.so ./clang++-opt.so
```

The script passed for TBB, OpenMP and serial histogram.pass in Release,
GCC and Clang frozen oracles, the forced portable fallback, C++ FFI,
and GCC ASan plus UBSan. The targeted tests cover histogram arithmetic.
The entire unrelated oneDPL suite was not run. Clang-format passed for
the changed header lines. A stricter exploratory Clang -Wextra run reported
an existing unused parameter in algorithm_impl.h, so the final check uses
the project's -Wall -Wextra-semi -Werror flags.

Zig 0.17.1 targeting aarch64-linux-musl at -O3 under qemu-aarch64-static
matched the frozen checksum for both source trees, with default contraction
and -ffp-contract=off. No emulation timings were collected. No Windows or SYCL device tests were run.

A linked MacBook Air (Apple M4, macOS 26.6.2, Apple clang 17.0.0) then ran
base d28257f and candidate 97c8b9f with -std=c++17 -O3 -DNDEBUG -fopenmp-simd
and the TBB and OpenMP backends off. Both matched the frozen checksum with
default contraction and -ffp-contract=off. The forced portable fallback and a
UBSan build of the candidate also matched, and histogram.pass passed. ASan did
not run: its runtime hangs on that macOS before main, for an empty program too.
Each row is the median of six alternating runs, 25 rounds each, in nanoseconds
per call, with other applications open. A second session agreed.

| Type | Samples | Bins | Upstream | Candidate | Speedup (paired range) |
|---|---:|---:|---:|---:|---:|
| u64 | 1000000 | 256 | 1433125 | 514188 | 2.77-2.83 |
| u64 | 1000000 | 4096 | 1428146 | 513354 | 2.76-2.81 |
| i64 | 1000000 | 256 | 1425084 | 510438 | 2.77-2.81 |
| u64 | 1024 | 64 | 1647.1 | 536.7 | 3.05-3.46 |
| u64 | 16 | 64 | 216.39 | 18.78 | 11.32-11.61 |
| u32 (control) | 1000000 | 256 | 510021 | 510584 | 0.97-1.01 |

The original arithmetic cases rejected a 63-bit numerator shift and a
65-bit high-product shift, but missed truncation of either reciprocal.
The new case uses three bins of width 2^61 + 1, with samples on and just
below both interior edges. It rejected both truncation mutations (first
bin expected 1, got 2). All four separate mutant runs failed as expected.
