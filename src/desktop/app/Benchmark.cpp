#include "Frame.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <stdexcept>

using namespace std;
namespace trace {

// 一帧包含鼠标输入、相机、OpenGL、文字和界面合成，输出到同尺寸的内存 DC。
// 排除预热、磁盘和显示器刷新等待。保留样本，方便检查偶发掉帧。
void Frame::benchmark(const wstring& folder) {
    snapshot = true;
    records = sampleRecords();
    for (auto& p : records)
        p.day = today() - 1;
    ofstream report(filesystem::path(folder) / "frames.csv");
    ofstream raw(filesystem::path(folder) / "samples.csv");
    if (!report || !raw) throw runtime_error("cannot write timings");
    report << "scenario,width,height,dpi_scale,frames,mean_ms,p50_ms,p95_ms,max_ms,fps\n";
    raw << "scenario,width,frame,ms,scene,copy,labels,tools,panel,present\n";
    measuring = true;
    report << fixed << setprecision(2);
    for (const auto& [w, h, scale] :
         vector<tuple<int, int, double>>{{1600, 965, 1.0}, {1920, 1080, 1.25}, {3072, 1824, 2.0}}) {
        layout(w, h, scale);
        CClientDC screen(this);
        CDC dc;
        CBitmap target;
        if (!dc.CreateCompatibleDC(&screen) || !target.CreateCompatibleBitmap(&screen, w, h))
            throw runtime_error("cannot allocate timing surface");
        auto old = dc.SelectObject(&target);
        for (string name : {"orbit", "playback"}) {
            bool rotate = name == "orbit";
            changeMode(rotate ? Mode::Browse : Mode::Route);
            if (rotate)
                startDrag({440, 440}, true);
            else
                demoPath();
            auto mapFrames = sceneFrames;
            auto uiFrames = panelFrames;
            vector<double> ms;
            constexpr int samples = 150;
            ms.reserve(samples);
            array<array<double, 6>, samples> steps{};
            for (int i = -12; i < samples; ++i) {
                const auto start = chrono::steady_clock::now();
                if (rotate)
                    OnMouseMove(MK_RBUTTON, {460 + i * 3, int(440 + 85 * sin(i * .051))});
                else
                    action(Action::Seek, max(0, i) * 1000 / samples);
                present(dc.GetSafeHdc());
                GdiFlush();
                if (i >= 0) {
                    auto end = chrono::steady_clock::now();
                    ms.push_back(chrono::duration<double, milli>(end - start).count());
                    for (size_t k = 0; k < steps[i].size(); ++k) {
                        auto a = k == 0 ? start : stamp[k - 1];
                        auto b = k == stamp.size() ? end : stamp[k];
                        steps[i][k] = chrono::duration<double, milli>(b - a).count();
                    }
                }
            }
            if (sceneFrames - mapFrames != (rotate ? samples + 12 : 1) || panelFrames - uiFrames != 1)
                throw runtime_error("unexpected scene or panel update counts");
            if (rotate) endDrag({900, 440}, true);
            for (size_t i = 0; i < ms.size(); ++i) {
                raw << name << "," << w << "," << i << "," << ms[i];
                for (auto part : steps[i])
                    raw << "," << part;
                raw << '\n';
            }
            sort(ms.begin(), ms.end());
            double mean = accumulate(ms.begin(), ms.end(), 0.) / samples;
            report << name << "," << w << "," << h << "," << scale << "," << samples << "," << mean << ","
                   << ms[samples / 2] << "," << ms[samples * 95 / 100] << "," << ms.back() << "," << 1000 / mean
                   << endl;
        }
        if (w == 1920) measurePlayback(folder, dc.GetSafeHdc());
        dc.SelectObject(old);
    }
}
} // namespace trace
