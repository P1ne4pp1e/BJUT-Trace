#include "Frame.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <stdexcept>

using namespace std;
namespace trace {
namespace {
double cpuMilliseconds(bool threadOnly = false) {
    FILETIME creation{}, exitTime{}, kernel{}, user{};
    if (!(threadOnly ? GetThreadTimes(GetCurrentThread(), &creation, &exitTime, &kernel, &user)
                     : GetProcessTimes(GetCurrentProcess(), &creation, &exitTime, &kernel, &user)))
        throw runtime_error("cannot read process CPU usage");
    auto ticks = [](FILETIME t) { return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
    return double(ticks(kernel) + ticks(user)) / 10000.;
}
} // namespace

// 用真实 Windows 消息计时一次完整回放，和不受帧率限制的吞吐量分开记录。
// 窗口不显示，动画帧走正常 present，输出目标为同尺寸的内存设备上下文。
void Frame::measurePlayback(const wstring& folder, HDC output) {
    using Clock = chrono::steady_clock;
    ofstream log(filesystem::path(folder) / "timers.csv");
    if (!log) throw runtime_error("cannot write timer report");
    log << "scenario,elapsed_ms,presented,scene_redraws,panel_redraws,cpu_ms,ui_cpu_ms,fps,revision_checks,"
           "waits,messages\n"
        << fixed << setprecision(2);
    action(Action::Seek, 0);
    present(output);
    if (!SetTimer(3, 2500, nullptr)) throw runtime_error("timer unavailable");
    for (string scenario : {"playback", "idle", "idle_continued"}) {
        bool active = scenario == "playback";
        if (active) {
            action(Action::Play);
            present(output);
            if (!playing) throw runtime_error("playback not started");
        }
        auto start = Clock::now();
        auto before = cpuMilliseconds(), uiBefore = cpuMilliseconds(true);
        int waits = 0, events = 0;
        int scenes = sceneFrames, panels = panelFrames, frames = 0, polls = 0;
        auto limit = start + chrono::milliseconds(active ? 15000 : 3100);
        while (Clock::now() < limit && (!active || playing)) {
            ++waits;
            if (MsgWaitForMultipleObjectsEx(0, nullptr, 250, QS_ALLINPUT, MWMO_INPUTAVAILABLE) == WAIT_FAILED)
                throw runtime_error("timer dispatch failed");
            MSG msg{};
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                ++events;
                if (msg.message == WM_QUIT) throw runtime_error("benchmark window closed");
                if (msg.hwnd == m_hWnd && msg.message == WM_TIMER && msg.wParam == 3) ++polls;
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if (contentDirty) {
                present(output);
                ++frames;
            }
        }
        auto elapsed = chrono::duration<double, milli>(Clock::now() - start).count();
        log << scenario << ',' << elapsed << ',' << frames << ',' << (sceneFrames - scenes) << ','
            << (panelFrames - panels) << ',' << cpuMilliseconds() - before << ','
            << cpuMilliseconds(true) - uiBefore << ',' << frames * 1000. / elapsed << ',' << polls << ','
            << waits << ',' << events << endl;
        if (!polls || sceneFrames != scenes || panelFrames != panels)
            throw runtime_error("timer unnecessarily repainted map or panel");
        if (active ? playing || play != 1 || !frames : frames != 0)
            throw runtime_error("playback did not complete or idle redraw detected");
    }
    KillTimer(3);
    if (pending.valid()) {
        pending.wait();
        synchronize(false);
    }
}
} // namespace trace
