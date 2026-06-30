# SIMD Math (AVX2)

BareEngine uses AVX2 intrinsics for hot-path linear algebra in `engine/core/simd/`.

## Why AVX2

Matrix multiply is on the critical path for transforms and rendering. AVX2 lets us compute each result row as a fused multiply-add chain over four `__m128` lanes instead of scalar nested loops.

## Files

| File | Role |
|------|------|
| `engine/core/include/bare/core/simd_math.hpp` | Public API (`bare::core::simd::multiply`) |
| `engine/core/simd/math_avx2.cpp` | AVX2 implementation |
| `engine/core/tests/math_test.cpp` | Doctest validation |

## Validation

`simd mat4 multiply identity` in `BareCoreTests` builds two identity `Mat4` values and checks `multiply(a, b)` preserves diagonal entries (`m[0]`, `m[5]`). Identity × identity must remain identity.