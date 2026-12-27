/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#ifndef ONEDPL_RATTLE_H
#define ONEDPL_RATTLE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Preconditions for all functions below:
 * - samples_ptr non-NULL (when samples_len > 0), hist_ptr non-NULL (when hist_len > 0), non-aliasing.
 * - num_bins <= 2147483646 (INT32_MAX - 1) and num_bins <= hist_len.
 * - For every b < hist_len, hist_ptr[b] + samples_len < 2^64 (no u64 counter overflow).
 * - Accumulates into hist_ptr[0..num_bins) (caller must zero-initialize hist_ptr if starting fresh).
 */

void onedpl_histogram_u32_base(const uint32_t *samples_ptr, size_t samples_len,
                               uint32_t mn, uint32_t mx, uint32_t num_bins,
                               uint64_t *hist_ptr, size_t hist_len);

void onedpl_histogram_u32_opt(const uint32_t *samples_ptr, size_t samples_len,
                              uint32_t mn, uint32_t mx, uint32_t num_bins,
                              uint64_t *hist_ptr, size_t hist_len);

void onedpl_histogram_u64_base(const uint64_t *samples_ptr, size_t samples_len,
                               uint64_t mn, uint64_t mx, uint32_t num_bins,
                               uint64_t *hist_ptr, size_t hist_len);

void onedpl_histogram_u64_opt(const uint64_t *samples_ptr, size_t samples_len,
                              uint64_t mn, uint64_t mx, uint32_t num_bins,
                              uint64_t *hist_ptr, size_t hist_len);

void onedpl_histogram_i64_base(const int64_t *samples_ptr, size_t samples_len,
                               int64_t mn, int64_t mx, uint32_t num_bins,
                               uint64_t *hist_ptr, size_t hist_len);

void onedpl_histogram_i64_opt(const int64_t *samples_ptr, size_t samples_len,
                              int64_t mn, int64_t mx, uint32_t num_bins,
                              uint64_t *hist_ptr, size_t hist_len);

#ifdef __cplusplus
}
#endif

#endif /* ONEDPL_RATTLE_H */
