#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

#include "oneapi/dpl/algorithm"
#include "oneapi/dpl/execution"
#include "oneapi/dpl/numeric"

namespace proto {

using __bin_idx_t = std::int32_t;

inline std::uint64_t mul_hi_u64(std::uint64_t a, std::uint64_t b) noexcept {
#if defined(__SIZEOF_INT128__)
    __extension__ using u128 = unsigned __int128;
    return static_cast<std::uint64_t>((static_cast<u128>(a) * b) >> 64);
#else
    const std::uint64_t a_lo = a & 0xffffffffu, a_hi = a >> 32;
    const std::uint64_t b_lo = b & 0xffffffffu, b_hi = b >> 32;
    const std::uint64_t lo_lo = a_lo * b_lo;
    const std::uint64_t hi_lo = a_hi * b_lo;
    const std::uint64_t lo_hi = a_lo * b_hi;
    const std::uint64_t mid = (lo_lo >> 32) + (hi_lo & 0xffffffffu) + (lo_hi & 0xffffffffu);
    return a_hi * b_hi + (hi_lo >> 32) + (lo_hi >> 32) + (mid >> 32);
#endif
}

struct u64_pair {
    std::uint64_t hi;
    std::uint64_t lo;
};

inline u64_pair mul_wide_u64(std::uint64_t a, std::uint64_t b) noexcept {
#if defined(__SIZEOF_INT128__)
    __extension__ using u128 = unsigned __int128;
    const u128 p = static_cast<u128>(a) * b;
    return {static_cast<std::uint64_t>(p >> 64), static_cast<std::uint64_t>(p)};
#else
    return {mul_hi_u64(a, b), a * b};
#endif
}

template <typename Lower, typename Upper>
static std::make_unsigned_t<std::common_type_t<Lower, Upper>>
unsigned_distance(Lower lower, Upper upper) {
    using UnsignedT = std::make_unsigned_t<std::common_type_t<Lower, Upper>>;
    return UnsignedT(upper) - UnsignedT(lower);
}

// Variant A: 32-bit reciprocal (q + frac)
template <typename T1>
struct binhash32_opt {
    T1 min_val;
    T1 max_val;
    std::uint32_t quot;
    std::uint64_t frac;

    binhash32_opt(T1 mn, T1 mx, std::size_t nbins)
        : min_val(mn), max_val(mx), quot(0), frac(0) {
        const std::uint32_t range = static_cast<std::uint32_t>(unsigned_distance(mn, mx));
        if (range != 0 && nbins != 0) {
            const std::uint64_t r = range;
            const std::uint64_t nb = static_cast<std::uint64_t>(nbins);
            quot = static_cast<std::uint32_t>(nb / r);
            const std::uint64_t rem = nb % r;
            const std::uint64_t n1 = rem << 32;
            const std::uint64_t hi = n1 / r;
            const std::uint64_t r1 = n1 % r;
            const std::uint64_t lo = ((r1 << 32) + (r - 1)) / r;
            frac = (hi << 32) | lo;
        }
    }

    template <typename T2>
    __bin_idx_t get_bin(T2 value) const {
        __bin_idx_t ret = -1;
        if ((value >= min_val) && (value < max_val)) {
            const std::uint64_t offset = unsigned_distance(min_val, value);
            ret = static_cast<__bin_idx_t>(offset * quot + mul_hi_u64(offset, frac));
        }
        return ret;
    }
};

// Variant B: 64-bit unified reciprocal (q + frac + frac2) using mul_wide_u64
template <typename T1>
struct binhash64_opt {
    T1 min_val;
    T1 max_val;
    std::uint32_t quot;
    std::uint64_t frac;
    std::uint64_t frac2;

    binhash64_opt(T1 mn, T1 mx, std::size_t nbins)
        : min_val(mn), max_val(mx), quot(0), frac(0), frac2(0) {
        const std::uint64_t range = static_cast<std::uint64_t>(unsigned_distance(mn, mx));
        if (range != 0 && nbins != 0) {
            const std::uint64_t nb = static_cast<std::uint64_t>(nbins);
            quot = static_cast<std::uint32_t>(nb / range);
            const std::uint64_t rem = nb % range;
            if (rem != 0) {
#if defined(__SIZEOF_INT128__)
                __extension__ using u128 = unsigned __int128;
                const u128 n1 = static_cast<u128>(rem) << 64;
                frac = static_cast<std::uint64_t>(n1 / range);
                const std::uint64_t r1 = static_cast<std::uint64_t>(n1 % range);
                frac2 = static_cast<std::uint64_t>(((static_cast<u128>(r1) << 64) + (range - 1)) / range);
#else
                std::uint64_t r = rem;
                for (int i = 0; i < 128; ++i) {
                    const bool carry = r >> 63;
                    r <<= 1;
                    frac = (frac << 1) | (frac2 >> 63);
                    frac2 <<= 1;
                    if (carry || r >= range) {
                        r -= range;
                        frac2 |= 1;
                    }
                }
                if (r != 0) {
                    if (++frac2 == 0)
                        ++frac;
                }
#endif
            }
        }
    }

    template <typename T2>
    __bin_idx_t get_bin(T2 value) const {
        __bin_idx_t ret = -1;
        if ((value >= min_val) && (value < max_val)) {
            const std::uint64_t offset = unsigned_distance(min_val, value);
            const auto p1 = mul_wide_u64(offset, frac);
            const std::uint64_t hi2 = mul_hi_u64(offset, frac2);
            ret = static_cast<__bin_idx_t>(offset * quot + p1.hi + (static_cast<std::uint64_t>(p1.lo + hi2) < p1.lo));
        }
        return ret;
    }
};

// Variant C: 64-bit reciprocal WITHOUT quot on the common path (hoist quot == 0 or check!)
// Wait: what about in __brick_histogram, hoisting a special case or NOT needing quot?
// Let's test noinline!

} // namespace proto

template <typename T>
__attribute__((noinline))
void run_upstream(const T* first, const T* last, std::size_t nbins, T mn, T mx, std::uint64_t* hist) {
    oneapi::dpl::histogram(oneapi::dpl::execution::seq, first, last, nbins, mn, mx, hist);
}

template <typename T, typename OptHash>
__attribute__((noinline))
void run_optimized(const T* first, const T* last, std::size_t nbins, T mn, T mx, std::uint64_t* hist) {
    std::fill(hist, hist + nbins, std::uint64_t{0});
    OptHash bh(mn, mx, nbins);
    for (auto it = first; it != last; ++it) {
        auto b = bh.get_bin(*it);
        if (b >= 0) ++hist[b];
    }
}

static std::uint64_t xorshift64(std::uint64_t& s) {
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return s;
}

template <typename T, typename OptHash>
void bench_case(const char* name, const std::vector<T>& data, T mn, T mx, std::size_t nbins, int rounds = 25) {
    std::vector<std::uint64_t> h_up(nbins), h_opt(nbins);

    run_upstream(data.data(), data.data() + data.size(), nbins, mn, mx, h_up.data());
    run_optimized<T, OptHash>(data.data(), data.data() + data.size(), nbins, mn, mx, h_opt.data());
    if (h_up != h_opt) {
        std::fprintf(stderr, "MISMATCH in %s!\n", name);
        std::exit(1);
    }

    for (int w = 0; w < 3; ++w) {
        run_upstream(data.data(), data.data() + data.size(), nbins, mn, mx, h_up.data());
        run_optimized<T, OptHash>(data.data(), data.data() + data.size(), nbins, mn, mx, h_opt.data());
    }

    std::vector<double> t_up, t_opt;
    for (int r = 0; r < rounds; ++r) {
        auto t0 = std::chrono::steady_clock::now();
        run_upstream(data.data(), data.data() + data.size(), nbins, mn, mx, h_up.data());
        auto t1 = std::chrono::steady_clock::now();
        run_optimized<T, OptHash>(data.data(), data.data() + data.size(), nbins, mn, mx, h_opt.data());
        auto t2 = std::chrono::steady_clock::now();
        t_up.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
        t_opt.push_back(std::chrono::duration<double, std::micro>(t2 - t1).count());
    }
    std::sort(t_up.begin(), t_up.end());
    std::sort(t_opt.begin(), t_opt.end());
    double m_up = t_up[rounds / 2];
    double m_opt = t_opt[rounds / 2];
    std::printf("%-42s  up=%9.2f us  opt=%9.2f us  speedup=%.2fx\n", name, m_up, m_opt, m_up / m_opt);
}

int main() {
    std::uint64_t rng = 0x123456789abcdef0ULL;
    const std::size_t N = 1000000;

    // 1. int32_t in-range [0, 1e9), 256 bins
    {
        std::vector<std::int32_t> d(N);
        for (auto& x : d) x = static_cast<std::int32_t>(xorshift64(rng) % 1000000000ULL);
        bench_case<std::int32_t, proto::binhash32_opt<std::int32_t>>("i32 in-range N=1M bins=256", d, 0, 1000000000, 256);
        bench_case<std::int32_t, proto::binhash32_opt<std::int32_t>>("i32 in-range N=1M bins=4096", d, 0, 1000000000, 4096);
    }
    // 2. int32_t 5% out-of-range
    {
        std::vector<std::int32_t> d(N);
        for (auto& x : d) x = static_cast<std::int32_t>(xorshift64(rng) % 1050000000ULL) - 25000000;
        bench_case<std::int32_t, proto::binhash32_opt<std::int32_t>>("i32 5%-oor N=1M bins=256", d, 0, 1000000000, 256);
    }
    // 3. uint32_t full range
    {
        std::vector<std::uint32_t> d(N);
        for (auto& x : d) x = static_cast<std::uint32_t>(xorshift64(rng));
        bench_case<std::uint32_t, proto::binhash32_opt<std::uint32_t>>("u32 full N=1M bins=256", d, 0u, std::numeric_limits<std::uint32_t>::max(), 256);
    }
    // 4. int64_t small range in-range [0, 1e9)
    {
        std::vector<std::int64_t> d(N);
        for (auto& x : d) x = static_cast<std::int64_t>(xorshift64(rng) % 1000000000ULL);
        bench_case<std::int64_t, proto::binhash64_opt<std::int64_t>>("i64_small in-range N=1M bins=256", d, 0, 1000000000, 256);
    }
    // 5. uint64_t large range [0, U64_MAX)
    {
        std::vector<std::uint64_t> d(N);
        for (auto& x : d) x = xorshift64(rng);
        bench_case<std::uint64_t, proto::binhash64_opt<std::uint64_t>>("u64_large N=1M bins=256", d, 0ULL, std::numeric_limits<std::uint64_t>::max(), 256);
        bench_case<std::uint64_t, proto::binhash64_opt<std::uint64_t>>("u64_large N=1M bins=4096", d, 0ULL, std::numeric_limits<std::uint64_t>::max(), 4096);
    }
    // 6. int64_t full signed range [I64_MIN, I64_MAX)
    {
        std::vector<std::int64_t> d(N);
        for (auto& x : d) x = static_cast<std::int64_t>(xorshift64(rng));
        bench_case<std::int64_t, proto::binhash64_opt<std::int64_t>>("i64_full N=1M bins=256", d, std::numeric_limits<std::int64_t>::min(), std::numeric_limits<std::int64_t>::max(), 256);
    }
    // 7. small N=1024 large range
    {
        std::vector<std::uint64_t> d(1024);
        for (auto& x : d) x = xorshift64(rng);
        bench_case<std::uint64_t, proto::binhash64_opt<std::uint64_t>>("u64_large N=1024 bins=64", d, 0ULL, std::numeric_limits<std::uint64_t>::max(), 64, 200);
    }
    // 8. q > 0 cases
    {
        std::vector<std::int32_t> d(N);
        for (auto& x : d) x = static_cast<std::int32_t>(xorshift64(rng) % 100);
        bench_case<std::int32_t, proto::binhash32_opt<std::int32_t>>("i32 q>0 N=1M bins=1000 [0,100)", d, 0, 100, 1000);
    }
    {
        std::vector<std::int64_t> d(N);
        for (auto& x : d) x = static_cast<std::int64_t>(xorshift64(rng) % 100);
        bench_case<std::int64_t, proto::binhash64_opt<std::int64_t>>("i64 q>0 N=1M bins=1000 [0,100)", d, 0, 100, 1000);
    }
    return 0;
}
