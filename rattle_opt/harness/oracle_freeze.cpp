#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <vector>

#include "oneapi/dpl/algorithm"
#include "oneapi/dpl/execution"
#include "oneapi/dpl/numeric"

static std::uint64_t xorshift64(std::uint64_t& s) {
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return s;
}

static std::int32_t exact_ref_bin(std::uint64_t offset, std::uint64_t num_bins, std::uint64_t range) {
    __extension__ using u128 = unsigned __int128;
    return static_cast<std::int32_t>((static_cast<u128>(offset) * static_cast<u128>(num_bins)) /
                                     static_cast<u128>(range));
}

template <typename T>
static void dump_hist(std::ofstream& out, const std::vector<T>& data, T mn, T mx, std::size_t nbins) {
    std::vector<std::uint64_t> h(nbins, 0);
    oneapi::dpl::histogram(oneapi::dpl::execution::seq, data.begin(), data.end(), nbins, mn, mx, h.begin());
    // Also verify against exact 128-bit reference
    std::vector<std::uint64_t> ref(nbins, 0);
    using U = std::make_unsigned_t<T>;
    const std::uint64_t range = static_cast<std::uint64_t>(static_cast<U>(U(mx) - U(mn)));
    for (T v : data) {
        if (v >= mn && v < mx) {
            const std::uint64_t off = static_cast<std::uint64_t>(static_cast<U>(U(v) - U(mn)));
            ++ref[exact_ref_bin(off, nbins, range)];
        }
    }
    if (h != ref) {
        std::fprintf(stderr, "UPSTREAM != EXACT REF!\n");
        std::exit(2);
    }
    out.write(reinterpret_cast<const char*>(h.data()), static_cast<std::streamsize>(h.size() * sizeof(std::uint64_t)));
}

int main(int argc, char** argv) {
    const char* out_path = (argc > 1) ? argv[1] : "rattle_opt/build/golden_oracle.bin";
    std::ofstream out(out_path, std::ios::binary);
    if (!out) {
        std::fprintf(stderr, "Failed to open %s\n", out_path);
        return 1;
    }

    std::uint64_t rng = 0xfeedfacecafebeefULL;
    const std::size_t N = 65536;

    // 1. int8_t full signed range
    {
        std::vector<std::int8_t> d(N);
        for (auto& x : d) x = static_cast<std::int8_t>(xorshift64(rng));
        dump_hist<std::int8_t>(out, d, -128, 127, 17);
        dump_hist<std::int8_t>(out, d, -100, 100, 500);
    }
    // 2. int16_t full signed range
    {
        std::vector<std::int16_t> d(N);
        for (auto& x : d) x = static_cast<std::int16_t>(xorshift64(rng));
        dump_hist<std::int16_t>(out, d, -32768, 32767, 257);
    }
    // 3. int32_t / uint32_t
    {
        std::vector<std::int32_t> d(N);
        for (auto& x : d) x = static_cast<std::int32_t>(xorshift64(rng));
        dump_hist<std::int32_t>(out, d, std::numeric_limits<std::int32_t>::min(),
                                std::numeric_limits<std::int32_t>::max(), 256);
        dump_hist<std::int32_t>(out, d, -50000, 50000, 4096);
        dump_hist<std::int32_t>(out, d, -10, 10, 1000);
    }
    {
        std::vector<std::uint32_t> d(N);
        for (auto& x : d) x = static_cast<std::uint32_t>(xorshift64(rng));
        dump_hist<std::uint32_t>(out, d, 0u, std::numeric_limits<std::uint32_t>::max(), 1000);
    }
    // 4. int64_t / uint64_t (small, mid, large, full signed, q>0)
    {
        std::vector<std::int64_t> d(N);
        for (auto& x : d) x = static_cast<std::int64_t>(xorshift64(rng));
        dump_hist<std::int64_t>(out, d, std::numeric_limits<std::int64_t>::min(),
                                std::numeric_limits<std::int64_t>::max(), 256);
        dump_hist<std::int64_t>(out, d, std::numeric_limits<std::int64_t>::min(),
                                std::numeric_limits<std::int64_t>::max(), 4093);
    }
    {
        std::vector<std::uint64_t> d(N);
        for (auto& x : d) x = xorshift64(rng);
        dump_hist<std::uint64_t>(out, d, 0ULL, std::numeric_limits<std::uint64_t>::max(), 256);
        dump_hist<std::uint64_t>(out, d, 17ULL, 18ULL + 4ULL * (1ULL << 61), 997);
    }
    {
        std::vector<std::int64_t> d(N);
        for (auto& x : d) x = static_cast<std::int64_t>(xorshift64(rng) % 1000000000ULL);
        dump_hist<std::int64_t>(out, d, 0LL, 1000000000LL, 256);
        dump_hist<std::int64_t>(out, d, 0LL, 1000000000LL, 4096);
    }
    {
        std::vector<std::int64_t> d(N);
        for (auto& x : d) x = static_cast<std::int64_t>(xorshift64(rng) % 100ULL);
        dump_hist<std::int64_t>(out, d, 0LL, 100LL, 1000);
    }
    // 5. Direct get_bin edge-case sweep across extreme ranges and max_num_bins = 2^31 - 2
    std::vector<std::int32_t> edge_bins;
    const std::uint64_t ranges[] = {
        1ULL, 2ULL, 3ULL, 5ULL, 7ULL, 100ULL, 1000ULL, 65535ULL, 65536ULL, 65537ULL,
        (1ULL << 31) - 1, (1ULL << 31), (1ULL << 32) - 2, (1ULL << 32) - 1,
        (1ULL << 32), (1ULL << 32) + 1, 1000000000000ULL, (1ULL << 58) * 7ULL,
        (1ULL << 61) * 4ULL + 1ULL, (1ULL << 63) - 1, (1ULL << 63), (1ULL << 63) + 1,
        std::numeric_limits<std::uint64_t>::max() - 1, std::numeric_limits<std::uint64_t>::max()
    };
    const std::uint64_t nbins_list[] = {
        1ULL, 2ULL, 3ULL, 4ULL, 7ULL, 64ULL, 100ULL, 256ULL, 997ULL, 1000ULL,
        65536ULL, (1ULL << 30), (1ULL << 31) - 2
    };
    std::size_t edge_checks = 0;
    for (std::uint64_t range : ranges) {
        for (std::uint64_t nb : nbins_list) {
            auto bh = oneapi::dpl::__internal::__make_evenly_divided_binhash(std::uint64_t{0}, range, nb);
            auto check_off = [&](std::uint64_t off) {
                if (off >= range) return;
                std::int32_t got = bh.get_bin(off);
                std::int32_t exp = exact_ref_bin(off, nb, range);
                if (got != exp) {
                    std::fprintf(stderr, "UPSTREAM EDGE MISMATCH range=%llu nb=%llu off=%llu got=%d exp=%d\n",
                                 (unsigned long long)range, (unsigned long long)nb, (unsigned long long)off, got, exp);
                    std::exit(3);
                }
                edge_bins.push_back(got);
                ++edge_checks;
            };
            check_off(0);
            if (range > 1) check_off(1);
            if (range > 2) check_off(range - 2);
            check_off(range - 1);
            // Bin boundaries: ceil(k * range / nb) +/- 1
            for (std::uint64_t k = 1; k <= 32 && k < nb; ++k) {
                __extension__ using u128 = unsigned __int128;
                std::uint64_t edge = static_cast<std::uint64_t>((u128(k) * range + nb - 1) / nb);
                if (edge >= 2) check_off(edge - 2);
                if (edge >= 1) check_off(edge - 1);
                check_off(edge);
                if (edge + 1 < range) check_off(edge + 1);
            }
            // High bin boundaries near nb - 1
            for (std::uint64_t j = 1; j <= 8 && j < nb; ++j) {
                std::uint64_t k = nb - j;
                __extension__ using u128 = unsigned __int128;
                std::uint64_t edge = static_cast<std::uint64_t>((u128(k) * range + nb - 1) / nb);
                if (edge >= 1) check_off(edge - 1);
                check_off(edge);
                if (edge + 1 < range) check_off(edge + 1);
            }
        }
    }
    out.write(reinterpret_cast<const char*>(edge_bins.data()),
              static_cast<std::streamsize>(edge_bins.size() * sizeof(std::int32_t)));
    out.close();
    std::printf("Oracle frozen cleanly: %zu edge-case checks + 11 full histograms matched exact 128-bit reference.\n",
                edge_checks);
    return 0;
}
