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

gd::Bitmap& Frame::paint() {
    if (surface.resize(deviceW, deviceH)) panelDirty = contentDirty = dirty = true;
    auto& buffer = surface.bitmap();
    if (!contentDirty) return buffer;
    contentDirty = false;
    if (hub != Hub::Campus) {
        hits.clear();
        gd::Graphics g(&buffer);
        g.ScaleTransform(float(unit), float(unit));
        Draw d(g);
        renderHub(d);
        header(d);
        panelDirty = true;
        return buffer;
    }
    const int pixelsW = int(round(mapW() * unit)), pixelsH = deviceH - int(round(top * unit));
    if (dirty) {
        SceneView v;
        // 高分辨率拖动只减小三维底图，地名、图标、控件始终按屏幕原始分辨率绘制。
        bool motion = (dragging && moved && (rightDrag || press.action != Action::Seek)) || wheelMotion;
        pixelStep = motion && int64_t(pixelsW) * pixelsH > 2050000 ? 2 : 1;
        v.width = (pixelsW + pixelStep - 1) / pixelStep;
        v.height = (pixelsH + pixelStep - 1) / pixelStep;
        v.camera = camera;
        v.camera.scale *= unit / pixelStep;
        v.indoor = indoor;
        v.level = selected.level >= 1 && selected.level <= 4 ? selected.level : 0;
        v.heat = mode == Mode::Heat;
        v.totals = totals;
        v.target = indoor ? selected.zone : detail >= 0 ? records[detail].place : selected.place;
        scene.render(v, motion);
        ++sceneFrames;
        dirty = false;
    }
    markTime(0);
    surface.copyMap(scene.pixels(), pixelsW, pixelsH, pixelStep == 2);
    markTime(1);
    reuseTiles = (dragging && moved) || playing || wheelMotion || (mode == Mode::Route && !panelDirty);
    if (panelDirty) toolCache = {};
    if (pinCache.size() != places.size()) pinCache.resize(places.size());
    hits.clear();
    gd::Graphics g(&buffer);
    g.ScaleTransform(float(unit), float(unit));
    Draw d(g);
    auto saved = g.Save();
    g.SetClip(gd::RectF(0, float(top), float(mapW()), float(mapH())));
    if (mode == Mode::Route) drawPath(d);
    if (indoor)
        indoorLabels(d);
    else
        labels(d);
    markTime(2);
    mapTools(d);
    markTime(3);
    g.Restore(saved);
    // 拖动和时间轴上的位置变化不影响导航栏、列表和相关点击区域。
    if (panelDirty) {
        auto before = hits.size();
        header(d);
        sidebar(d);
        panelHits.assign(hits.begin() + before, hits.end());
        panelDirty = false;
        ++panelFrames;
    } else
        hits.insert(hits.end(), panelHits.begin(), panelHits.end());
    return buffer;
}

void Frame::present(HDC dc) {
    paint();
    markTime(4);
    surface.present(dc);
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
        const bool smoke = wcscmp(m_lpCmdLine, L"--smoke") == 0;
        const bool demonstration = smoke || wcscmp(m_lpCmdLine, L"--demo") == 0;
        const bool bench = wcscmp(m_lpCmdLine, L"--benchmark") == 0;
        const bool verifySoftware = wcscmp(m_lpCmdLine, L"--verify-software") == 0;
        const bool software = verifySoftware || wcscmp(m_lpCmdLine, L"--software") == 0;
        const bool testing = smoke || bench || verifySoftware || wcscmp(m_lpCmdLine, L"--verify") == 0;
        try {
            if (testing) {
                output = filesystem::temp_directory_path() /
                         (verifySoftware ? L"BJUT-Trace-CPU" : L"BJUT-Trace-Review");
                filesystem::create_directories(output);
            }
            if (!AfxOleInit()) throw runtime_error("COM initialization failed");
            gd::GdiplusStartupInput in;
            if (gd::GdiplusStartup(&token, &in, nullptr) != gd::Ok) throw runtime_error("GDI+ init failed");
            INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_STANDARD_CLASSES};
            InitCommonControlsEx(&controls);
            auto frame = new Frame();
            m_pMainWnd = frame;
            if (!frame->createWindow(testing, software, demonstration))
                throw runtime_error("MFC window init failed");
            if (smoke) {
                // 保留正常消息循环，在首个测试计时器回调中检查启动后的真实窗口。
                if (!frame->SetTimer(6, 100, nullptr)) throw runtime_error("startup probe unavailable");
                startupCheck = true;
                return TRUE;
            }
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
                if (output.empty()) return FALSE;
                ofstream file(output / L"checks.txt", ios::app);
                file << "ERROR  " << ex.what() << endl;
            } else {
                CString error;
                error.Format(L"无法启动拾迹，请检查本地数据目录和程序文件。\n%hs", ex.what());
                AfxMessageBox(error, MB_ICONERROR);
            }
            return FALSE;
        }
    }
    BOOL PreTranslateMessage(MSG* msg) override {
        if (startupCheck && msg->message == WM_TIMER && msg->wParam == 6 && m_pMainWnd &&
            msg->hwnd == m_pMainWnd->m_hWnd) {
            startupCheck = false;
            auto frame = static_cast<Frame*>(m_pMainWnd);
            frame->KillTimer(6);
            try {
                frame->verifyStartup(output);
            } catch (const exception& e) {
                ofstream file(output / L"startup.txt", ios::app);
                file << "ERROR  " << e.what() << endl;
                result = 1;
            }
            frame->PostMessage(WM_CLOSE);
            return TRUE;
        }
        return CWinApp::PreTranslateMessage(msg);
    }
    int ExitInstance() override {
        if (token) gd::GdiplusShutdown(token);
        CWinApp::ExitInstance();
        return result;
    }

private:
    bool startupCheck = false;
    filesystem::path output;
    ULONG_PTR token = 0;
    int result = 0;
};

App app;
} // namespace trace
