#include "Surface.h"
#include <emmintrin.h>

namespace trace {
namespace {
// x64 保证支持 SSE2。每个通道分开插值，避免整数加法把颜色进位到相邻通道。
DWORD average(DWORD a, DWORD b) {
    return (a | b) - (((a ^ b) & 0xfefefefeu) >> 1);
}
void expand(const DWORD* src, DWORD* dest, int width) {
    int input = (width + 1) / 2;
    int i = 0;
    for (; i + 4 < input; i += 4) {
        const auto a = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i));
        const auto b = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i + 1));
        const auto middle = _mm_avg_epu8(a, b);
        auto output = reinterpret_cast<__m128i*>(dest + 2 * i);
        _mm_storeu_si128(output, _mm_unpacklo_epi32(a, middle));
        _mm_storeu_si128(output + 1, _mm_unpackhi_epi32(a, middle));
    }
    for (; i < input; ++i) {
        dest[2 * i] = src[i];
        if (2 * i + 1 < width) dest[2 * i + 1] = i + 1 < input ? average(src[i], src[i + 1]) : src[i];
    }
}
void between(const DWORD* a, const DWORD* b, DWORD* dest, int width) {
    int i = 0;
    for (; i + 4 <= width; i += 4) {
        auto v1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(a + i));
        auto v2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(b + i));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dest + i), _mm_avg_epu8(v1, v2));
    }
    for (; i < width; ++i)
        dest[i] = average(a[i], b[i]);
}
} // namespace

void Surface::expandMap(const DWORD* src, int width, int height) {
    DWORD* row = pixels + size_t(h - height) * w;
    // 偶数行作横向插值，随后用前后两行补齐奇数行，不分配额外的整帧内存。
    for (int y = 0; y < height; y += 2) {
        expand(src, row, width);
        if (y > 0) between(row - 2 * w, row, row - w, width);
        if (y == height - 2) memcpy(row + w, row, size_t(width) * 4);
        src += (width + 1) / 2;
        if (y + 2 < height) row += w * 2;
    }
}
} // namespace trace
