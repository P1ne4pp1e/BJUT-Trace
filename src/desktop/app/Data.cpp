#include "Frame.h"
#include "Sheet.h"
#include <shlobj.h>
#include <afxdlgs.h>
#include <chrono>

using namespace std;
namespace trace {
namespace {
struct DuringModal {
    bool& flag;
    bool previous;
    explicit DuringModal(bool& value) : flag(value), previous(exchange(value, true)) {}
    ~DuringModal() { flag = previous; }
};
filesystem::path databasePath() {
    PWSTR path = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &path)))
        throw UserError(L"无法取得当前用户的本地数据目录");
    unique_ptr<wchar_t, decltype(&CoTaskMemFree)> allocated(path, CoTaskMemFree);
    return filesystem::path(path) / L"BJUT-Trace" / L"trace.db";
}
} // namespace
void Frame::initWorkspace(bool testing, bool demonstration) {
    if (testing) scratch = make_unique<ScratchFile>();
    auto file = testing ? scratch->path() : databasePath();
    workspace = demonstration ? make_unique<Workspace>(file, exampleImage()) : make_unique<Workspace>(file);
    data = workspace->read();
    unread = int(ranges::count(data.notices, false, &Notice::read));
}

int Frame::indexOf(int id) const {
    if (!id) return -1;
    auto it = ranges::find(records, id, &Record::id);
    return it == records.end() ? -1 : int(it - records.begin());
}
const Record* Frame::lookup(int id) const {
    auto index = indexOf(id);
    return index < 0 ? nullptr : &records[index];
}
const Claim* Frame::claim(int id) const {
    auto it = ranges::find(data.claims, id, &Claim::id);
    return it == data.claims.end() ? nullptr : &*it;
}
bool Frame::filtersSet() const {
    return extra.fromDay > 0 || extra.toDay < 999999 || !extra.category.empty() || !extra.item.empty();
}
void Frame::clearContext() {
    stops.clear();
    legs.clear();
    initializedRoute = demo = playing = false;
    radius = 1;
    preview = {};
    previewId = 0;
    sourceId = linkedId = claimId = claimFilter = 0;
    hubPage = 0;
    suggestions.clear();
    stats = {};
    hover = 0;
    help = false;
    detail = -1;
    message.clear();
    changeMode(Mode::Browse);
}

// 界面索引随排序变化。刷新前记住稳定的线索编号，防止选中同名的其他记录。
void Frame::install(Snapshot view, bool reset) {
    if (view.revision < 0) return;
    if (workspace->mode() == ModeOfUse::Hosting && !view.me.admin) workspace->stopSharing();
    ++generation;
    int selectedId = detail >= 0 ? records.at(detail).id : 0;
    int version = detail >= 0 ? records.at(detail).version : 0;
    int oldPage = page;
    reset = reset || (data.me.id && data.me.id != view.me.id);
    data = std::move(view);
    unread = int(ranges::count(data.notices, false, &Notice::read));
    if (reset) {
        clearContext();
    } else {
        detail = indexOf(selectedId);
        if (detail >= 0 && records[detail].version != version) {
            previewId = 0;
            refreshPhoto();
        } else if (detail < 0) {
            previewId = 0;
            preview = {};
        }
        filter();
        if (!query.empty()) OnText();
        page = oldPage;
    }
    updateHub();
    redraw();
}
int Frame::send(const Command& cmd) {
    DuringModal freeze(modal);
    auto parent = CWnd::FromHandle(::GetLastActivePopup(m_hWnd));
    auto result = runJob(parent, [&] { return workspace->submit(cmd); });
    install(std::move(result.view));
    return result.id;
}
void Frame::refreshPhoto() {
    if (detail < 0 || !records[detail].hasPhoto) {
        preview = {};
        previewId = 0;
        return;
    }
    int id = records[detail].id;
    if (previewId == id) return;
    preview = {};
    previewId = 0;
    DuringModal freeze(modal);
    try {
        preview = runJob(this, [=, this] { return decodeImage(workspace->photo(id), 1280); });
        previewId = id;
    } catch (const UserError& ex) {
        notice(ex.text);
    }
}
void Frame::offline(const exception& e) {
    OutputDebugStringA(e.what());
    if (workspace->mode() == ModeOfUse::Joined) {
        try {
            install(workspace->local(), true);
            notice(L"与主机的连接已中断，已返回本机。重连后请核对最后一次操作。");
        } catch (const exception& ex) {
            OutputDebugStringA(ex.what());
            MessageBox(L"连接中断，无法恢复本机数据库。请检查磁盘空间后重开。", L"拾迹", MB_ICONERROR);
            PostMessage(WM_CLOSE);
        }
    } else
        notice(L"操作未完成，请检查本地数据目录或网络设置");
}
void Frame::synchronize(bool refresh) {
    using namespace chrono_literals;
    if (closing) return;
    // 空闲时只读版本号。网络和数据库在后台执行，旧请求不能覆盖新账号的数据。
    try {
        if (pending.valid()) {
            if (!refresh && pending.wait_for(0ms) != future_status::ready) return;
            KillTimer(4);
            if (requested == generation)
                install(pending.get());
            else
                pending = future<Snapshot>{};
            if (!refresh) return;
        }
        if (refresh) {
            DuringModal freeze(modal);
            install(runJob(this, [&] { return workspace->read(); }));
            notice(L"已刷新");
        } else if (workspace->mode() != ModeOfUse::Practice) {
            requested = generation;
            pending =
                async(launch::async, [this, revision = data.revision] { return workspace->read(revision); });
            SetTimer(4, 75, nullptr);
        }
    } catch (const UserError& ex) {
        try {
            install(workspace->read());
            notice(ex.text);
        } catch (const exception& e) {
            offline(e);
        }
    } catch (const exception& e) {
        offline(e);
    }
}
filesystem::path Frame::chooseFile(CWnd* owner, bool saving, bool summaryOnly) {
    // 验证只代替系统文件选择步骤，读取、缩放、写入和导出沿用相同路径。
    if (snapshot && scratch) return exchange(nextFile, filesystem::path{});
    DuringModal freeze(modal);
    auto name = (summaryOnly ? L"Trace-summary-" : L"Trace-records-") + dateText(today()) + L".csv";
    CFileDialog picker(!saving, saving ? L"csv" : nullptr, saving ? name.c_str() : nullptr,
                       OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
                           (saving ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST | OFN_HIDEREADONLY),
                       saving ? L"CSV 文件 (*.csv)|*.csv||"
                              : L"照片 (*.jpg;*.jpeg;*.png;*.bmp)|*.jpg;*.jpeg;*.png;*.bmp||",
                       owner);
    if (picker.DoModal() != IDOK) return {};
    return filesystem::path(picker.GetPathName().GetString());
}
int Frame::form(Sheet& sheet) {
    DuringModal freeze(modal);
    playing = false;
    if (snapshot) {
        if (!script) throw runtime_error("unexpected interactive form during test");
        sheet.probe = exchange(script, {});
    }
    auto result = sheet.show();
    redraw(false);
    return result;
}
bool Frame::confirm(const wstring& heading, const wstring& note, const wstring& action, bool danger) {
    Sheet box(this, heading, 520, 178, note);
    box.footer(action, danger);
    return form(box) == IDOK;
}
void Frame::showText(const wstring& title, const wstring& text) {
    Sheet box(this, title, 590, 452);
    box.edit(301, {30, 78, 530, 274}, text, L"", max(64, int(text.size())), false, true, true);
    box.button(IDOK, {432, 386, 128, 40}, L"关闭", Pine, Paper);
    form(box);
}
} // namespace trace
