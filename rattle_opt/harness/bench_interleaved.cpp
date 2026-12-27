#include "onedpl_rattle.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <vector>
#include <array>
using Fn = decltype(&onedpl_histogram_u64_base);
Fn
load(const char* path)
{
    auto handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!handle)
    {
        puts(dlerror());
        exit(2);
    }
    auto f = reinterpret_cast<Fn>(dlsym(handle, "histogram"));
    if (!f)
        exit(3);
    return f;
}
int
main(int argc, char** argv)
{
    if (argc != 3)
        return 4;
    Fn f[] = {load(argv[1]), load(argv[2]), onedpl_histogram_u64_base, onedpl_histogram_u64_opt};
    for (auto [n, b] :
         std::array<std::pair<int, int>, 5>{{{1000000, 256}, {1000000, 4096}, {1024, 64}, {16, 64}, {1000000, 1}}})
    {
        std::vector<uint64_t> a(n), h(b), ref(b);
        uint64_t s = 1234567;
        for (auto& v : a)
        {
            s ^= s << 13;
            s ^= s >> 7;
            s ^= s << 17;
            v = s;
            if (v < UINT64_MAX)
                ++ref[(__uint128_t(v) * b) / UINT64_MAX];
        }
        std::vector<double> t[4];
        int reps = std::max(1, 100000 / n);
        for (int r = 0; r < 32; ++r)
            for (int j = 0; j < 4; ++j)
            {
                int k = (r + j) % 4;
                auto start = std::chrono::steady_clock::now();
                for (int i = 0; i < reps; ++i)
                {
                    if (k >= 2)
                        std::fill(h.begin(), h.end(), 0);
                    f[k](a.data(), n, 0, UINT64_MAX, b, h.data(), b);
                }
                auto end = std::chrono::steady_clock::now();
                if (h != ref)
                {
                    std::fprintf(stderr, "parity failed arm %d\n", k);
                    return 1;
                }
                if (r >= 7)
                    t[k].push_back(std::chrono::duration<double, std::nano>(end - start).count() / reps);
            }
        std::printf("%d %d", n, b);
        for (auto& v : t)
        {
            std::sort(v.begin(), v.end());
            std::printf(" %.2f", v[12]);
        }
        std::puts("");
    }
}
