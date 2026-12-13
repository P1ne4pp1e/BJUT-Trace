#pragma once
#include "Draw.h"
#include <memory>

namespace trace {
// 同一块自顶向下的 32 位像素缓冲供地图、GDI+ 叠层和最终 BitBlt 使用。
class Surface final {
public:
    Surface() = default;
    ~Surface();
    Surface(const Surface&) = delete;
    bool resize(int width, int height);
    void copyMap(const std::vector<DWORD>& source, int width, int height, bool expand);
    void present(HDC target) const;
    Gdiplus::Bitmap& bitmap() const { return *view; }

private:
    void release();
    void expandMap(const DWORD* src, int width, int height);
    HDC memory = nullptr;
    HBITMAP dib = nullptr;
    HGDIOBJ original = nullptr;
    std::unique_ptr<Gdiplus::Bitmap> view;
    DWORD* pixels = nullptr;
    int w = 0, h = 0;
};
} // namespace trace
