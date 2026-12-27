#include <oneapi/dpl/algorithm>
#include <oneapi/dpl/execution>
#include <oneapi/dpl/numeric>
#include <cstdint>
extern "C" __attribute__((visibility("default"))) void
histogram(const uint64_t* p, size_t n, uint64_t lo, uint64_t hi, uint32_t bins, uint64_t* h, size_t)
{
    oneapi::dpl::histogram(oneapi::dpl::execution::seq, p, p + n, bins, lo, hi, h);
}
