#include "Frame.h"
#include "Sheet.h"
#include <imm.h>
#pragma comment(lib, "imm32.lib")

using namespace std;
namespace trace {

BEGIN_MESSAGE_MAP(Frame, CFrameWnd)
ON_WM_CREATE()
ON_WM_SIZE()
ON_WM_GETMINMAXINFO()
ON_WM_DESTROY()
ON_WM_PAINT()
ON_WM_ERASEBKGND()
ON_WM_LBUTTONDOWN()
ON_WM_LBUTTONUP()
ON_WM_RBUTTONDOWN()
ON_WM_RBUTTONUP()
ON_WM_MOUSEMOVE()
ON_WM_MOUSEWHEEL()
ON_WM_CAPTURECHANGED()
ON_WM_TIMER()
ON_EN_CHANGE(701, &Frame::OnText)
ON_WM_CTLCOLOR()
END_MESSAGE_MAP()

bool Frame::createWindow(bool testing, bool software, bool demonstration) {
    forceSoftware = software;
    initWorkspace(testing, demonstration);
    HICON icon = AfxGetApp()->LoadIcon(1);
    auto cls = AfxRegisterWndClass(CS_HREDRAW | CS_VREDRAW, LoadCursor(nullptr, IDC_ARROW), nullptr, icon);
    RECT work{};
    SystemParametersInfo(SPI_GETWORKAREA, 0, &work, 0);
    double factor = GetDpiForSystem() / 96.;
    const int w = min(int(1510 * factor), int(work.right - work.left - 32));
    const int h = min(int(967 * factor), int(work.bottom - work.top - 32));
    int x = (work.left + work.right - w) / 2, y = (work.top + work.bottom - h) / 2;
    if (!Create(cls, L"拾迹  ·  北京工业大学校园失物招领", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                CRect(x, y, x + w, y + h)))
        return false;
    // 部分窗口首次显示时才收到 WM_SIZE。首帧和离屏校验都按实际可用面积排版。
    CRect client;
    GetClientRect(&client);
    layout(client.Width(), client.Height(), GetDpiForWindow(m_hWnd) / 96.);
    resetView();
    savedCampus = true;
    if (!testing) SetTimer(3, 2500, nullptr);
    if (demonstration) notice(L"已进入体验 · 点「我的」查看耳机匹配，点「体验中」切换身份");
    return true;
}

int Frame::OnCreate(LPCREATESTRUCT create) {
    if (CFrameWnd::OnCreate(create) == -1) return -1;
    // 单独的隐藏设备窗口承载离屏帧缓冲，避免 OpenGL 与 MFC 子控件争用绘图上下文。
    auto cls = AfxRegisterWndClass(CS_OWNDC);
    if (!forceSoftware && !renderHost.CreateEx(0, cls, L"", WS_POPUP, 0, 0, 32, 32, m_hWnd, nullptr))
        forceSoftware = true;
    scene.open(renderHost.GetSafeHwnd(), forceSoftware);
    if (!searchBox.Create(WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP, CRect(0, 0, 1, 1), this, 701))
        return -1;
    // 地图窗口只接收指令和快捷键，避免在视图获得焦点时激活输入法候选窗。
    // 搜索框与表单保留自己的输入上下文，可正常使用中文输入法。
    ImmAssociateContext(m_hWnd, nullptr);
    whiteBrush.CreateSolidBrush(RGB(255, 255, 255));
    searchBox.SetLimitText(48);
    searchBox.SendMessage(EM_SETCUEBANNER, TRUE, LPARAM(L"搜索地点、楼层或物品"));
    filter();
    return 0;
}

void Frame::OnGetMinMaxInfo(MINMAXINFO* info) {
    CFrameWnd::OnGetMinMaxInfo(info);
    info->ptMinTrackSize.x = 960;
    info->ptMinTrackSize.y = 635;
}

void Frame::OnDestroy() {
    closing = true;
    if (pending.valid()) pending.wait();
    workspace.reset();
    scene.close();
    if (renderHost.GetSafeHwnd()) renderHost.DestroyWindow();
    CFrameWnd::OnDestroy();
}

void Frame::layout(int w, int h, double zoomFactor) {
    panelDirty = contentDirty = true;
    pinCache.clear();
    toolCache = {};
    deviceW = w;
    deviceH = h;
    unit = max(.5, min({zoomFactor, w / 1060., h / 672.}));
    width = w / unit;
    height = h / unit;
    panel = clamp(width * .237, 300., 365.);
    if (editFont.GetSafeHandle()) {
        searchBox.SendMessage(WM_SETFONT, 0, FALSE);
        editFont.DeleteObject();
    }
    editFont.CreateFont(-int(round(15 * unit)), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                        L"Microsoft YaHei UI");
    searchBox.SetFont(&editFont, FALSE);
    searchBox.MoveWindow(int(63 * unit), int((top + 32) * unit), int(224 * unit), int(24 * unit));
    dirty = true;
}

void Frame::OnSize(UINT type, int cx, int cy) {
    CFrameWnd::OnSize(type, cx, cy);
    if (type == SIZE_MINIMIZED || cx < 40 || cy < 40 || !searchBox.GetSafeHwnd()) return;
    const auto previous = min(mapW(), mapH() * 1.7);
    const bool initial = !savedCampus;
    layout(cx, cy, GetDpiForWindow(m_hWnd) / 96.);
    if (initial) {
        resetView();
        savedCampus = true;
    } else {
        double ratio = min(mapW(), mapH() * 1.7) / previous;
        camera.scale *= ratio;
        savedOutside.scale *= ratio;
    }
    redraw();
}

HBRUSH Frame::OnCtlColor(CDC* dc, CWnd* wnd, UINT type) {
    if (wnd->GetSafeHwnd() == searchBox.GetSafeHwnd()) {
        dc->SetTextColor(RGB(23, 58, 59));
        dc->SetBkColor(RGB(255, 255, 255));
        return HBRUSH(whiteBrush.GetSafeHandle());
    }
    return CFrameWnd::OnCtlColor(dc, wnd, type);
}

void Frame::redrawMap(bool updateScene) {
    dirty |= updateScene;
    contentDirty = true;
    if (!snapshot && m_hWnd) {
        CRect viewport(0, int(top * unit), int(ceil(mapW() * unit)), deviceH);
        InvalidateRect(viewport, FALSE);
    }
}
void Frame::redraw(bool updateScene) {
    panelDirty = contentDirty = true;
    dirty |= updateScene;
    if (!snapshot && m_hWnd) Invalidate(FALSE);
}

void Frame::resetView() {
    if (indoor) {
        if (selected.level > 0 && selected.level <= 4)
            camera = {{50, 85},
                      1,
                      flat ? 0. : -20.,
                      flat ? 90. : 60.,
                      min((mapW() - 250) / 186., (mapH() - 170) / 186.)};
        else
            camera = {{50, 85}, 100, -33, 23, min((mapW() - 245) / 252., (mapH() - 116) / 278.)};
    } else if (flat) {
        camera = {{932, 714}, 0, 0, 90, min((mapW() - 84) / 1740., (mapH() - 150) / 1250.)};
    } else {
        camera = {{785, 747}, 3, -27, 47, min((mapW() - 70) / 1860., (mapH() - 116) / 1060.)};
    }
    redraw();
}

void Frame::zoom(double amount, Point fixed) {
    Point offset = fixed - center();
    Point before = camera.ground(offset);
    camera.scale = clamp(camera.scale * amount, indoor ? .65 : .15, indoor ? 14. : 9.);
    camera.center = camera.center + (before - camera.ground(offset));
    redrawMap(true);
}

void Frame::filter() {
    pinCache.clear();
    Filter f = extra;
    if (mode == Mode::Browse) static_cast<Location&>(f) = selected;
    f.kind = kind;
    if (period == 1) f.before = 719;
    if (period == 2) f.after = 720;
    f.along = mode == Mode::Route;
    f.radius = routeRadius();
    shown = visibleRecords(records, f, stops, network);
    totals.assign(places.size(), 0);
    signs.assign(places.size(), 0);
    zoneTotals.assign(zones.size(), 0);
    floorTotals.fill(0);
    for (int index : shown) {
        auto& r = records[index];
        ++totals[r.place];
        signs[r.place] |= r.kind;
        if (r.zone >= 0) ++zoneTotals[r.zone];
        if (r.level > 0 && r.level <= 4) ++floorTotals[r.level];
    }
    // 切到 B1 / 5F / 不详时仍显示分层总览，层号旁应保留其余楼层各自的计数。
    if (indoor && (f.level == -1 || f.level == -2 || f.level == 5)) {
        f.level = 0;
        for (int i : visibleRecords(records, f, stops, network)) {
            int level = records[i].level;
            if (level > 0 && level <= 4) ++floorTotals[level];
        }
    }
    page = 0;
    redraw();
}

void Frame::clearSearch() {
    if (!query.empty() || searchBox.GetWindowTextLength()) searchBox.SetWindowText(L"");
    query.clear();
    matches.clear();
    SetFocus();
}

void Frame::OnText() {
    CString value;
    searchBox.GetWindowText(value);
    value.Trim();
    query = value.GetString();
    matches.clear();
    if (!query.empty()) {
        matches = search(query);
        const ItemQuery keyword(query);
        for (int i = 0; i < int(records.size()); ++i) {
            const auto& r = records[i];
            if (r.isPublic() && keyword.matches(r)) matches.push_back({{r.place, r.level, r.zone}, r.item, i});
        }
        help = false;
        playing = false;
    }
    page = 0;
    redraw(false);
}

void Frame::notice(const wstring& text) {
    message = text;
    if (!snapshot) SetTimer(2, 3300, nullptr);
    redraw(false);
}

void Frame::changeMode(Mode to) {
    resetHub();
    extra = {};
    clearSearch();
    if (indoor) backToMap();
    selected = {};
    detail = -1;
    playing = adding = areaList = help = false;
    kind = period = 0;
    mode = to;
    if (mode == Mode::Route && !initializedRoute)
        demoPath();
    else if (mode == Mode::Route)
        refreshPath();
    resetView();
    filter();
}

void Frame::pickLocation(Location v, bool focus) {
    if (indoor) backToMap();
    if (mode == Mode::Route && !focus) {
        addStop(v.place);
        return;
    }
    detail = -1;
    selected = v;
    mode = Mode::Browse;
    areaList = false;
    if (v.level) {
        openLibrary(v.level, v.zone);
        return;
    }
    if (focus && v.place >= 0) {
        camera.center = places[v.place].center;
        camera.z = places[v.place].height * .48;
        camera.scale = max(camera.scale, min(mapW() / 555., mapH() / 385.));
    }
    filter();
}

void Frame::openLibrary(int level, int zone) {
    if (!indoor) {
        savedOutside = camera;
        oldFlat = flat;
    }
    selected = {placeIndex("library"), level, zone};
    clearSearch();
    flat = false;
    indoor = true;
    mode = Mode::Browse;
    playing = false;
    adding = areaList = false;
    detail = -1;
    resetView();
    filter();
}

void Frame::pickFloor(int floor) {
    selected = {placeIndex("library"), floor, -1};
    areaList = false;
    detail = -1;
    flat = floor >= 1 && floor <= 4;
    resetView();
    filter();
}

void Frame::backToMap() {
    if (!indoor) return;
    camera = savedOutside;
    flat = oldFlat;
    selected = {placeIndex("library")};
    detail = -1;
    areaList = indoor = false;
    filter();
}

void Frame::locate(int index) {
    if (index < 0 || index >= int(places.size())) return;
    camera.center = places[index].center;
    camera.scale = max(camera.scale, min(mapW() / 650., mapH() / 400.));
    camera.z = places[index].height * .5;
    redraw();
}

void Frame::displayRecord(int index, Hub origin, int source) {
    if (index < 0 || index >= int(records.size())) return;
    // 只有从匹配页打开的候选，才可在申请表里预选对应的寻物或招领。
    previousHub = origin;
    linkedId = source;
    detail = index;
    refreshPhoto();
    if (!indoor && mode != Mode::Route) locate(records[index].place);
    if (indoor) {
        selected = records[index];
        flat = selected.level >= 1 && selected.level <= 4;
        resetView();
    }
    redraw();
}

void Frame::refreshPath() {
    legs.clear();
    for (size_t i = 1; i < stops.size(); ++i)
        legs.push_back(network.route(stops[i - 1], stops[i]));
    play = 0;
    playing = false;
    initializedRoute = true;
    filter();
}

void Frame::demoPath() {
    demo = true;
    stops = {placeIndex("t1"), placeIndex("library"), placeIndex("olympic_dining"), placeIndex("field_s")};
    refreshPath();
}

void Frame::addStop(int index) {
    if (index < 0) return;
    if (stops.size() >= 6) {
        notice(L"一次可对照 6 个地点，请先移除一个");
        return;
    }
    if (!stops.empty() && stops.back() == index) {
        notice(L"这个地点已在路线末尾");
        return;
    }
    if (!stops.empty() && network.route(stops.back(), index).empty()) {
        notice(L"两区之间的过街路线待核实，请分区回顾");
        return;
    }
    demo = false;
    detail = -1;
    stops.push_back(index);
    refreshPath();
}

void Frame::action(Action what, int arg) {
    if (modal || closing) return;
    try {
        dispatch(what, arg);
    } catch (const UserError& e) {
        if (snapshot) throw;
        notice(e.text);
    } catch (const exception& e) {
        if (snapshot) throw;
        offline(e);
    }
}
void Frame::dispatch(Action what, int arg) {
    if (what != Action::Hint) help = false;
    message.clear();
    switch (what) {
    case Action::Browse: changeMode(Mode::Browse); break;
    case Action::Route: changeMode(Mode::Route); break;
    case Action::Heat: changeMode(Mode::Heat); break;
    case Action::ClearSearch: clearSearch(); break;
    case Action::ShowZone:
        if (detail >= 0) {
            // 此处只切换底图，右侧继续核对同一件物品和申请信息。
            const int current = detail;
            const auto& r = records.at(current);
            openLibrary(r.level, r.zone);
            displayRecord(current, previousHub, linkedId);
        }
        break;
    case Action::Result: {
        Result result = matches.at(arg);
        clearSearch();
        if (adding)
            placeRecord(result);
        else if (mode == Mode::Route)
            addStop(result.place);
        else {
            kind = period = 0;
            extra = {};
            pickLocation(result, true);
            if (result.record >= 0) displayRecord(result.record);
        }
        break;
    }
    case Action::Place:
        if (adding)
            placeRecord({arg});
        else
            pickLocation({arg}, false);
        break;
    case Action::Record: displayRecord(arg); break;
    case Action::PostStatus: changePost(PostAction(arg)); break;
    case Action::Account:
        if (data.me.id)
            openHub(Hub::Posts);
        else
            accountDialog();
        break;
    case Action::Profile: profileDialog(); break;
    case Action::Logout: signOut(); break;
    case Action::Connect: connectionDialog(); break;
    case Action::Practice: enterPractice(); break;
    case Action::SwitchUser: switchUser(arg); break;
    case Action::Leave: leaveWorkspace(); break;
    case Action::Filters: filterDialog(); break;
    case Action::PublishForm: placeRecord({}); break;
    case Action::Edit:
        if (detail >= 0) editPost(records.at(detail));
        break;
    case Action::Info:
    case Action::Photo: photoDetails(); break;
    case Action::DetailBack:
        if (previousHub != Hub::Campus) {
            openHub(previousHub);
            break;
        }
        linkedId = 0;
        detail = -1;
        filter();
        break;
    case Action::Locate:
        if (mode == Mode::Route)
            locate(arg);
        else
            pickLocation({arg}, true);
        break;
    case Action::AddStop: {
        int p = arg;
        if (mode != Mode::Route) {
            stops.clear();
            initializedRoute = true;
            changeMode(Mode::Route);
        }
        addStop(p);
        break;
    }
    case Action::Unselect:
        detail = -1;
        if (indoor)
            selected.zone = -1;
        else
            selected = {};
        filter();
        break;
    case Action::Library: openLibrary(); break;
    case Action::Back: backToMap(); break;
    case Action::Floor: pickFloor(arg); break;
    case Action::Zone:
        if (adding)
            placeRecord({placeIndex("library"), zones[arg].level, arg});
        else {
            if (selected.level != zones[arg].level) pickFloor(zones[arg].level);
            selected.zone = arg;
            detail = -1;
            areaList = false;
            filter();
        }
        break;
    case Action::AreaList:
        areaList = !areaList;
        page = 0;
        break;
    case Action::FilterKind:
        kind = arg;
        filter();
        break;
    case Action::FilterTime:
        period = arg;
        filter();
        break;
    case Action::Prev:
    case Action::Next: {
        auto& current = hub == Hub::Campus ? page : hubPage;
        const int pageBefore = current;
        current =
            clamp(current + (what == Action::Next ? 1 : -1), 0, (hub == Hub::Campus ? pages : hubPages) - 1);
        if (hub == Hub::Claims && current != pageBefore && current * claimsPerPage < int(rows.size()))
            claimId = data.claims[rows[current * claimsPerPage]].id;
        break;
    }
    case Action::RemoveStop:
        stops.erase(stops.begin() + arg);
        demo = false;
        refreshPath();
        break;
    case Action::ClearStops:
        demo = false;
        stops.clear();
        refreshPath();
        resetView();
        break;
    case Action::DemoStops:
        demoPath();
        resetView();
        break;
    case Action::Radius:
        radius = arg;
        filter();
        break;
    case Action::Play:
        if (stops.size() >= 2) {
            if (play >= 1) play = 0;
            playing = !playing;
            playTime = GetTickCount64();
            if (playing) SetTimer(1, 15, nullptr);
        }
        break;
    case Action::Seek:
        playing = false;
        play = clamp(arg / 1000., 0., 1.);
        redrawMap(false);
        return;
    case Action::View2:
    case Action::View3: {
        if (indoor && (selected.level < 1 || selected.level > 4) && what == Action::View2) {
            notice(L"请先选择有完整布局图的 1–4 层");
            break;
        }
        const bool change = flat != (what == Action::View2);
        flat = what == Action::View2;
        if (change) {
            auto previous = camera;
            resetView();
            if (!indoor && previous.scale > 1.25 * camera.scale && previous.scale > .9) {
                camera.center = previous.center;
                camera.scale = previous.scale;
            }
        }
        break;
    }
    case Action::Compass:
        camera.yaw = 0;
        redraw();
        break;
    case Action::Home: resetView(); break;
    case Action::ZoomIn: zoom(1.29, center()); break;
    case Action::ZoomOut: zoom(1 / 1.29, center()); break;
    case Action::Labels: showLabels = !showLabels; break;
    case Action::Hint:
        if (hub == Hub::Campus)
            help = !help;
        else
            showText(L"使用说明",
                     L"在我的发布中查看寻物和招领记录。智能匹配会列出同一物品的可能线索。\r\n\r\n向对方提交未公"
                     L"开的特征，核验通过后协商在校内公共场所交接。双方分别确认后，关联的线索将一起结束。");
        break;
    case Action::Add:
        if (!authorize()) break;
        clearSearch();
        playing = false;
        if (hub != Hub::Campus)
            placeRecord({});
        else if (mode == Mode::Route && !stops.empty())
            placeRecord({stops.back()});
        else if (detail >= 0)
            placeRecord(records[detail]);
        else if (selected.place >= 0)
            placeRecord(selected);
        else
            adding = true;
        break;
    case Action::PinCancel: adding = false; break;
    default: hubCommand(what, arg); break;
    }
    redraw(false);
}

void Frame::OnTimer(UINT_PTR id) {
    if (closing) return;
    if (id == 5) {
        KillTimer(5);
        wheelMotion = false;
        redrawMap(true);
        return;
    }
    if (id == 3 || id == 4) {
        if (!modal && !dragging && !IsIconic()) synchronize(false);
        return;
    }
    if (id == 2) {
        KillTimer(2);
        message.clear();
    } else if (id == 1 && playing) {
        auto now = GetTickCount64();
        play = min(1., play + double(now - playTime) / 9000.);
        playTime = now;
        if (play >= 1) playing = false;
    }
    if (!playing) KillTimer(1);
    if (id == 1 && hub == Hub::Campus)
        redrawMap(false);
    else
        redraw(false);
}

Hit Frame::hitAt(Point p) const {
    for (auto it = hits.rbegin(); it != hits.rend(); ++it)
        if ((!help || it->action == Action::Hint) && it->box.has(p)) return *it;
    return {};
}

int Frame::objectAt(Point p) const {
    return inView(p) ? scene.pick(int(p.x * unit / pixelStep), int((p.y - top) * unit / pixelStep)) : 0;
}

void Frame::clickedMap(Point p) {
    if (help) {
        action(Action::Hint);
        return;
    }
    if (!query.empty()) {
        clearSearch();
        return;
    }
    if (!inView(p) || hub != Hub::Campus) return;
    const int code = objectAt(p);
    if (indoor) {
        if (!code) return;
        if (code > 240)
            action(Action::Floor, code - 240);
        else if (selected.level < 1 || selected.level > 4)
            action(Action::Floor, zones[code - 1].level);
        else
            action(Action::Zone, code - 1);
        return;
    }
    if (code) {
        action(Action::Place, code - 1);
        return;
    }
    Point point = camera.ground(p - center());
    if (!onCampus(point)) {
        if (adding || mode == Mode::Route)
            notice(L"请在校园地块内选择地点");
        else
            action(Action::Unselect);
        return;
    }
    int nearest = -1;
    double best = 1e9;
    for (int i = 0; i < int(places.size()); ++i) {
        if ((places[i].center.x < 334) != (point.x < 334)) continue;
        auto d = distance(point, places[i].center);
        if (d < best) {
            best = d;
            nearest = i;
        }
    }
    if (nearest >= 0) {
        action(Action::Place, nearest);
        if (!adding && mode == Mode::Browse) notice(L"已关联附近地点，可点建筑重新选择");
    }
}

void Frame::startDrag(CPoint point, bool right) {
    SetFocus();
    anchor = logical(point);
    press = hitAt(anchor);
    if (right && (!inView(anchor) || help || hub != Hub::Campus)) return;
    dragging = true;
    rightDrag = right;
    atDown = camera;
    moved = false;
    SetCapture();
}

void Frame::endDrag(CPoint point, bool right) {
    if (!dragging || right != rightDrag) return;
    bool wasDrag = moved;
    dragging = false;
    ReleaseCapture();
    if (!right && !wasDrag) {
        Point p = logical(point);
        auto hit = hitAt(p);
        if (hit.action != Action::None && press.action == hit.action && press.arg == hit.arg) {
            int arg = hit.arg;
            if (hit.action == Action::Seek) arg = int((p.x - hit.box.x) / hit.box.w * 1000);
            action(hit.action, arg);
        } else if (press.action == Action::None)
            clickedMap(p);
    }
    redraw(wasDrag);
}

void Frame::OnLButtonDown(UINT, CPoint p) {
    startDrag(p, false);
}
void Frame::OnLButtonUp(UINT, CPoint p) {
    endDrag(p, false);
}
void Frame::OnRButtonDown(UINT, CPoint p) {
    startDrag(p, true);
}
void Frame::OnRButtonUp(UINT, CPoint p) {
    endDrag(p, true);
}

void Frame::OnCaptureChanged(CWnd* wnd) {
    if (dragging && moved) redraw();
    dragging = false;
    CFrameWnd::OnCaptureChanged(wnd);
}

void Frame::OnMouseMove(UINT, CPoint pos) {
    Point p = logical(pos);
    if (dragging) {
        Point diff = p - anchor;
        if (!moved && distance(p, anchor) <= 4) return;
        if (!rightDrag && press.action == Action::Seek) {
            moved = true;
            action(Action::Seek, int((p.x - press.box.x) / press.box.w * 1000));
            return;
        }
        if (!inView(anchor) || help || hub != Hub::Campus) return;
        moved = true;
        if (rightDrag) {
            flat = false;
            camera.yaw = fmod(atDown.yaw + diff.x * .36, 360.);
            camera.pitch = clamp(atDown.pitch + diff.y * .19, 14., 85.);
            ::SetCursor(LoadCursor(nullptr, IDC_SIZEALL));
        } else {
            auto now = atDown.ground(p - center()), old = atDown.ground(anchor - center());
            camera.center = atDown.center + (old - now);
            ::SetCursor(LoadCursor(nullptr, IDC_SIZEALL));
        }
        redrawMap(true);
        return;
    }
    bool mapHover = hub == Hub::Campus && inView(p) && inView(mouse);
    auto hit = hitAt(p);
    bool change = hit.action != hitAt(mouse).action || hit.arg != hitAt(mouse).arg;
    if (change) toolCache = {};
    mouse = p;
    int code = hub == Hub::Campus && hit.action == Action::None && inView(p)
                   ? scene.hoverId(int(p.x * unit / pixelStep), int((p.y - top) * unit / pixelStep))
                   : 0;
    if (hit.action != Action::None || code)
        ::SetCursor(LoadCursor(nullptr, IDC_HAND));
    else if (inView(p) && adding)
        ::SetCursor(LoadCursor(nullptr, IDC_CROSS));
    if (code != hover || change || code) {
        hover = code;
        if (mapHover)
            redrawMap(false);
        else
            redraw(false);
    }
}

BOOL Frame::OnMouseWheel(UINT, short delta, CPoint p) {
    ScreenToClient(&p);
    auto pt = logical(p);
    if (help) return TRUE;
    if (hub != Hub::Campus)
        action(delta < 0 ? Action::Next : Action::Prev);
    else if (inView(pt)) {
        wheelMotion = snapshot || SetTimer(5, 112, nullptr) != 0;
        zoom(pow(1.145, double(delta) / 120), pt);
    } else if (pt.x >= mapW())
        action(delta < 0 ? Action::Next : Action::Prev);
    return TRUE;
}

BOOL Frame::PreTranslateMessage(MSG* msg) {
    if (msg->message != WM_KEYDOWN) return CFrameWnd::PreTranslateMessage(msg);
    auto key = msg->wParam;
    if (key == VK_ESCAPE) {
        if (hub != Hub::Campus)
            resetHub();
        else if (help)
            action(Action::Hint);
        else if (!query.empty() || GetFocus() == &searchBox)
            clearSearch();
        else if (adding)
            action(Action::PinCancel);
        else if (detail >= 0)
            action(Action::DetailBack);
        else if (indoor && selected.zone >= 0)
            action(Action::Unselect);
        else if (indoor && selected.level)
            pickFloor(0);
        else if (indoor)
            action(Action::Back);
        else if (selected.place >= 0)
            action(Action::Unselect);
        else if (mode != Mode::Browse)
            action(Action::Browse);
        return TRUE;
    }
    if (key == VK_F5) {
        action(Action::Refresh);
        return TRUE;
    }
    if (key == 'N' && (::GetKeyState(VK_CONTROL) & 0x8000)) {
        action(Action::Add);
        return TRUE;
    }
    if (hub != Hub::Campus) {
        if (key == VK_F1) {
            action(Action::Hint);
            return TRUE;
        }
        if (key == VK_NEXT || key == VK_PRIOR) {
            action(key == VK_NEXT ? Action::Next : Action::Prev);
            return TRUE;
        }
        return CFrameWnd::PreTranslateMessage(msg);
    }
    if (key == 'F' && (::GetKeyState(VK_CONTROL) & 0x8000)) {
        searchBox.SetFocus();
        searchBox.SetSel(0, -1);
        return TRUE;
    }
    if (msg->hwnd == searchBox.GetSafeHwnd()) {
        if (key == VK_RETURN && !matches.empty()) {
            action(Action::Result);
            return TRUE;
        }
        return CFrameWnd::PreTranslateMessage(msg);
    }
    switch (key) {
    case VK_HOME: resetView(); break;
    case '2': action(Action::View2); break;
    case '3': action(Action::View3); break;
    case 'L': action(Action::Library); break;
    case 'R': action(Action::Route); break;
    case VK_SPACE:
        if (mode == Mode::Route) action(Action::Play);
        break;
    case VK_F1: action(Action::Hint); break;
    case VK_ADD:
    case VK_OEM_PLUS: action(Action::ZoomIn); break;
    case VK_SUBTRACT:
    case VK_OEM_MINUS: action(Action::ZoomOut); break;
    default: return CFrameWnd::PreTranslateMessage(msg);
    }
    return TRUE;
}
} // namespace trace
