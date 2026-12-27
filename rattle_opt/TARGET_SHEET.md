# Target Sheet: `uxlfoundation/oneDPL`

## 1. Repository & Upstream Policy

- **Upstream URL:** `https://github.com/uxlfoundation/oneDPL`
- **Planned fork URL:** `https://github.com/offlineartisan/oneDPL`
- **Base commit (main):** `d28257f` (`Fix search_n with a narrow count type (#2964)`)
- **PR Base Branch:** `main` (per `CONTRIBUTING.md`: "Submit a pull request into the main branch")
- **Root License:** `Apache-2.0 WITH LLVM-exception` (`LICENSE.txt`)
- **Per-File SPDX Headers (all touched/inspected files):**
  - `include/oneapi/dpl/pstl/histogram_binhash_utils.h`: `SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception`
  - `include/oneapi/dpl/pstl/histogram_impl.h`: `SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception`
  - `include/oneapi/dpl/pstl/utils.h`: `SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception`
  - `include/oneapi/dpl/pstl/hetero/dpcpp/parallel_backend_sycl_histogram.h`: `SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception`
  - `test/parallel_api/numeric/numeric.ops/histogram.pass.cpp`: `SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception`
  - **Copyleft status:** Strictly permissive (`Apache-2.0 WITH LLVM-exception`). `rattle-opt` MAY be published on our fork after sanitizing paths.
- **AI Policy:** None stated in `CONTRIBUTING.md`, `README.md`, `MAINTAINERS.md`, `CODE_OF_CONDUCT.md`, or `.github/`. Standard AI disclosure will be included in the PR body.
- **Issue-first requirement:** None (`CONTRIBUTING.md`: "Submit your changes directly with a pull request").
- **DCO / Sign-off:** Not formally mandated in `CONTRIBUTING.md`, but Intel maintainers include `Signed-off-by:`; we will commit with `git commit -s`.
- **Formatter:** `clang-format` required on `include/` (not `test/`), checked in CI via `.github/scripts/clang-format-diff.sh` against `.clang-format` (`BasedOnStyle: LLVM`, `IndentWidth: 4`, `ColumnLimit: 120`, Allman braces, `IndentPPDirectives: AfterHash`). Local version: `clang-format 23.1.5`.
- **Compiler warning gates (`.github/scripts/run-linux-tests.sh`):**
  `-Wall -Wextra-semi -Werror -Wno-error=sign-compare` (and `-Wno-error=pass-failed` on Clang/ICPX).
- **Coding conventions:** Double-underscore prefixed internal identifiers (`__frac`, `__shift`, `__dpl_mul_hi_u64`), `std::uint64_t`/`std::uint32_t`/`std::int32_t`, C++17 minimum (C++20 also tested in CI), header-only under `include/oneapi/dpl/pstl/`.
- **Work in flight (open/recent PRs):**
  - Open PRs `#2975`–`#2979` touch scan files (`exclusive_scan`, `inclusive_scan`, `algorithm_fwd.h`, `numeric_fwd.h`, `unseq_backend_simd.h`) and `#2951` touches `reduce_by_segment`. None touch `histogram_binhash_utils.h`, `histogram_impl.h`, `parallel_backend_sycl_histogram.h`, or `__dpl_mul_hi_u64` in `utils.h`.
  - Recent merged histogram PRs: `#2873` (`fc66205`, Oct 2026) introduced `__evenly_divided_binhash_can_overflow` with 128-bit fixed-point reciprocal and `__dpl_mul_hi_u64`; `#2938` (`afca552`, Dec 2026) fixed overflowing bin index with `__max_num_bins = INT32_MAX - 1`.

## 2. Intended Execution Environments & Build Matrix

| Target / Preset | Hot-Path Backend | Compiler / Arch | Default FP Contraction | Stack Constraints | Verification Method |
|---|---|---|---|---|---|
| Linux x86-64 OMP Release | OpenMP (`__brick_histogram`) | GCC 16.2.1 (`-O3 -std=c++17 -fopenmp`) | N/A (Regime A integer) | Normal host stack | Native run (`histogram.pass` + benchmark + ASan/UBSan) |
| Linux x86-64 TBB Release (host default) | oneTBB (`__brick_histogram`) | GCC 16.2.1 & Clang 23.1.5 (`-O3 -std=c++17`) | N/A (Regime A integer) | Normal host stack | Native run (`histogram.pass` + benchmark) |
| Linux x86-64 Serial Release | Serial (`__brick_histogram`) | GCC 16.2.1 & Clang 23.1.5 (`-O3 -std=c++17/20`) | N/A (Regime A integer) | Normal host stack | Native run (`histogram.pass` + benchmark + ASan/UBSan) |
| Linux AArch64 | Serial/Portable C++ | `zig c++ -target aarch64-linux-musl -O3` | N/A (Regime A integer) | Normal host stack | Emulated run (`qemu-aarch64-static`) |
| Linux/Windows SYCL DPC++ (`icpx`/`icx`) | SYCL GPU/CPU (`sycl::mul_hi`, `get_bin`) | `icpx` / `icx` | N/A (Regime A integer) | GPU work-item registers | Not tested locally (no `icpx` installed) |
| Windows MSVC (`cl`/`icx-cl`) | TBB / Serial | MSVC x64/ARM64 | N/A (Regime A integer) | Normal host stack | Not tested locally |

## 3. Configuration Options

| Option | Default | Effect on output | Effect on speed or memory | Upstream tests that build it |
|---|---|---|---|---|
| `ONEDPL_BACKEND` | `tbb` (or `dpcpp`/`omp`/`serial`) | None (deterministic exact counts) | Selects thread backend (`tbb`/`omp`/`serial`/`dpcpp`) | CI tests `dpcpp`, `tbb`, `omp`, `serial` |
| `CMAKE_CXX_STANDARD` | `17` | None | Enables C++20 features (`<bit>`) when `20` | CI tests `17` and `20` |
| `CMAKE_BUILD_TYPE` | `Release` | None (`RelWithAsserts` enables `assert`) | `-O3` vs `-O2` + asserts | CI tests `release` and `RelWithAsserts` |
| `_ONEDPL_BACKEND_SYCL` / `_ONEDPL_SYCL2020_MUL_HI_BROKEN` | `0` on host | None (exact 64x64 high product) | Selects `sycl::mul_hi` vs host `__int128` vs portable fallback | CI tests DPC++ and host |

## 4. Shipped-Build Impact Truth Table

| File / Symbol | Reached by shipped builds? | Shipped Callers |
|---|---|---|
| `include/oneapi/dpl/pstl/utils.h` (`__dpl_mul_hi_u64`, `__dpl_mul_wide_u64`) | Yes (all host backends: `serial`, `omp`, `tbb`; ACPP fallback) | `__evenly_divided_binhash_cannot_overflow`, `__evenly_divided_binhash_can_overflow` |
| `include/oneapi/dpl/pstl/histogram_binhash_utils.h` (`__evenly_divided_binhash_cannot_overflow`, `__evenly_divided_binhash_can_overflow`, `get_bin`) | Yes (all backends: `serial`, `omp`, `tbb`, `dpcpp`) | `oneapi::dpl::histogram` -> `__make_evenly_divided_binhash` -> `__pattern_histogram` -> `__brick_histogram` (CPU) & `__parallel_histogram` (SYCL) |
| `include/oneapi/dpl/pstl/histogram_impl.h` (`__brick_histogram`) | Yes (all CPU backends: `serial`, `omp`, `tbb`) | `__pattern_histogram` (serial and parallel overloads) |
| `include/oneapi/dpl/pstl/hetero/dpcpp/parallel_backend_sycl_histogram.h` | Yes (SYCL DPC++ backend) | `__histogram_general_local_atomics_submitter`, `__histogram_general_private_global_atomics_submitter` |

## 5. Numerical & Cross-Backend API Contract

- **Regime:** **Regime A** (exact integer arithmetic over $\mathbb{N}$ / $\mathbb{Z}$, 0 LSB / 0 bin drift).
- **Mathematical specification:** For any integer sample `value`, integer bounds `[min, max)` with `sizeof(bound) <= 8`, and `0 <= num_bins <= INT32_MAX - 1`:
  - If `!(value >= min && value < max)` (evaluated in `std::common_type_t<Bound, Sample>`): return `-1`.
  - Otherwise, let `range = UnsignedT(max) - UnsignedT(min) >= 1` and `offset = UnsignedCommonT(value) - UnsignedCommonT(min) < range`.
  - Return `floor(offset * num_bins / range)` (exact mathematical integer quotient).
- **Two references:**
  1. **Compatibility oracle:** Unmodified upstream `oneapi::dpl::histogram` (frozen SHA-256 `bf71d472e5773dc4028686622dc2f4f0b021548fdd77ef2c2ecc312739a70ea8` over 11 full histograms + 28,999 extreme bin-edge queries).
  2. **Independent accuracy reference:** Exact unsigned 128-bit integer division `(u128(offset) * u128(num_bins)) / u128(range)` computed independently.

## 6. Stack Frame Budget

- Baseline (`g++ -O3 -fstack-usage`):
  - `call_h32`: `48 bytes` (static)
  - `call_h64`: `96 bytes` (static)
- Hard limit: no frame growth `> 4 KB` (target: `<= 160 bytes`, zero stack buffers).

## 7. Role of Rattle on Each Target

- **x86-64 Linux (`rattle_opt/`):** Proof targets, `#![total]`, `proved = True`, zero added axioms and no unsafe blocks in the Rattle kernels (`//base:onedpl_base`, `//opt:onedpl_opt`, `//:onedpl_bridge`, `//:libonedpl_rattle.so`) proving:
  1. Narrow (`range <= 2^32 - 1`) single-multiply ceiling-reciprocal construction (`compute_frac64`) and per-sample bin mapping (`mul_hi_u64(offset << shift, frac) == floor(offset * num_bins / range)` for all `1 <= range < 2^32`, `0 <= num_bins <= 2147483646`, `0 <= offset < range`).
  2. Wide (`2^32 <= range <= 2^64 - 1`) 128-bit ceiling-reciprocal construction (`compute_frac128`) and per-sample bin mapping (`p1_hi + carry(p1_lo + p2_hi) == floor(offset * num_bins / range)` for all `2^32 <= range < 2^64`, `0 <= num_bins <= 2147483646`, `0 <= offset < range`).
  3. Full slice histogram accumulation kernels (`histogram_u32_base/opt`, `histogram_u64_base/opt`) preserving exact bin counts against the specification.
- **Native C++ backport:** Portable C++17 large-range candidate in oneDPL headers with tests, sanitizers, direct FFI parity against `libonedpl_rattle.so`, and ARM64 QEMU emulation. Proofs cover ONLY the Rattle kernels, never the C++ patch.
