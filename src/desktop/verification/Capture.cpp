#include "Sheet.h"
using namespace std;
namespace trace {
namespace gd = Gdiplus;
void Sheet::capture(const wstring& path) {
    // 测试使用实际控件的 WM_PRINTCLIENT。只读取当前窗口自身的内容。
    CRect rect;
    GetClientRect(&rect);
    // 单行编辑框在不可见的父窗口下会跳过 WM_PRINT 绘制。仅在验证时放在虚拟屏幕外。
    SetWindowPos(nullptr, GetSystemMetrics(SM_XVIRTUALSCREEN) - rect.Width() - 80, 0, 0, 0,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE | SWP_SHOWWINDOW);
    UpdateWindow();
    CClientDC dc(this);
    CDC image;
    CBitmap pixels;
    if (!image.CreateCompatibleDC(&dc) || !pixels.CreateCompatibleBitmap(&dc, rect.Width(), rect.Height()))
        throw runtime_error("cannot allocate form buffer");
    auto previous = image.SelectObject(&pixels);
    render(image.GetSafeHdc());
    for (auto& f : fields) {
        if (!f.control) continue;
        CRect r;
        f.control->GetWindowRect(&r);
        ScreenToClient(&r);
        int state = image.SaveDC();
        image.SetViewportOrg(r.left, r.top);
        image.IntersectClipRect(0, 0, r.Width(), r.Height());
        f.control->SendMessage(WM_PRINT, WPARAM(image.GetSafeHdc()),
                               PRF_CLIENT | PRF_CHILDREN | PRF_ERASEBKGND | PRF_NONCLIENT);
        image.RestoreDC(state);
    }
    image.SelectObject(previous);
    ShowWindow(SW_HIDE);
    gd::Bitmap output(HBITMAP(pixels.GetSafeHandle()), nullptr);
    CLSID png{};
    CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png);
    if (output.Save(path.c_str(), &png) != gd::Ok) throw runtime_error("cannot save form image");
}
} // namespace trace
