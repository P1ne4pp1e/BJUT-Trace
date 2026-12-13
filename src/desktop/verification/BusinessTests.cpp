#include "Frame.h"
#include "Sheet.h"
#include <fstream>
using namespace std;
namespace trace {
void Frame::verifyBusiness(const wstring& folder) {
    auto root = filesystem::path(folder);
    ofstream log(root / L"business.txt");
    auto check = [&](bool ok, const string& desc) {
        if (!ok) throw runtime_error("MFC workflow failed: " + desc);
        log << "PASS  " << desc << endl;
    };
    auto draw = [&](wstring name = L"") {
        Gdiplus::Bitmap canvas(deviceW, deviceH, PixelFormat32bppRGB);
        paint(canvas);
        if (name.empty()) return;
        CLSID png{};
        CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png);
        if (canvas.Save((root / (name + L".png")).c_str(), &png) != Gdiplus::Ok)
            throw runtime_error("screenshot failed");
    };
    auto click = [&](Action command, int arg = 0) {
        draw();
        auto hit = ranges::find_if(hits, [&](auto& h) { return h.action == command && h.arg == arg; });
        if (hit == hits.end())
            throw runtime_error("MFC workflow missing button " + to_string(int(command)) + " / " +
                                to_string(arg));
        auto point = hit->box.center();
        CPoint p(int(point.x * unit), int(point.y * unit));
        startDrag(p, false);
        endDrag(p, false);
    };
    auto ok = [](Sheet& d) { d.press(IDOK); };
    layout(1520, 920, 1.);
    changeMode(Mode::Browse);
    int found = records.front().id;
    auto mine = ranges::find_if(records, [&](auto& r) { return !r.route.empty(); })->id;
    script = [](Sheet& box) {
        box.choose(308, 1);
        box.set(303, L"耳机");
        box.press(IDOK);
    };
    click(Action::Filters);
    check(shown.size() == 2, "filter applies category and keyword");
    changeMode(Mode::Browse);
    click(Action::Account);
    draw(L"posts");
    click(Action::Hub, int(Hub::Matches));
    check(sourceId == mine && suggestions.front().id == found, "match ranking from my published route");
    draw(L"recommendations");
    click(Action::Follow, found);
    check(detail >= 0 && previewId == found && linkedId == mine,
          "photo and match linkage reach the correct record");
    draw(L"earbuds");
    click(Action::Favorite, found);
    check(data.favorites.size() == 1, "save favorite through the sidebar");
    script = [&](Sheet& box) {
        box.set(410, L"短");
        box.press(IDOK);
        require(!box.error.empty(), L"核验说明长度校验失败");
        box.set(410, L"右耳背面贴有一颗蓝色小星星。");
        box.capture((root / L"proof.png").wstring());
        box.press(IDOK);
    };
    click(Action::Apply, found);
    int application = claimId;
    check(hub == Hub::Claims && claim(application) && claim(application)->linked == mine,
          "claim submitted with private proof and linked post");
    draw(L"request");
    script = [](Sheet& d) { d.press(461); };
    click(Action::Connect);
    check(data.me.login == L"zhou" && detail < 0 && data.favorites.empty(),
          "account switch clears private state");
    click(Action::Account);
    click(Action::Hub, int(Hub::Claims));
    check(claimId == application && claim(application)->owner == data.me.id, "publisher reviews inbound claim");
    script = ok;
    click(Action::Decide, int(Decision::Approve));
    script = [](Sheet& box) {
        box.set(410, L"请在图书馆二楼服务台旁见面。");
        box.press(IDOK);
    };
    click(Action::SendChat);
    check(claim(application)->messages.size() == 1, "send a private handoff message");
    draw(L"exchange");
    script = ok;
    click(Action::Decide, int(Decision::Confirm));
    check(claim(application)->ownerOK && !claim(application)->applicantOK,
          "single confirmation does not finish exchange");
    script = [](Sheet& d) { d.press(460); };
    click(Action::Connect);
    click(Action::Account);
    click(Action::Hub, int(Hub::Inbox));
    check(unread > 0, "notice arrives for other user");
    draw(L"inbox");
    click(Action::ReadAll);
    check(unread == 0, "mark notifications read");
    click(Action::Hub, int(Hub::Claims));
    script = ok;
    click(Action::Decide, int(Decision::Confirm));
    check(claim(application)->state == ClaimState::Done && lookup(mine)->state == PostState::Returned,
          "dual handoff removes matched posts");
    draw(L"completed");
    script = [](Sheet& box) { box.press(462); };
    click(Action::Connect);
    click(Action::Account);
    click(Action::Hub, int(Hub::Statistics));
    check(stats.returned == 2 && data.claims.empty(), "statistics and private conversations are separate");
    draw(L"statistics");
    layout(1060, 672, 1.);
    draw(L"compact_statistics");
    click(Action::Hub, int(Hub::Accounts));
    draw(L"members");
    script = ok;
    click(Action::Logout);
    check(workspace->mode() == ModeOfUse::Local && records.empty() && data.initialized,
          "demo exit returns to original database");
    log << "ALL MFC WORKFLOWS PASSED" << endl;
}
} // namespace trace
