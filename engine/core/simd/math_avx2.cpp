#include "bare/core/simd_math.hpp"

#include <immintrin.h>

namespace bare::core::simd {

Mat4 multiply(const Mat4& a, const Mat4& b) {
    const __m128 b0 = _mm_loadu_ps(&b.m[0]);
    const __m128 b1 = _mm_loadu_ps(&b.m[4]);
    const __m128 b2 = _mm_loadu_ps(&b.m[8]);
    const __m128 b3 = _mm_loadu_ps(&b.m[12]);

    Mat4 r{};
    for (int row = 0; row < 4; ++row) {
        const __m128 a_row = _mm_loadu_ps(&a.m[row * 4]);

        const __m128 s0 = _mm_mul_ps(_mm_shuffle_ps(a_row, a_row, 0x00), b0);
        const __m128 s1 = _mm_mul_ps(_mm_shuffle_ps(a_row, a_row, 0x55), b1);
        const __m128 s2 = _mm_mul_ps(_mm_shuffle_ps(a_row, a_row, 0xAA), b2);
        const __m128 s3 = _mm_mul_ps(_mm_shuffle_ps(a_row, a_row, 0xFF), b3);

        const __m128 sum = _mm_add_ps(_mm_add_ps(s0, s1), _mm_add_ps(s2, s3));
        _mm_storeu_ps(&r.m[row * 4], sum);
    }

    return r;
}

} // namespace bare::core::simd