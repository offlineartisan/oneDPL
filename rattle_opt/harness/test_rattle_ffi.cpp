// Direct C++ FFI parity harness: verifies bit-for-bit Regime A parity across
// unmodified/patched oneDPL, proved Rattle base/opt (.so), and exact 128-bit reference.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

#include "oneapi/dpl/algorithm"
#include "oneapi/dpl/execution"
#include "oneapi/dpl/numeric"
#include "onedpl_rattle.h"

static std::uint64_t xorshift64(std::uint64_t& s) {
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return s;
}

template <typename T>
static void exact_hist_ref(const std::vector<T>& data, T mn, T mx, std::uint32_t nb, std::vector<std::uint64_t>& out) {
    out.assign(nb, 0);
    if (nb == 0 || mn >= mx) return;
    using U = std::make_unsigned_t<T>;
    __extension__ using u128 = unsigned __int128;
    const std::uint64_t range = static_cast<std::uint64_t>(static_cast<U>(U(mx) - U(mn)));
    for (T v : data) {
        if (v >= mn && v < mx) {
            const std::uint64_t off = static_cast<std::uint64_t>(static_cast<U>(U(v) - U(mn)));
            const std::uint64_t bin = static_cast<std::uint64_t>((u128(off) * u128(nb)) / u128(range));
            ++out[bin];
        }
    }
}

static void check_u32(const char* name, const std::vector<std::uint32_t>& data,
                      std::uint32_t mn, std::uint32_t mx, std::uint32_t nb) {
    std::vector<std::uint64_t> h_ref(nb, 0), h_dpl(nb, 0), h_rb(nb, 0), h_ro(nb, 0);
    exact_hist_ref(data, mn, mx, nb, h_ref);
    oneapi::dpl::histogram(oneapi::dpl::execution::seq, data.begin(), data.end(), nb, mn, mx, h_dpl.begin());
    onedpl_histogram_u32_base(data.data(), data.size(), mn, mx, nb, h_rb.data(), h_rb.size());
    onedpl_histogram_u32_opt(data.data(), data.size(), mn, mx, nb, h_ro.data(), h_ro.size());
    if (h_dpl != h_ref || h_rb != h_ref || h_ro != h_ref) {
        std::fprintf(stderr, "FAIL u32 [%s]: dpl=%d rb=%d ro=%d\n", name,
                     h_dpl == h_ref, h_rb == h_ref, h_ro == h_ref);
        std::exit(1);
    }
}

static void check_u64(const char* name, const std::vector<std::uint64_t>& data,
                      std::uint64_t mn, std::uint64_t mx, std::uint32_t nb) {
    std::vector<std::uint64_t> h_ref(nb, 0), h_dpl(nb, 0), h_rb(nb, 0), h_ro(nb, 0);
    exact_hist_ref(data, mn, mx, nb, h_ref);
    oneapi::dpl::histogram(oneapi::dpl::execution::seq, data.begin(), data.end(), nb, mn, mx, h_dpl.begin());
    onedpl_histogram_u64_base(data.data(), data.size(), mn, mx, nb, h_rb.data(), h_rb.size());
    onedpl_histogram_u64_opt(data.data(), data.size(), mn, mx, nb, h_ro.data(), h_ro.size());
    if (h_dpl != h_ref || h_rb != h_ref || h_ro != h_ref) {
        std::fprintf(stderr, "FAIL u64 [%s]: dpl=%d rb=%d ro=%d\n", name,
                     h_dpl == h_ref, h_rb == h_ref, h_ro == h_ref);
        std::exit(1);
    }
}

static void check_i64(const char* name, const std::vector<std::int64_t>& data,
                      std::int64_t mn, std::int64_t mx, std::uint32_t nb) {
    std::vector<std::uint64_t> h_ref(nb, 0), h_dpl(nb, 0), h_rb(nb, 0), h_ro(nb, 0);
    exact_hist_ref(data, mn, mx, nb, h_ref);
    oneapi::dpl::histogram(oneapi::dpl::execution::seq, data.begin(), data.end(), nb, mn, mx, h_dpl.begin());
    onedpl_histogram_i64_base(data.data(), data.size(), mn, mx, nb, h_rb.data(), h_rb.size());
    onedpl_histogram_i64_opt(data.data(), data.size(), mn, mx, nb, h_ro.data(), h_ro.size());
    if (h_dpl != h_ref || h_rb != h_ref || h_ro != h_ref) {
        std::fprintf(stderr, "FAIL i64 [%s]: dpl=%d rb=%d ro=%d\n", name,
                     h_dpl == h_ref, h_rb == h_ref, h_ro == h_ref);
        std::exit(1);
    }
}

int main() {
    std::uint64_t rng = 0x9e3779b97f4a7c15ULL;
    const std::size_t N = 131072;

    // 1. u32 tests (small range, full range, q>0, range=1, range=2, empty, bin edges)
    {
        std::vector<std::uint32_t> d(N);
        for (auto& x : d) x = static_cast<std::uint32_t>(xorshift64(rng));
        check_u32("u32 full 256", d, 0u, std::numeric_limits<std::uint32_t>::max(), 256);
        check_u32("u32 full 4093", d, 0u, std::numeric_limits<std::uint32_t>::max(), 4093);
        check_u32("u32 subrange 1000", d, 1000000u, 1001000000u, 1000);
        check_u32("u32 empty range", d, 100u, 100u, 10);
        check_u32("u32 inverted range", d, 200u, 100u, 10);
        check_u32("u32 zero bins", d, 0u, 100u, 0);
        std::vector<std::uint32_t> small(N);
        for (auto& x : small) x = static_cast<std::uint32_t>(xorshift64(rng) % 120);
        check_u32("u32 q>0 [0,100) 1000", small, 0u, 100u, 1000);
        check_u32("u32 range=1", small, 5u, 6u, 500);
        check_u32("u32 range=2", small, 5u, 7u, 501);
        check_u32("u32 range=3", small, 5u, 8u, 1000);
    }

    // 2. u64 tests (narrow <= 2^32-1, boundary 2^32, wide, full UINT64_MAX, non-divisible edges)
    {
        std::vector<std::uint64_t> d(N);
        for (auto& x : d) x = xorshift64(rng);
        // Inject critical boundary values
        const std::uint64_t u32max = std::numeric_limits<std::uint32_t>::max();
        const std::uint64_t u64max = std::numeric_limits<std::uint64_t>::max();
        d[0] = 0; d[1] = 1; d[2] = u32max - 1; d[3] = u32max; d[4] = u32max + 1;
        d[5] = (1ULL << 63) - 1; d[6] = (1ULL << 63); d[7] = u64max - 1; d[8] = u64max;
        check_u64("u64 full 256", d, 0ULL, u64max, 256);
        check_u64("u64 full 4093", d, 0ULL, u64max, 4093);
        check_u64("u64 width 4*2^61+1", d, 17ULL, 18ULL + 4ULL * (1ULL << 61), 997);
        check_u64("u64 range=2^32", d, 100ULL, 100ULL + (1ULL << 32), 257);
        check_u64("u64 range=2^32-1", d, 100ULL, 100ULL + u32max, 257);
        check_u64("u64 range=2^32+1", d, 100ULL, 100ULL + (1ULL << 32) + 1ULL, 257);
        std::vector<std::uint64_t> small(N);
        for (auto& x : small) x = xorshift64(rng) % 1000000000ULL;
        check_u64("u64 narrow [0,1e9) 256", small, 0ULL, 1000000000ULL, 256);
        check_u64("u64 narrow q>0 [0,100) 1000", small, 0ULL, 100ULL, 1000);
        check_u64("u64 range=1", small, 42ULL, 43ULL, 999);
    }

    // 3. i64 tests (full signed [INT64_MIN, INT64_MAX], crossing 0, narrow negative, q>0)
    {
        const std::int64_t imin = std::numeric_limits<std::int64_t>::min();
        const std::int64_t imax = std::numeric_limits<std::int64_t>::max();
        std::vector<std::int64_t> d(N);
        for (auto& x : d) x = static_cast<std::int64_t>(xorshift64(rng));
        d[0] = imin; d[1] = imin + 1; d[2] = -1; d[3] = 0; d[4] = 1; d[5] = imax - 1; d[6] = imax;
        check_i64("i64 full [MIN,MAX) 256", d, imin, imax, 256);
        check_i64("i64 full [MIN,MAX) 4093", d, imin, imax, 4093);
        check_i64("i64 [MIN+1,MAX) 997", d, imin + 1, imax, 997);
        check_i64("i64 [MIN,0) 256", d, imin, 0LL, 256);
        check_i64("i64 [0,MAX) 256", d, 0LL, imax, 256);
        check_i64("i64 narrow negative", d, -500000000LL, -100LL, 1000);
        check_i64("i64 narrow crossing 0", d, -1000000000LL, 1000000000LL, 512);
        std::vector<std::int64_t> tiny(N);
        for (auto& x : tiny) x = static_cast<std::int64_t>(xorshift64(rng) % 120) - 60;
        check_i64("i64 q>0 [-50,50) 1000", tiny, -50LL, 50LL, 1000);
        check_i64("i64 [MIN,MIN+1)", d, imin, imin + 1, 100);
    }

    std::printf("ALL FFI PARITY CHECKS PASSED (0 differences across u32/u64/i64 vs exact 128-bit ref and oneDPL).\n");
    return 0;
}
