#include "Frame.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>

using namespace std;
namespace trace {
namespace gd = Gdiplus;

static CLSID pngEncoder() {
    UINT count = 0, size = 0;
    gd::GetImageEncodersSize(&count, &size);
    vector<BYTE> data(size);
    auto list = reinterpret_cast<gd::ImageCodecInfo*>(data.data());
    gd::GetImageEncoders(count, size, list);
    for (UINT i = 0; i < count; ++i)
        if (wcscmp(list[i].MimeType, L"image/png") == 0) return list[i].Clsid;
    throw runtime_error("No PNG encoder");
}

void Frame::paint(gd::Bitmap& buffer) {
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

// 离屏验证使用与窗口相同的渲染、拾取、相机和命令。只在 --verify 时运行。
bool Frame::verify(const wstring& folder) {
    snapshot = true;
    auto encoder = pngEncoder();
    auto output = filesystem::path(folder);
    ofstream log(output / L"checks.txt");
    auto ensure = [&](bool test, const string& title) {
        if (!test) throw runtime_error("Check failed: " + title);
        log << "PASS  " << title << endl;
    };
    auto save = [&](const wchar_t* name) {
        gd::Bitmap buffer(deviceW, deviceH, PixelFormat32bppRGB);
        paint(buffer);
        auto file = output / (wstring(name) + L".png");
        ensure(buffer.Save(file.c_str(), &encoder) == gd::Ok, "save " + file.filename().string());
    };
    auto click = [&](Action key, int value = 0) {
        for (const Hit& hit : hits) {
            if (hit.action != key || hit.arg != value) continue;
            auto p = hit.box.center();
            CPoint pos(int(p.x * unit), int(p.y * unit));
            startDrag(pos, false);
            endDrag(pos, false);
            return;
        }
        throw runtime_error("Missing control " + to_string(int(key)));
    };
    CRect client;
    GetClientRect(&client);
    ensure(savedCampus && deviceW == client.Width() && deviceH == client.Height(),
           "initial MFC layout matches client area");
    ensure(verifySheets(), "native sheet controls preserve validation and support cancel");
    save(L"native");
    layout(1600, 965, 1.);
    changeMode(Mode::Browse);
    save(L"overview");
    ensure(none_of(hits.begin(), hits.end(), [](const Hit& h) { return h.action == Action::Library; }),
           "campus overview prioritizes records and has no building shortcut");
    auto initial = camera;
    click(Action::View2);
    ensure(flat && camera.pitch == 90 && camera.yaw == 0, "north-up 2D");
    const auto northView = camera;
    save(L"north");
    auto p = project(places[placeIndex("library")].center, 0);
    ensure(objectAt(p) == placeIndex("library") + 1, "GPU pick through MFC");
    clickedMap(p);
    ensure(selected.place == placeIndex("library"), "building selection");
    save(L"building");
    click(Action::View3);
    click(Action::Locate, placeIndex("library"));
    ensure(!indoor && !flat && selected.place == placeIndex("library"), "zoom on campus without leaving map");
    save(L"nearby");
    // 和在地图上右拖、滚轮缩放相同，验证近景仍显示相邻地点。
    startDrag({460, 500}, true);
    OnMouseMove(MK_RBUTTON, {594, 389});
    endDrag({594, 389}, true);
    zoom(1.78, center());
    save(L"campus_detail");
    ensure(objectAt(project(places[selected.place].center, 37.6)) == selected.place + 1, "roof picks library");
    ensure(none_of(hits.begin(), hits.end(),
                   [](const Hit& h) { return h.action == Action::Place && h.arg == placeIndex("qiushi"); }),
           "plaza behind building has no label on roof");
    Camera nearby = camera;
    click(Action::Library);
    save(L"from_campus");
    click(Action::Back);
    ensure(!indoor && camera.yaw == nearby.yaw && camera.pitch == nearby.pitch &&
               camera.scale == nearby.scale && distance(camera.center, nearby.center) < 1e-8,
           "return resumes the same neighborhood and zoom level");
    action(Action::View2);
    action(Action::Home);
    save(L"returned");
    click(Action::Library);
    ensure(indoor && !selected.level, "floor stack");
    save(L"stack");
    click(Action::Floor, 2);
    ensure(selected.level == 2, "select second floor");
    save(L"floor");
    click(Action::Zone, zoneIndex("social4"));
    ensure(selected.zone == zoneIndex("social4") && shown.size() == 1, "select room");
    save(L"zone");
    click(Action::FilterKind, 2);
    ensure(shown.empty(), "empty state");
    save(L"empty");
    action(Action::FilterKind, 0);
    for (int f : {1, 3, 4}) {
        pickFloor(f);
        save((L"floor" + to_wstring(f)).c_str());
    }
    pickFloor(-2);
    ensure(shown.size() == 1, "floor unknown");
    save(L"unknown");
    pickFloor(-1);
    save(L"basement");
    backToMap();
    ensure(flat && !indoor && camera.yaw == 0., "restore campus after entering library");
    changeMode(Mode::Route);
    action(Action::View3);
    ensure(stops.size() == 4 && legs.size() == 3, "demo path");
    action(Action::Seek, 400);
    ensure(playback(legs, play).stop == 1, "pause between library entrances");
    save(L"pause");
    action(Action::Seek, 570);
    save(L"route");
    action(Action::Record, shown.front());
    addStop(placeIndex("gate_s"));
    ensure(detail == -1 && stops.size() == 5, "adding a stop restores route list");
    action(Action::ClearStops);
    ensure(stops.empty() && shown.empty(), "clear route");
    addStop(placeIndex("gate_w"));
    addStop(placeIndex("gate_west_e"));
    ensure(stops.size() == 1, "no false crossing");
    action(Action::ClearStops);
    addStop(placeIndex("t1"));
    addStop(placeIndex("library"));
    action(Action::RemoveStop, 0);
    ensure(stops.size() == 1 && legs.empty(), "undo stop");
    demoPath();
    changeMode(Mode::Heat);
    action(Action::View2);
    save(L"heat");
    changeMode(Mode::Browse);
    searchBox.SetWindowText(L"操场");
    ensure(matches.size() == 2, "both fields available");
    save(L"search");
    action(Action::Result, 0);
    ensure(selected.place == placeIndex("field_n"), "use search result");
    changeMode(Mode::Browse);
    action(Action::Record, 0);
    save(L"record");
    changeMode(Mode::Browse);
    ensure(flat && abs(camera.scale - northView.scale) < .01, "reset scale in 2D");
    action(Action::View3);
    ensure(!flat && abs(camera.scale - initial.scale) < .01, "reset scale in 3D");
    action(Action::Add);
    ensure(adding, "begin a local pin");
    save(L"adding");
    ensure(verifyMarker(), "native modal cancel and submit, floor and zone controls");
    save(L"marked");
    action(Action::Record, int(originalCount));
    save(L"temporary");
    click(Action::RemoveRecord);
    ensure(records.size() == originalCount && shown.size() == 1, "remove local pin");
    changeMode(Mode::Browse);
    // 物品名重复时保留来源记录，不能根据名称去猜用户点击的是哪一条。
    auto duplicate = records.front();
    duplicate.minutes = 60;
    records.push_back(duplicate);
    searchBox.SetWindowText(duplicate.item.c_str());
    ensure(matches.size() == 2, "both same-name objects are shown");
    action(Action::Result, 1);
    ensure(detail == int(originalCount), "select correct record for duplicate item names");
    action(Action::RemoveRecord);
    changeMode(Mode::Browse);
    action(Action::Hint);
    save(L"help");
    ensure(hitAt({mapW() - 83, top + 37}).action == Action::None, "help overlay ignores map commands");
    action(Action::Hint);
    layout(1060, 672, 1.);
    resetView();
    save(L"compact");
    action(Action::Route);
    save(L"compact_route");
    addStop(placeIndex("moon"));
    addStop(placeIndex("gate_s"));
    ensure(stops.size() == 6, "six stops fit the compact view");
    save(L"compact_full");
    action(Action::Browse);
    openLibrary(3);
    pickFloor(3);
    save(L"compact_floor");
    changeMode(Mode::Browse);
    layout(1920, 1000, 1.5);
    resetView();
    save(L"highdpi");
    return true;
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
            gd::GdiplusStartupInput in;
            if (gd::GdiplusStartup(&token, &in, nullptr) != gd::Ok) throw runtime_error("GDI+ init failed");
            INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_STANDARD_CLASSES};
            InitCommonControlsEx(&controls);
            auto frame = new Frame();
            m_pMainWnd = frame;
            if (!frame->createWindow()) throw runtime_error("MFC window init failed");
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
                error.Format(L"无法打开地图，请检查显卡的 OpenGL 支持。\n%hs", ex.what());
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
