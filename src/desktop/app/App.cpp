#include "Frame.h"
#include <afxdialogex.h>

using namespace std;
namespace trace {

class MarkDialog : public CDialogEx {
public:
    explicit MarkDialog(Location initial) : CDialogEx(201), chosen(initial) {}
    Record record{};

protected:
    void DoDataExchange(CDataExchange* exchange) override {
        CDialogEx::DoDataExchange(exchange);
        DDX_Control(exchange, 301, type);
        DDX_Control(exchange, 304, place);
        DDX_Control(exchange, 305, floorBox);
        DDX_Control(exchange, 306, areas);
    }

    BOOL OnInitDialog() override {
        CDialogEx::OnInitDialog();
        type.AddString(L"招领");
        type.AddString(L"寻物");
        type.SetCurSel(0);
        SYSTEMTIME now;
        GetLocalTime(&now);
        SetDlgItemText(302, clockText(now.wHour * 60 + now.wMinute).c_str());
        SendDlgItemMessage(302, EM_SETLIMITTEXT, 5);
        SendDlgItemMessage(303, EM_SETLIMITTEXT, 30);
        for (auto& p : places)
            place.AddString(p.name.c_str());
        place.SetCurSel(chosen.place);
        changedPlace();
        GetDlgItem(303)->SetFocus();
        return FALSE;
    }

    void OnOK() override {
        CString text, time;
        GetDlgItemText(302, time);
        GetDlgItemText(303, text);
        text.Trim();
        if (text.IsEmpty()) {
            MessageBox(L"请填写物品名称。", L"标记线索", MB_ICONINFORMATION);
            GetDlgItem(303)->SetFocus();
            return;
        }
        const int minutes = readTime(time.GetString());
        if (minutes < 0) {
            MessageBox(L"请输入有效的 24 小时时间，如 09:45。", L"标记线索", MB_ICONINFORMATION);
            GetDlgItem(302)->SetFocus();
            return;
        }
        record.item = text.GetString();
        record.minutes = minutes;
        record.place = place.GetCurSel();
        record.kind = type.GetCurSel() + 1;
        if (record.place == placeIndex("library")) {
            record.level = floors.at(floorBox.GetCurSel());
            if (areas.GetCurSel() > 0) record.zone = int(areas.GetItemData(areas.GetCurSel()));
        }
        CDialogEx::OnOK();
    }

    afx_msg void changedPlace() {
        bool lib = place.GetCurSel() == placeIndex("library");
        floorBox.ResetContent();
        int current = 0;
        if (lib) {
            for (int f : floors) {
                if (chosen.level == f) current = floorBox.GetCount();
                floorBox.AddString(levelName(f).c_str());
            }
        } else
            floorBox.AddString(L"仅关联地点");
        floorBox.SetCurSel(current);
        floorBox.EnableWindow(lib);
        changedLevel();
    }

    afx_msg void changedLevel() {
        areas.ResetContent();
        areas.AddString(L"不指定区域");
        int level = floors.at(floorBox.GetCurSel());
        int current = 0;
        for (int i = 0; i < int(zones.size()); ++i) {
            if (zones[i].level != level) continue;
            int j = areas.AddString(zones[i].name.c_str());
            areas.SetItemData(j, i);
            if (chosen.zone == i) current = j;
        }
        areas.SetCurSel(current);
        areas.EnableWindow(areas.GetCount() > 1);
    }
    DECLARE_MESSAGE_MAP()
private:
    const array<int, 7> floors{-2, -1, 1, 2, 3, 4, 5};
    Location chosen;
    CComboBox type, place, floorBox, areas;
};

BEGIN_MESSAGE_MAP(MarkDialog, CDialogEx)
ON_CBN_SELCHANGE(304, &MarkDialog::changedPlace)
ON_CBN_SELCHANGE(305, &MarkDialog::changedLevel)
END_MESSAGE_MAP()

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

bool Frame::createWindow() {
    HICON icon = AfxGetApp()->LoadIcon(1);
    auto cls = AfxRegisterWndClass(CS_HREDRAW | CS_VREDRAW, LoadCursor(nullptr, IDC_ARROW), nullptr, icon);
    RECT work{};
    SystemParametersInfo(SPI_GETWORKAREA, 0, &work, 0);
    double factor = GetDpiForSystem() / 96.;
    const int w = min(int(1510 * factor), int(work.right - work.left - 32));
    const int h = min(int(967 * factor), int(work.bottom - work.top - 32));
    int x = (work.left + work.right - w) / 2, y = (work.top + work.bottom - h) / 2;
    if (!Create(cls, L"拾迹  ·  北京工业大学平乐园校区    |    地图设计原型",
                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CRect(x, y, x + w, y + h)))
        return false;
    // 部分窗口首次显示时才收到 WM_SIZE。首帧和离屏校验都按实际可用面积排版。
    CRect client;
    GetClientRect(&client);
    layout(client.Width(), client.Height(), GetDpiForWindow(m_hWnd) / 96.);
    resetView();
    savedCampus = true;
    return true;
}

int Frame::OnCreate(LPCREATESTRUCT create) {
    if (CFrameWnd::OnCreate(create) == -1) return -1;
    // 单独的隐藏设备窗口承载离屏帧缓冲，避免 OpenGL 与 MFC 子控件争用绘图上下文。
    auto cls = AfxRegisterWndClass(CS_OWNDC);
    if (!renderHost.CreateEx(0, cls, L"", WS_POPUP, 0, 0, 32, 32, m_hWnd, nullptr)) return -1;
    scene.open(renderHost.GetSafeHwnd());
    if (!searchBox.Create(WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP, CRect(0, 0, 1, 1), this, 701))
        return -1;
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
    scene.close();
    if (renderHost.GetSafeHwnd()) renderHost.DestroyWindow();
    CFrameWnd::OnDestroy();
}

void Frame::layout(int w, int h, double zoomFactor) {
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

void Frame::redraw(bool updateScene) {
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
    redraw();
}

void Frame::filter() {
    Filter f;
    if (mode == Mode::Browse) static_cast<Location&>(f) = selected;
    f.kind = kind;
    if (period == 1) f.before = 719;
    if (period == 2) f.after = 720;
    f.along = mode == Mode::Route;
    f.radius = routeRadius();
    shown = visibleRecords(records, f, stops, network);
    totals.assign(places.size(), 0);
    for (int index : shown)
        ++totals[records[index].place];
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
        for (int i = 0; i < int(records.size()); ++i) {
            const auto& r = records[i];
            if (r.item.find(query) != wstring::npos) matches.push_back({{r.place, r.level, r.zone}, r.item, i});
        }
        adding = help = false;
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

void Frame::displayRecord(int index) {
    detail = index;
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

void Frame::placeRecord(Location location) {
    if (location.place < 0) return;
    MarkDialog dialog(location);
    if (dialog.DoModal() == IDOK) insertRecord(dialog.record);
}

void Frame::insertRecord(const Record& record) {
    adding = false;
    records.push_back(record);
    kind = period = 0;
    pickLocation(record, true);
    notice(L"已标记，仅本次打开有效");
}

// --verify 在弹窗首次显示前提交或取消，经过实际资源控件和 OnOK。
bool Frame::verifyMarker() {
    class Probe final : public MarkDialog {
    public:
        explicit Probe(bool save) : MarkDialog({placeIndex("t1")}), submit(save) {}
        BOOL OnInitDialog() override {
            MarkDialog::OnInitDialog();
            if (!submit) {
                OnCancel();
                return FALSE;
            }
            auto choose = [&](int id, int index) {
                SendDlgItemMessage(id, CB_SETCURSEL, index);
                SendMessage(WM_COMMAND, MAKEWPARAM(id, CBN_SELCHANGE), LPARAM(GetDlgItem(id)->GetSafeHwnd()));
            };
            choose(301, 1);
            choose(304, placeIndex("library"));
            choose(305, int(SendDlgItemMessage(305, CB_FINDSTRINGEXACT, WPARAM(-1), LPARAM(L"2F"))));
            int position =
                int(SendDlgItemMessage(306, CB_FINDSTRINGEXACT, WPARAM(-1), LPARAM(L"中文社科四区")));
            if (position < 1) {
                OnCancel();
                return FALSE;
            }
            choose(306, position);
            SetDlgItemText(302, L"09:45");
            SetDlgItemText(303, L"  临时测试物品  ");
            OnOK();
            return FALSE;
        }

    private:
        bool submit;
    };
    Probe cancel(false), accept(true);
    if (cancel.DoModal() != IDCANCEL || accept.DoModal() != IDOK) return false;
    const auto& r = accept.record;
    if (r.kind != 2 || r.item != L"临时测试物品" || r.minutes != 585 || r.place != placeIndex("library") ||
        r.level != 2 || r.zone != zoneIndex("social4"))
        return false;
    insertRecord(r);
    return records.size() == originalCount + 1 && selected.zone == r.zone && shown.size() == 2;
}

void Frame::action(Action what, int arg) {
    if (what != Action::Hint) help = false;
    message.clear();
    switch (what) {
    case Action::Browse: changeMode(Mode::Browse); break;
    case Action::Route: changeMode(Mode::Route); break;
    case Action::Heat: changeMode(Mode::Heat); break;
    case Action::ClearSearch: clearSearch(); break;
    case Action::Result: {
        if (arg < 0 && detail >= 0) {
            auto r = records.at(detail);
            openLibrary(r.level, r.zone);
            if (r.level > 0 && r.level <= 4) {
                flat = true;
                resetView();
            }
            break;
        }
        Result result = matches.at(arg);
        clearSearch();
        if (mode == Mode::Route)
            addStop(result.place);
        else {
            kind = period = 0;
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
    case Action::RemoveRecord:
        if (detail >= int(originalCount)) {
            clearSearch();
            records.erase(records.begin() + detail);
            detail = -1;
            filter();
        }
        break;
    case Action::DetailBack:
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
    case Action::Prev: page = max(0, page - 1); break;
    case Action::Next: page = min(pages - 1, page + 1); break;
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
            if (playing) SetTimer(1, 30, nullptr);
        }
        break;
    case Action::Seek:
        playing = false;
        play = clamp(arg / 1000., 0., 1.);
        break;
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
    case Action::Hint: help = !help; break;
    case Action::Add:
        clearSearch();
        playing = false;
        if (detail >= 0)
            placeRecord(records[detail]);
        else if (selected.place >= 0)
            placeRecord(selected);
        else
            adding = true;
        break;
    case Action::PinCancel: adding = false; break;
    default: break;
    }
    redraw(false);
}

void Frame::OnTimer(UINT_PTR id) {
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
    redraw(false);
}

Hit Frame::hitAt(Point p) const {
    for (auto it = hits.rbegin(); it != hits.rend(); ++it)
        if ((!help || it->action == Action::Hint) && it->box.has(p)) return *it;
    return {};
}

int Frame::objectAt(Point p) const {
    return inView(p) ? scene.pick(int(p.x * unit), int((p.y - top) * unit)) : 0;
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
    if (!inView(p)) return;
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
    if (right && (!inView(anchor) || help)) return;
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
    dragging = false;
    CFrameWnd::OnCaptureChanged(wnd);
}

void Frame::OnMouseMove(UINT, CPoint pos) {
    Point p = logical(pos);
    if (dragging) {
        Point diff = p - anchor;
        if (!moved && distance(p, anchor) <= 4) return;
        if (press.action == Action::Seek) {
            moved = true;
            action(Action::Seek, int((p.x - press.box.x) / press.box.w * 1000));
            return;
        }
        if (!inView(anchor) || help) return;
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
        redraw();
        return;
    }
    auto hit = hitAt(p);
    bool change = hit.action != hitAt(mouse).action || hit.arg != hitAt(mouse).arg;
    mouse = p;
    int code = hit.action == Action::None && inView(p) ? objectAt(p) : 0;
    if (hit.action != Action::None || code)
        ::SetCursor(LoadCursor(nullptr, IDC_HAND));
    else if (inView(p) && adding)
        ::SetCursor(LoadCursor(nullptr, IDC_CROSS));
    if (code != hover || change || code) {
        hover = code;
        redraw(false);
    }
}

BOOL Frame::OnMouseWheel(UINT, short delta, CPoint p) {
    ScreenToClient(&p);
    auto pt = logical(p);
    if (help) return TRUE;
    if (inView(pt))
        zoom(pow(1.145, double(delta) / 120), pt);
    else if (pt.x >= mapW())
        action(delta < 0 ? Action::Next : Action::Prev);
    return TRUE;
}

BOOL Frame::PreTranslateMessage(MSG* msg) {
    if (msg->message != WM_KEYDOWN) return CFrameWnd::PreTranslateMessage(msg);
    auto key = msg->wParam;
    if (key == VK_ESCAPE) {
        if (help)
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
