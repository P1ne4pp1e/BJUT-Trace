#include "Surface.h"
#include <stdexcept>
using namespace std;
namespace trace {
Surface::~Surface() {
    release();
}
void Surface::release() {
    view.reset();
    if (original) SelectObject(memory, original);
    if (dib) DeleteObject(dib);
    if (memory) DeleteDC(memory);
    memory = nullptr;
    dib = nullptr;
    original = nullptr;
    pixels = nullptr;
    w = h = 0;
}
bool Surface::resize(int width, int height) {
    if (view && width == w && height == h) return false;
    release();
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    memory = CreateCompatibleDC(nullptr);
    if (!memory) throw runtime_error("cannot allocate graphics context");
    void* data = nullptr;
    dib = CreateDIBSection(memory, &info, DIB_RGB_COLORS, &data, nullptr, 0);
    pixels = static_cast<DWORD*>(data);
    if (!dib || !pixels) throw runtime_error("cannot allocate screen pixels");
    original = SelectObject(memory, dib);
    if (!original) throw runtime_error("invalid drawing surface");
    w = width;
    h = height;
    view = make_unique<Gdiplus::Bitmap>(w, h, w * 4, PixelFormat32bppRGB, reinterpret_cast<BYTE*>(pixels));
    if (view->GetLastStatus() != Gdiplus::Ok) throw runtime_error("GDI+ cannot access screen pixels");
    fill_n(pixels, size_t(w) * h, Paper);
    return true;
}
void Surface::copyMap(const vector<DWORD>& source, int width, int height, bool expand) {
    auto expected = expand ? size_t((width + 1) / 2) * ((height + 1) / 2) : size_t(width) * height;
    if (width > w || height > h || source.size() != expected) throw runtime_error("mismatched map dimensions");
    if (expand) {
        expandMap(source.data(), width, height);
        return;
    }
    auto dst = pixels + size_t(h - height) * w;
    auto src = source.data();
    for (int y = 0; y < height; ++y, src += width, dst += w)
        memcpy(dst, src, size_t(width) * sizeof(DWORD));
}
void Surface::present(HDC target) const {
    if (!BitBlt(target, 0, 0, w, h, memory, 0, 0, SRCCOPY)) throw runtime_error("screen presentation failed");
    // 直接访问 DIB 内存前必须提交同一线程上未执行的 GDI 命令。
    GdiFlush();
}
} // namespace trace
