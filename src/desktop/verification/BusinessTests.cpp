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
        auto& canvas = paint();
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
    // 重新载入原始体验库，避免上一组同名、撤下测试污染统计。
    script = ok;
    action(Action::Leave);
    action(Action::Practice);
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
    check(suggestions.front().points == array<int, 6>{18, 25, 10, 0, 21, 15} && suggestions.front().score == 89,
          "explain the 89-point library recommendation with its private route");
    draw(L"recommendations");
    layout(1060, 672, 1.);
    draw(L"compact_match");
    script = [&](Sheet& box) {
        box.capture((root / L"score.png").wstring());
        box.press(IDOK);
    };
    click(Action::Score, found);
    check(hub == Hub::Matches && sourceId == mine, "compact score detail returns to the original match");
    layout(1520, 920, 1.);
    click(Action::Follow, found);
    check(detail >= 0 && previewId == found && linkedId == mine,
          "photo and match linkage reach the correct record");
    draw(L"earbuds");
    layout(1060, 672, 1.);
    resetView();
    draw(L"compact_photo");
    script = [&](Sheet& box) {
        box.capture((root / L"details.png").wstring());
        box.press(IDOK);
    };
    click(Action::Info);
    layout(1520, 920, 1.);
    resetView();
    click(Action::Favorite, found);
    check(data.favorites.size() == 1, "save favorite through the sidebar");
    click(Action::ShowZone);
    check(indoor && flat && selected.zone == zoneIndex("social4") && detail == indexOf(found) &&
              previewId == found && linkedId == mine,
          "looking up the library zone keeps the matched post, photo and claim link");
    draw(L"matched_zone");
    click(Action::DetailBack);
    check(hub == Hub::Matches && sourceId == mine, "return from the zone to the original recommendations");
    click(Action::Follow, found);
    searchBox.SetWindowText(L"银灰色校园卡套");
    click(Action::Result, 0);
    check(detail >= 0 && records[detail].item == L"银灰色校园卡套" && !linkedId && previousHub == Hub::Campus,
          "a different search result never inherits the previous match");
    click(Action::Account);
    click(Action::Hub, int(Hub::Matches));
    click(Action::Follow, found);
    click(Action::ShowZone);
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
    click(Action::ClaimFilter, 1);
    click(Action::OpenClaim, application);
    check(claimFilter == 1 && claimId == application, "opening a card preserves the received filter");
    script = ok;
    click(Action::Decide, int(Decision::Approve));
    script = [](Sheet& box) {
        box.set(410, L"请在图书馆二楼服务台旁见面。");
        box.press(IDOK);
    };
    click(Action::SendChat);
    check(claim(application)->messages.size() == 1, "send a private handoff message");
    OnTimer(2);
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
    int before = unread;
    click(Action::SeeNotice, data.notices.front().id);
    check(hub == Hub::Claims && unread == before - 1, "opening a notice marks just that notice read");
    click(Action::Hub, int(Hub::Inbox));
    click(Action::ReadAll);
    check(unread == 0, "mark notifications read");
    click(Action::Hub, int(Hub::Claims));
    script = ok;
    click(Action::Decide, int(Decision::Confirm));
    check(claim(application)->state == ClaimState::Done && lookup(mine)->state == PostState::Returned,
          "dual handoff removes matched posts");
    draw(L"completed");
    click(Action::Browse);
    int flagged = ranges::find_if(records, [&](const Record& r) {
                      return r.owner != data.me.id && r.state == PostState::Open;
                  })->id;
    click(Action::Record, indexOf(flagged));
    script = [](Sheet& box) {
        box.set(410, L"包含需要核对的信息");
        box.press(IDOK);
    };
    click(Action::Report, flagged);
    script = [](Sheet& box) { box.press(462); };
    click(Action::Connect);
    click(Action::Account);
    click(Action::Hub, int(Hub::Statistics));
    check(stats.returned == 2 && data.claims.empty(), "statistics and private conversations are separate");
    draw(L"statistics");
    script = [&](Sheet& box) {
        require(box.value(301).find(stats.locations.back().first) != wstring::npos, L"地点排行缺少末项");
        box.press(IDOK);
    };
    click(Action::Ranking, 1);
    nextFile = root / L"report.csv";
    click(Action::Export);
    check(filesystem::file_size(root / L"report.csv") > 120, "CSV export writes through the desktop action");
    nextFile = root / L"summary.csv";
    click(Action::Export, 1);
    ifstream csv(root / L"summary.csv", ios::binary);
    string summaryFile((istreambuf_iterator<char>(csv)), {});
    check(summaryFile.find(utf8(L"已找回,2")) != string::npos &&
              summaryFile.find(utf8(L"逸夫图书馆")) != string::npos &&
              summaryFile.find(utf8(L"白色无线耳机")) == string::npos,
          "summary exports all groups without item details");
    click(Action::Hub, int(Hub::Reports));
    draw(L"reports");
    script = [](Sheet& box) {
        box.choose(412, 1);
        box.set(410, L"暂停展示，等待核对");
        box.press(IDOK);
    };
    click(Action::Moderate, data.reports.at(0).id);
    check(lookup(flagged)->state == PostState::Hidden && data.reports.at(0).resolved,
          "report action hides publication");
    click(Action::Hub, int(Hub::AllPosts));
    script = [](Sheet& box) {
        box.set(410, L"已核实内容");
        box.press(IDOK);
    };
    click(Action::Visibility, flagged);
    check(lookup(flagged)->state == PostState::Open, "restore after verification");
    click(Action::Hub, int(Hub::Statistics));
    layout(1060, 672, 1.);
    draw(L"compact_statistics");
    click(Action::Hub, int(Hub::Accounts));
    draw(L"members");
    const auto userId = ranges::find(data.accounts, L"zhou", &Account::login)->id;
    script = ok;
    click(Action::Suspend, userId);
    click(Action::Browse);
    check(ranges::none_of(shown, [&](int i) { return records[i].owner == userId; }),
          "suspended posts also disappear from admin public map");
    click(Action::Account);
    click(Action::Hub, int(Hub::Accounts));
    script = ok;
    click(Action::Suspend, userId);
    check(!ranges::find(data.accounts, L"zhou", &Account::login)->disabled, "administrator restores account");
    script = ok;
    click(Action::Logout);
    check(workspace->mode() == ModeOfUse::Local && records.empty() && data.initialized,
          "demo exit returns to original database");
    verifyWorkspace(log);
    log << "ALL MFC WORKFLOWS PASSED" << endl;
}
} // namespace trace
