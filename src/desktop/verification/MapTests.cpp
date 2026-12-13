#include "Frame.h"
#include "Sheet.h"
#include <imm.h>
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

void Frame::verifyStartup(const filesystem::path& folder) {
    ofstream log(folder / L"startup.txt");
    if (!log || !GetSafeHwnd() || !scratch || workspace->mode() != ModeOfUse::Practice ||
        data.me.login != L"lin" || records.size() != 19 || unread < 1 || !records.front().hasPhoto)
        throw runtime_error("demo startup failed");
    log << "PASS  MFC message loop, demo user, notification and embedded attachment" << endl;
    paint();
    MSG command{m_hWnd, WM_KEYDOWN, '2'};
    if (!PreTranslateMessage(&command) || !flat) throw runtime_error("2D command failed");
    paint();
    command.wParam = 'R';
    if (!PreTranslateMessage(&command) || mode != Mode::Route || stops.size() != 4)
        throw runtime_error("route command failed");
    paint();
    command.wParam = VK_ESCAPE;
    if (!PreTranslateMessage(&command) || mode != Mode::Browse) throw runtime_error("return to campus failed");
    log << "PASS  real window keyboard commands and initial drawing" << endl;
}

// 离屏验证使用与窗口相同的渲染、拾取、相机和命令。只在 --verify 时运行。
bool Frame::verify(const wstring& folder) {
    snapshot = true;
    reviewDirectory = folder;
    auto encoder = pngEncoder();
    auto output = filesystem::path(folder);
    ofstream log(output / L"checks.txt");
    auto ensure = [&](bool test, const string& title) {
        if (!test) throw runtime_error("Check failed: " + title);
        log << "PASS  " << title << endl;
    };
    auto save = [&](const wchar_t* name) {
        auto& buffer = paint();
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
    ensure(scene.ready() && (!forceSoftware || scene.software()),
           scene.software() ? "CPU map renderer" : "OpenGL map renderer");
    ensure(savedCampus && deviceW == client.Width() && deviceH == client.Height(),
           "initial MFC layout matches client area");
    // 如系统有输入上下文，确保地图获得焦点时关闭候选框没有影响搜索框。
    if (auto ime = ImmGetContext(searchBox.GetSafeHwnd())) {
        ImmReleaseContext(searchBox.GetSafeHwnd(), ime);
        ensure(ImmGetContext(m_hWnd) == nullptr, "IME enabled in search and detached from map");
    }
    ensure(verifySheets(), "native sheet controls preserve validation and support cancel");
    save(L"native");
    ensure(!data.me.id && records.empty() && !data.initialized, "first local run is clean");
    script = [&](Sheet& form) {
        form.capture((reviewDirectory / L"signup.png").wstring());
        form.set(401, L"trace.test");
        form.set(402, L"Test2026!");
        form.set(403, L"管理员");
        form.press(IDOK);
        require(!form.error.empty(), L"未校验密码确认");
        form.set(404, L"Test2026!");
        form.press(IDOK);
    };
    click(Action::Account);
    ensure(data.me.admin && data.me.name == L"管理员", "first account from native signup");
    script = [](Sheet& form) { form.press(IDOK); };
    action(Action::Logout);
    ensure(!data.me.id, "signed out of local account");
    script = [&](Sheet& form) {
        form.set(401, L"trace.test");
        form.set(402, L"Test2026!");
        form.press(IDOK);
    };
    action(Action::Account);
    ensure(data.me.admin, "local account signs in again");
    script = [](Sheet& form) { form.press(IDOK); };
    action(Action::Practice);
    ensure(records.size() == 19 && data.me.login == L"lin", "enter isolated, multi-account example");
    message.clear();
    auto originalCount = records.size();

    layout(1600, 965, 1.);
    changeMode(Mode::Browse);
    save(L"overview");
    auto frames = sceneFrames, panels = panelFrames;
    auto handle = paint().GetWidth();
    ensure(handle == UINT(deviceW) && sceneFrames == frames && panelFrames == panels,
           "a clean surface is reused");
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
    frames = sceneFrames;
    panels = panelFrames;
    action(Action::Seek, 570);
    save(L"route");
    ensure(sceneFrames == frames && panelFrames == panels, "timeline skips static panel and GL draws");
    ensure(hitAt({width - 80, 34}).action == Action::Add, "cached header still accepts clicks");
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
    auto created = records.at(detail);
    save(L"published");
    script = [](Sheet& form) { form.press(IDOK); };
    click(Action::PostStatus, int(PostAction::Withdraw));
    ensure(records.size() == originalCount + 1 && shown.size() == 1 &&
               lookup(created.id)->state == PostState::Withdrawn,
           "withdraw removes public pin but keeps history");
    changeMode(Mode::Browse);
    // 发布两条同名线索，保证选择使用记录编号而非物品名称。
    Record duplicate = created;
    duplicate.id = 0;
    duplicate.item = L"同名测试练习册";
    duplicate.minutes = 60;
    int earlier = send(SavePost{duplicate});
    duplicate.minutes = 200;
    send(SavePost{duplicate});
    searchBox.SetWindowText(duplicate.item.c_str());
    ensure(matches.size() == 2, "both same-name objects are shown");
    action(Action::Result, 1);
    ensure(detail >= 0 && records[detail].id == earlier, "select correct record for duplicate item names");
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
    layout(3073, 1825, 2.);
    action(Action::View3);
    resetView();
    startDrag({690, 699}, true);
    OnMouseMove(MK_RBUTTON, {815, 745});
    save(L"moving");
    int countTiles = tileRenders;
    OnMouseMove(MK_RBUTTON, {816, 745});
    paint();
    ensure(tileRenders - countTiles < 4 && hitAt({mapW() - 44, top + 42}).action == Action::View3,
           "moving labels reuse bitmaps and retain control hit areas");
    int library = placeIndex("library");
    auto roof = project(places[library].center, 37.6);
    auto movingPixels = scene.pixels().size();
    ensure(objectAt(roof) == library + 1, "odd-sized drag keeps labels and object ids aligned");
    endDrag({815, 745}, true);
    save(L"settled");
    ensure(scene.pixels().size() > 3 * movingPixels && objectAt(roof) == library + 1,
           "release restores full detail without changing the selected building");
    CPoint pointer(825, 600);
    ClientToScreen(&pointer);
    OnMouseWheel(0, WHEEL_DELTA, pointer);
    paint();
    ensure(scene.pixels().size() == movingPixels, "wheel uses motion resolution");
    OnTimer(5);
    paint();
    ensure(scene.pixels().size() > 3 * movingPixels, "wheel restores detail at rest");
    verifyBusiness(folder);
    log << "PASS  application workflow (see business.txt)" << endl;
    return true;
}

} // namespace trace
