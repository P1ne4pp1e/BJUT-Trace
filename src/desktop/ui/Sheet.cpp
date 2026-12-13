#include "Sheet.h"
#include <cmath>
#include <stdexcept>

using namespace std;
namespace trace {
namespace gd = Gdiplus;
namespace {
class Progress final : public CDialogEx {
    function<bool()> complete;

public:
    Progress(CWnd* owner, function<bool()> ready) : CDialogEx(203, owner), complete(std::move(ready)) {}
    BOOL OnInitDialog() override {
        CDialogEx::OnInitDialog();
        CenterWindow();
        if (complete() || !SetTimer(1, 30, nullptr)) EndDialog(IDOK);
        return TRUE;
    }
    void OnCancel() override {}
    void OnOK() override {}
    afx_msg void OnTimer(UINT_PTR id) {
        if (complete()) {
            KillTimer(id);
            EndDialog(IDOK);
        }
    }
    DECLARE_MESSAGE_MAP()
};
BEGIN_MESSAGE_MAP(Progress, CDialogEx)
ON_WM_TIMER()
END_MESSAGE_MAP()
} // namespace
void waitUntil(CWnd* owner, function<bool()> ready) {
    Progress(owner, std::move(ready)).DoModal();
}

Bytes exampleImage() {
    HINSTANCE instance = AfxGetResourceHandle();
    auto entry = FindResource(instance, MAKEINTRESOURCE(103), RT_RCDATA);
    if (!entry) throw runtime_error("missing sample photo");
    auto data = static_cast<const BYTE*>(LockResource(LoadResource(instance, entry)));
    if (!data) throw runtime_error("cannot read sample photo");
    return Bytes(data, data + SizeofResource(instance, entry));
}
void drawPhoto(Draw& d, Box bounds, const PhotoPixels& photo) {
    if (photo.pixels.empty()) return;
    gd::Bitmap bitmap(photo.width, photo.height, 4 * photo.width, PixelFormat32bppARGB,
                      const_cast<BYTE*>(photo.pixels.data()));
    auto factor = min(bounds.w / photo.width, bounds.h / photo.height);
    float w = float(photo.width * factor), h = float(photo.height * factor);
    auto pos = bounds.center();
    d.g.DrawImage(&bitmap, gd::RectF(float(pos.x) - w * .5f, float(pos.y) - h * .5f, w, h));
}

BEGIN_MESSAGE_MAP(Sheet, CDialogEx)
ON_WM_PAINT()
ON_WM_ERASEBKGND()
ON_WM_DRAWITEM()
ON_WM_CTLCOLOR()
ON_WM_NCHITTEST()
END_MESSAGE_MAP()

Sheet::Sheet(CWnd* parent, wstring caption, double width, double height, wstring subtitle)
    : CDialogEx(202, parent), title(std::move(caption)), note(std::move(subtitle)), w(width), h(height) {}

void Sheet::label(Box b, const wstring& text, double size, Ink color, bool bold) {
    fields.push_back({Type::Label, 0, b, text, 0, color, size, bold});
}
void Sheet::edit(int id, Box b, const wstring& text, const wstring& cue, int limit, bool password,
                 bool multiline, bool readOnly) {
    Field f{Type::Edit, id, b, text};
    f.limit = limit;
    f.cue = cue;
    f.style = multiline ? ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL : ES_AUTOHSCROLL;
    if (password) f.style |= ES_PASSWORD;
    if (readOnly) f.style |= ES_READONLY;
    fields.push_back(std::move(f));
}
void Sheet::combo(int id, Box b, const vector<wstring>& options, int selected) {
    Field f{Type::Combo, id, b, {}};
    f.options = options;
    f.index = selected;
    fields.push_back(std::move(f));
}
void Sheet::check(int id, Box b, const wstring& text, bool selected) {
    fields.push_back({Type::Check, id, b, text, 0, Body, 14, false, int(selected)});
}
void Sheet::button(int id, Box b, const wstring& text, Ink bg, Ink fg) {
    fields.push_back({Type::Button, id, b, text, bg, fg});
}
void Sheet::footer(const wstring& submit, bool danger) {
    button(IDCANCEL, {w - 242, h - 65, 86, 39}, L"取消");
    button(IDOK, {w - 146, h - 65, 116, 39}, submit, danger ? Orange : Pine, Paper);
}
void Sheet::createField(Field& f) {
    if (f.type == Type::Label) return;
    Box b = f.box;
    auto px = [&](double value) { return int(round(value * scale)); };
    CRect place(px(b.x), px(b.y), px(b.x + b.w), px(b.y + b.h));
    const DWORD flags = WS_CHILD | WS_VISIBLE | WS_TABSTOP;
    auto handle = [&] { return GetDlgItem(f.id); };
    bool created = false;
    if (f.type == Type::Edit) {
        auto control = make_unique<CEdit>();
        place.DeflateRect(px(10), px(7));
        created = control->Create(flags | f.style, place, this, f.id) != FALSE;
        f.control = std::move(control);
    } else if (f.type == Type::Combo) {
        auto control = make_unique<CComboBox>();
        place.bottom = place.top + px(300);
        created = control->Create(flags | CBS_DROPDOWNLIST | WS_VSCROLL, place, this, f.id) != FALSE;
        f.control = std::move(control);
    } else {
        auto control = make_unique<CButton>();
        const DWORD style = f.type == Type::Check ? BS_AUTOCHECKBOX : BS_OWNERDRAW;
        created = control->Create(f.text.c_str(), flags | style, place, this, f.id) != FALSE;
        f.control = std::move(control);
    }
    if (!created) throw runtime_error("failed to create native input");
    f.control->SetFont(&font, FALSE);
    if (f.type == Type::Edit) {
        handle()->SendMessage(EM_SETLIMITTEXT, f.limit);
        set(f.id, f.text);
        if (!f.cue.empty()) handle()->SendMessage(EM_SETCUEBANNER, TRUE, LPARAM(f.cue.c_str()));
    } else if (f.type == Type::Combo) {
        SendDlgItemMessage(f.id, CB_SETITEMHEIGHT, WPARAM(-1), max(14, px(b.h) - 6));
        SendDlgItemMessage(f.id, CB_SETDROPPEDWIDTH, px(max(180., b.w)));
        replace(f.id, f.options, f.index);
    } else if (f.type == Type::Check)
        tick(f.id, f.index != 0);
}
BOOL Sheet::OnInitDialog() {
    CDialogEx::OnInitDialog();
    try {
        SetWindowText(title.c_str());
        CRect outer, inside;
        GetWindowRect(&outer);
        GetClientRect(&inside);
        CWnd* owner = GetParent();
        MONITORINFO mi{sizeof(mi)};
        GetMonitorInfo(MonitorFromWindow(owner->GetSafeHwnd(), MONITOR_DEFAULTTONEAREST), &mi);
        CRect work(mi.rcWork);
        scale =
            max(.5, min({GetDpiForWindow(m_hWnd) / 96., (work.Width() - 48.) / w, (work.Height() - 54.) / h}));
        int frameW = int(round(w * scale)) + outer.Width() - inside.Width();
        int frameH = int(round(h * scale)) + outer.Height() - inside.Height();
        SetWindowPos(nullptr, 0, 0, frameW, frameH, SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE);
        CenterWindow(owner);
        font.CreateFont(-int(round(15 * scale)), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                        L"Microsoft YaHei UI");
        background.CreateSolidBrush(RGB(255, 255, 255));
        for (auto& f : fields)
            createField(f);
        ready = true;
        if (init) init();
        if (probe) {
            probe(*this);
            if (!closed) throw runtime_error("dialog test did not finish: " + utf8(title) + ", " + utf8(error));
            return FALSE;
        }
        for (auto& f : fields) {
            if (f.control && f.control->IsWindowEnabled() && (f.type == Type::Edit || f.type == Type::Combo)) {
                f.control->SetFocus();
                if (f.type == Type::Edit) f.control->SendMessage(EM_SETSEL, 0, -1);
                return FALSE;
            }
        }
        if (GetDlgItem(IDOK)) {
            GetDlgItem(IDOK)->SetFocus();
            return FALSE;
        }
        return TRUE;
    } catch (...) {
        exception = current_exception();
        finish(IDCANCEL);
        return FALSE;
    }
}
void Sheet::enable(int id, bool flag) {
    GetDlgItem(id)->EnableWindow(flag);
}
wstring Sheet::value(int id) {
    CString text;
    GetDlgItemText(id, text);
    return text.GetString();
}
void Sheet::set(int id, const wstring& text) {
    SetDlgItemText(id, text.c_str());
}
bool Sheet::ticked(int id) const {
    return IsDlgButtonChecked(id) == BST_CHECKED;
}
void Sheet::tick(int id, bool checked) {
    CheckDlgButton(id, checked ? BST_CHECKED : BST_UNCHECKED);
}
int Sheet::choice(int id) {
    return int(SendDlgItemMessage(id, CB_GETCURSEL));
}
void Sheet::choose(int id, int index) {
    SendDlgItemMessage(id, CB_SETCURSEL, index);
    SendMessage(WM_COMMAND, MAKEWPARAM(id, CBN_SELCHANGE), LPARAM(GetDlgItem(id)->GetSafeHwnd()));
}
void Sheet::replace(int id, const vector<wstring>& options, int selected) {
    SendDlgItemMessage(id, CB_RESETCONTENT);
    for (auto& s : options)
        SendDlgItemMessage(id, CB_ADDSTRING, 0, LPARAM(s.c_str()));
    SendDlgItemMessage(id, CB_SETCURSEL, selected);
}
void Sheet::press(int id) {
    if (!GetDlgItem(id)) throw runtime_error("missing native action");
    if (GetDlgItem(id)->IsWindowEnabled()) SendDlgItemMessage(id, BM_CLICK);
}
void Sheet::invoke(const function<void()>& action) {
    error.clear();
    try {
        action();
    } catch (const UserError& e) {
        error = e.text;
    } catch (...) {
        exception = current_exception();
        finish(IDCANCEL);
    }
    if (!closed) Invalidate(FALSE);
}
void Sheet::OnOK() {
    if (GetDlgItem(IDOK) && GetDlgItem(IDOK)->IsWindowEnabled())
        invoke([&] {
            if (accept) accept();
            if (!closed) finish(IDOK);
        });
}
void Sheet::OnCancel() {
    finish(IDCANCEL);
}
BOOL Sheet::OnCommand(WPARAM wParam, LPARAM lParam) {
    int id = LOWORD(wParam), event = HIWORD(wParam);
    if (!ready || id == IDOK || id == IDCANCEL) return CDialogEx::OnCommand(wParam, lParam);
    if (event == CBN_SELCHANGE || event == BN_CLICKED) {
        if (changed) invoke([&] { changed(id); });
        return TRUE;
    }
    if (event == EN_SETFOCUS || event == EN_KILLFOCUS) Invalidate(FALSE);
    return CDialogEx::OnCommand(wParam, lParam);
}
void Sheet::finish(int result) {
    if (closed) return;
    closed = true;
    EndDialog(result);
}
int Sheet::show() {
    int result = int(DoModal());
    if (exception) rethrow_exception(exception);
    if (result < 0) throw runtime_error("could not open native dialog");
    return result;
}
HBRUSH Sheet::OnCtlColor(CDC* dc, CWnd* wnd, UINT type) {
    if (background.GetSafeHandle() &&
        (type == CTLCOLOR_EDIT || type == CTLCOLOR_BTN || type == CTLCOLOR_STATIC)) {
        dc->SetBkColor(RGB(255, 255, 255));
        dc->SetTextColor(RGB(24, 53, 58));
        return HBRUSH(background.GetSafeHandle());
    }
    return CDialogEx::OnCtlColor(dc, wnd, type);
}
LRESULT Sheet::OnNcHitTest(CPoint point) {
    auto hit = CDialogEx::OnNcHitTest(point);
    ScreenToClient(&point);
    return hit == HTCLIENT && point.y < 62 * scale ? HTCAPTION : hit;
}
void Sheet::OnDrawItem(int id, LPDRAWITEMSTRUCT item) {
    auto pos = ranges::find_if(fields, [&](auto& f) { return f.type == Type::Button && f.id == id; });
    if (pos == fields.end()) {
        CDialogEx::OnDrawItem(id, item);
        return;
    }
    gd::Graphics g(item->hDC);
    g.Clear(gd::Color(Paper));
    g.ScaleTransform(float(scale), float(scale));
    Draw d(g);
    bool disabled = (item->itemState & ODS_DISABLED) != 0;
    Box box{0, 0, pos->box.w, pos->box.h};
    d.rect(box, disabled ? Mist : pos->bg, 8);
    if (item->itemState & ODS_SELECTED) d.rect(box, 0x22014D4B, 8);
    if ((item->itemState & ODS_FOCUS) && !(item->itemState & ODS_NOFOCUSRECT))
        d.rect(box.pad(-2.5), 0, 7, 0x8D6CB8AC, 1.4);
    d.text(value(id), box, 14, disabled ? Muted : pos->fg, true, 1);
}
void Sheet::render(HDC dc) {
    gd::Graphics graphics(dc);
    graphics.ScaleTransform(float(scale), float(scale));
    Draw d(graphics);
    d.rect({0, 0, w + 1, h + 1}, Paper);
    d.rect({0, 0, w + 1, 5}, Teal);
    d.text(title, {30, 20, w - 60, 37}, 22, Pine, true);
    d.text(note, {30, 56, w - 60, 24}, 13, Muted);
    for (auto& f : fields) {
        if (f.type == Type::Label) d.text(f.text, f.box, f.font, f.fg, f.bold);
        if (f.type == Type::Edit) {
            bool focused = GetFocus() == f.control.get();
            d.rect(f.box, Paper, 7, focused ? Teal : 0xFFC8DADA, focused ? 1.6 : 1.);
        }
    }
    if (custom) custom(d);
    if (!error.empty()) {
        d.rect({21, h - 102, w - 42, 30}, Peach, 7);
        d.text(error, {30, h - 102, w - 60, 30}, 13, Orange, true);
    }
}
void Sheet::OnPaint() {
    CPaintDC dc(this);
    render(dc.GetSafeHdc());
}
void Sheet::capture(const wstring& path) {
    // 测试使用实际控件的 WM_PRINTCLIENT。只读取当前窗口自身的内容。
    CRect rect;
    GetClientRect(&rect);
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
    gd::Bitmap output(HBITMAP(pixels.GetSafeHandle()), nullptr);
    CLSID png{};
    CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png);
    if (output.Save(path.c_str(), &png) != gd::Ok) throw runtime_error("cannot save form image");
}
} // namespace trace
