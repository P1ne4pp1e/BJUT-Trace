#include "Frame.h"
#include <afxole.h>
#pragma comment(                                                                                               \
    linker,                                                                                                    \
    "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <filesystem>
#include <fstream>
#include <stdexcept>

using namespace std;
namespace trace {
namespace gd = Gdiplus;

void Frame::paint(gd::Bitmap& buffer) {
    if (hub != Hub::Campus) {
        hits.clear();
        gd::Graphics g(&buffer);
        g.ScaleTransform(float(unit), float(unit));
        Draw d(g);
        renderHub(d);
        header(d);
        return;
    }
    const int pixelsW = int(round(mapW() * unit)), pixelsH = deviceH - int(round(top * unit));
    if (dirty) {
        SceneView v;
        v.width = pixelsW;
        v.height = pixelsH;
        v.camera = camera;
        v.camera.scale *= unit;
        v.indoor = indoor;
        v.level = selected.level >= 1 && selected.level <= 4 ? selected.level : 0;
        v.heat = mode == Mode::Heat;
        v.totals = totals;
        v.target = indoor ? selected.zone : detail >= 0 ? records[detail].place : selected.place;
        scene.render(v, dragging && moved);
        dirty = false;
    }
    hits.clear();
    gd::Graphics g(&buffer);
    g.Clear(gd::Color(Paper));
    gd::Bitmap map(pixelsW, pixelsH, pixelsW * 4, PixelFormat32bppRGB,
                   reinterpret_cast<BYTE*>(const_cast<DWORD*>(scene.pixels().data())));
    g.DrawImage(&map, 0, deviceH - pixelsH, pixelsW, pixelsH);
    g.ScaleTransform(float(unit), float(unit));
    Draw d(g);
    auto saved = g.Save();
    g.SetClip(gd::RectF(0, float(top), float(mapW()), float(mapH())));
    if (mode == Mode::Route) drawPath(d);
    if (indoor)
        indoorLabels(d);
    else
        labels(d);
    mapTools(d);
    g.Restore(saved);
    header(d);
    sidebar(d);
}

void Frame::present(HDC dc) {
    gd::Bitmap buffer(deviceW, deviceH, PixelFormat32bppRGB);
    paint(buffer);
    gd::Graphics output(dc);
    output.DrawImage(&buffer, 0, 0, deviceW, deviceH);
}

void Frame::OnPaint() {
    CPaintDC dc(this);
    if (!scene.ready() || !searchBox.GetSafeHwnd() || IsIconic()) return;
    try {
        present(dc.GetSafeHdc());
    } catch (const exception& ex) {
        CString error;
        error.Format(L"地图绘制失败。%hs", ex.what());
        PostMessage(WM_CLOSE);
        MessageBox(error, L"拾迹", MB_ICONERROR);
    }
}

class App final : public CWinApp {
public:
    BOOL InitInstance() override {
        CWinApp::InitInstance();
        const bool bench = wcscmp(m_lpCmdLine, L"--benchmark") == 0;
        const bool testing = bench || wcscmp(m_lpCmdLine, L"--verify") == 0;
        auto output = filesystem::temp_directory_path() / L"BJUT-Trace-Review";
        if (testing) filesystem::create_directories(output);
        try {
            if (!AfxOleInit()) throw runtime_error("COM initialization failed");
            gd::GdiplusStartupInput in;
            if (gd::GdiplusStartup(&token, &in, nullptr) != gd::Ok) throw runtime_error("GDI+ init failed");
            INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_STANDARD_CLASSES};
            InitCommonControlsEx(&controls);
            auto frame = new Frame();
            m_pMainWnd = frame;
            if (!frame->createWindow(testing)) throw runtime_error("MFC window init failed");
            if (testing) {
                if (bench)
                    frame->benchmark(output.wstring());
                else
                    frame->verify(output.wstring());
                frame->DestroyWindow();
                return FALSE;
            }
            frame->ShowWindow(m_nCmdShow);
            frame->UpdateWindow();
            return TRUE;
        } catch (const exception& ex) {
            result = 1;
            if (testing) {
                ofstream file(output / L"checks.txt", ios::app);
                file << "ERROR  " << ex.what() << endl;
            } else {
                CString error;
                error.Format(L"无法启动拾迹，请检查本地数据目录和显卡的 OpenGL 支持。\n%hs", ex.what());
                AfxMessageBox(error, MB_ICONERROR);
            }
            return FALSE;
        }
    }
    int ExitInstance() override {
        if (token) gd::GdiplusShutdown(token);
        CWinApp::ExitInstance();
        return result;
    }

private:
    ULONG_PTR token = 0;
    int result = 0;
};

App app;
} // namespace trace
