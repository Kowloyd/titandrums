// Realtime helpers: denormal guard, lock-free queue, portable 4-lane SIMD.
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

#if defined(__SSE2__) || defined(_M_X64) || defined(__x86_64__)
    #include <emmintrin.h>
    #define TITAN_X86 1
#endif

namespace titan
{
/** Switches the CPU to flush-to-zero for the lifetime of the object and restores the host's mode afterwards. */
class ScopedDenormalGuard
{
public:
    ScopedDenormalGuard()
    {
#if TITAN_X86
        saved = _mm_getcsr();
        _mm_setcsr (static_cast<unsigned> (saved) | 0x8040u);
#elif defined(__aarch64__) && ! defined(_MSC_VER)
        std::uint64_t fpcr;
        __asm__ __volatile__ ("mrs %0, fpcr" : "=r" (fpcr));
        saved = fpcr;
        fpcr |= (std::uint64_t (1) << 24);
        __asm__ __volatile__ ("msr fpcr, %0" : : "r" (fpcr));
#endif
    }
    ~ScopedDenormalGuard()
    {
#if TITAN_X86
        _mm_setcsr (static_cast<unsigned> (saved));
#elif defined(__aarch64__) && ! defined(_MSC_VER)
        __asm__ __volatile__ ("msr fpcr, %0" : : "r" (saved));
#endif
    }
    ScopedDenormalGuard (const ScopedDenormalGuard&) = delete;
    ScopedDenormalGuard& operator= (const ScopedDenormalGuard&) = delete;

private:
    [[maybe_unused]] std::uint64_t saved = 0;
};

/** Bounded wait-free queue for exactly one producer and one consumer thread. */
template <typename T, std::size_t Capacity>
class SpscQueue
{
    static_assert ((Capacity & (Capacity - 1)) == 0, "capacity must be a power of two");
public:
    bool push (const T& item)
    {
        const auto w = writeIndex.load (std::memory_order_relaxed);
        if (w - readIndex.load (std::memory_order_acquire) >= Capacity)
            return false;
        items[w & (Capacity - 1)] = item;
        writeIndex.store (w + 1, std::memory_order_release);
        return true;
    }
    bool pop (T& item)
    {
        const auto r = readIndex.load (std::memory_order_relaxed);
        if (r == writeIndex.load (std::memory_order_acquire))
            return false;
        item = items[r & (Capacity - 1)];
        readIndex.store (r + 1, std::memory_order_release);
        return true;
    }

private:
    std::array<T, Capacity> items {};
    alignas (64) std::atomic<std::size_t> writeIndex { 0 };
    alignas (64) std::atomic<std::size_t> readIndex { 0 };
};

// Four doubles. GCC and Clang map the vector type to AVX, SSE2 or NEON. Other compilers get SSE2 on x64
// (written out by hand: MSVC 19.52 crashes while vectorising the plain loops) or simple loops elsewhere.
#if (defined(__GNUC__) || defined(__clang__)) && ! defined(TITAN_NO_VECTOR_EXTENSION)
using Vec4 = double __attribute__ ((vector_size (32)));
#else
struct alignas (32) Vec4
{
    double v[4];
    double& operator[] (int i) { return v[i]; }
    double operator[] (int i) const { return v[i]; }
};
    #if TITAN_X86
inline Vec4 combine (__m128d low, __m128d high)
{
    Vec4 r;
    _mm_store_pd (r.v, low);
    _mm_store_pd (r.v + 2, high);
    return r;
}
inline Vec4 operator+ (const Vec4& a, const Vec4& b) { return combine (_mm_add_pd (_mm_load_pd (a.v), _mm_load_pd (b.v)), _mm_add_pd (_mm_load_pd (a.v + 2), _mm_load_pd (b.v + 2))); }
inline Vec4 operator- (const Vec4& a, const Vec4& b) { return combine (_mm_sub_pd (_mm_load_pd (a.v), _mm_load_pd (b.v)), _mm_sub_pd (_mm_load_pd (a.v + 2), _mm_load_pd (b.v + 2))); }
inline Vec4 operator* (const Vec4& a, const Vec4& b) { return combine (_mm_mul_pd (_mm_load_pd (a.v), _mm_load_pd (b.v)), _mm_mul_pd (_mm_load_pd (a.v + 2), _mm_load_pd (b.v + 2))); }
    #else
inline Vec4 operator+ (Vec4 a, const Vec4& b) { for (int i = 0; i < 4; ++i) a.v[i] += b.v[i]; return a; }
inline Vec4 operator- (Vec4 a, const Vec4& b) { for (int i = 0; i < 4; ++i) a.v[i] -= b.v[i]; return a; }
inline Vec4 operator* (Vec4 a, const Vec4& b) { for (int i = 0; i < 4; ++i) a.v[i] *= b.v[i]; return a; }
    #endif
#endif
inline double sum (const Vec4& a) { return (a[0] + a[1]) + (a[2] + a[3]); }
} // namespace titan
