/*
 * MP3 quantization, AVX2 intrinsics functions
 */

#ifdef HAVE_CONFIG_H
# include <config.h>
#endif

#include <math.h>
#include <immintrin.h>

#include "lame.h"
#include "../machine.h"
#include "../encoder.h"
#include "../util.h"
#include "lame_intrin.h"

#if (defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))) || (defined(__GNUC__) && (defined(__x86_64__) || defined(__amd64__) || defined(__i386__) || defined(i386)))

static inline float
hsum256_ps(__m256 v)
{
    __m128 vlow = _mm256_castps256_ps128(v);
    __m128 vhigh = _mm256_extractf128_ps(v, 1);
    __m128 sum128 = _mm_add_ps(vlow, vhigh);
    __m128 shuf = _mm_movehdup_ps(sum128);
    __m128 sums = _mm_add_ps(sum128, shuf);
    shuf = _mm_movehl_ps(shuf, sums);
    sums = _mm_add_ss(sums, shuf);
    return _mm_cvtss_f32(sums);
}

static inline float
hmax256_ps(__m256 v)
{
    __m128 vlow = _mm256_castps256_ps128(v);
    __m128 vhigh = _mm256_extractf128_ps(v, 1);
    __m128 max128 = _mm_max_ps(vlow, vhigh);
    __m128 shuf = _mm_movehdup_ps(max128);
    __m128 maxs = _mm_max_ps(max128, shuf);
    shuf = _mm_movehl_ps(shuf, maxs);
    maxs = _mm_max_ss(maxs, shuf);
    return _mm_cvtss_f32(maxs);
}

void
init_xrpow_core_avx2(gr_info * const cod_info, FLOAT xrpow[576], int max_nz, FLOAT * sum)
{
    int i;
    float tmp_max = 0.0f;
    float tmp_sum = 0.0f;
    int upper = max_nz + 1;
    int upper16 = (upper / 16) * 16;
    int upper8 = (upper / 8) * 8;
    __m256 vec_sum0 = _mm256_setzero_ps();
    __m256 vec_sum1 = _mm256_setzero_ps();
    __m256 vec_xrpow_max0 = _mm256_setzero_ps();
    __m256 vec_xrpow_max1 = _mm256_setzero_ps();
    const __m256 vec_fabs_mask = _mm256_castsi256_ps(_mm256_set1_epi32(0x7FFFFFFF));

    for (i = 0; i < upper16; i += 16) {
        __m256 x0 = _mm256_loadu_ps(&cod_info->xr[i]);
        __m256 x1 = _mm256_loadu_ps(&cod_info->xr[i + 8]);
        __m256 tmp0 = _mm256_and_ps(x0, vec_fabs_mask);
        __m256 tmp1 = _mm256_and_ps(x1, vec_fabs_mask);
        __m256 sq0 = _mm256_sqrt_ps(tmp0);
        __m256 sq1 = _mm256_sqrt_ps(tmp1);
        __m256 xp0 = _mm256_sqrt_ps(_mm256_mul_ps(tmp0, sq0));
        __m256 xp1 = _mm256_sqrt_ps(_mm256_mul_ps(tmp1, sq1));

        vec_sum0 = _mm256_add_ps(vec_sum0, tmp0);
        vec_sum1 = _mm256_add_ps(vec_sum1, tmp1);
        vec_xrpow_max0 = _mm256_max_ps(vec_xrpow_max0, xp0);
        vec_xrpow_max1 = _mm256_max_ps(vec_xrpow_max1, xp1);

        _mm256_storeu_ps(&xrpow[i], xp0);
        _mm256_storeu_ps(&xrpow[i + 8], xp1);
    }

    for (; i < upper8; i += 8) {
        __m256 x = _mm256_loadu_ps(&cod_info->xr[i]);
        __m256 tmp = _mm256_and_ps(x, vec_fabs_mask);
        __m256 sq = _mm256_sqrt_ps(tmp);
        __m256 xp = _mm256_sqrt_ps(_mm256_mul_ps(tmp, sq));

        vec_sum0 = _mm256_add_ps(vec_sum0, tmp);
        vec_xrpow_max0 = _mm256_max_ps(vec_xrpow_max0, xp);
        _mm256_storeu_ps(&xrpow[i], xp);
    }

    vec_sum0 = _mm256_add_ps(vec_sum0, vec_sum1);
    vec_xrpow_max0 = _mm256_max_ps(vec_xrpow_max0, vec_xrpow_max1);
    tmp_sum = hsum256_ps(vec_sum0);
    tmp_max = hmax256_ps(vec_xrpow_max0);

    for (i = upper8; i < upper; ++i) {
        float tmp = fabs(cod_info->xr[i]);
        float xp = sqrtf(tmp * sqrtf(tmp));
        tmp_sum += tmp;
        xrpow[i] = xp;
        if (xp > tmp_max) tmp_max = xp;
    }

    cod_info->xrpow_max = tmp_max;
    *sum = tmp_sum;
}

#endif
