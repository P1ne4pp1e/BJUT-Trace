#include "Test.h"
#include "storage/Session.h"
#include "domain/Report.h"
using namespace trace;

void adminTests() {
    TempDatabase data;
    Session manager(data.path), writer(data.path), reporter(data.path), guest(data.path);
    manager.submit(SignUp{L"manager", L"管理员", L"password0"});
    int author = writer.submit(SignUp{L"writer", L"同学甲", L"password1"});
    reporter.submit(SignUp{L"reader", L"同学乙", L"password2"});
    Record p;
    p.day = today() - 1;
    p.minutes = 240;
    p.kind = 2;
    p.place = placeIndex("moon");
    p.item = L"=蓝色水杯";
    p.category = L"水杯餐具";
    p.description = L"带把手，印了字";
    int id = writer.submit(SavePost{p});
    expect(guest.snapshot().accounts.empty(), "guest cannot see account list");
    int ticket = reporter.submit(Report{id, L"包含疑似私人信息"});
    rejected([&] { reporter.submit(Report{id, L"重复举报"}); }, "single outstanding report per person");
    rejected([&] { reporter.submit(Moderate{ticket, true, L"尝试下架"}); }, "non-admin cannot moderate");
    expect(writer.snapshot().reports.empty(), "author cannot see reporter");
    expect(manager.snapshot().reports.front().reason.find(L"私人") != std::wstring::npos,
           "ticket in management queue");
    int app = reporter.submit(Apply{id, 0, L"湖边捡到一只杯子"});
    writer.submit(Decide{app, Decision::Approve});
    manager.submit(Moderate{ticket, true, L"请删除个人信息"});
    expect(writer.snapshot().records.front().state == PostState::Hidden && guest.snapshot().records.empty(),
           "hide removes the report and releases active exchange");
    expect(reporter.snapshot().claims.front().state == ClaimState::Cancelled, "moderation cancels exchange");
    rejected([&] { writer.submit(ChangePost{id, writer.snapshot().records[0].version, PostAction::Reopen}); },
             "author cannot bypass moderation");
    expect(exportCsv(manager.snapshot().records).find(utf8(p.item)) == std::string::npos,
           "export excludes hidden records even for moderators");
    manager.submit(SetVisibility{id, false, L"已核实"});
    expect(!guest.snapshot().records.empty(), "moderator may restore public post");
    auto csv = exportCsv(guest.snapshot().records);
    expect(csv.starts_with("\xEF\xBB\xBF") && csv.find("'=") != std::string::npos,
           "Excel-compatible CSV escapes formulas");
    expect(csv.find("writer") == std::string::npos && csv.find(utf8(L"印了字")) == std::string::npos,
           "export omits account and free text");
    rejected([&] { writer.submit(Suspend{author, true}); }, "member cannot manage accounts");
    Session previous(data.path);
    previous.submit(SignIn{L"writer", L"password1"});
    manager.submit(Suspend{author, true});
    rejected([&] { writer.submit(SavePost{p}); }, "disabled session cannot write");
    expect(guest.snapshot().records.empty(), "suspension hides offers");
    expect(exportCsv(manager.snapshot().records).find(utf8(p.item)) == std::string::npos,
           "suspended author is excluded from CSV");
    rejected([&] { reporter.submit(Bookmark{id, true}); }, "disabled publisher cannot receive a new bookmark");
    rejected([&] { reporter.submit(Report{id, L"已停用的线索"}); }, "disabled publisher is no longer public");
    manager.submit(Suspend{author, false});
    rejected([&] { previous.snapshot(); }, "suspension remains effective on an idle client after restoration");
    expect(!previous.snapshot().me.id, "idle client returns to guest after suspension");
    writer.submit(SignIn{L"writer", L"password1"});
    expect(guest.snapshot().records.size() == 1, "restore reactivates former open posts");
    previous.submit(SignIn{L"writer", L"password1"});
    writer.submit(ChangeProfile{L"新昵称", L"password1", L"newpass111"});
    rejected([&] { previous.snapshot(); }, "changing password signs out other devices");
    expect(writer.snapshot().me.id == author, "device changing its own password stays connected");
    writer.submit(SignOut{});
    rejected([&] { writer.submit(SignIn{L"writer", L"password1"}); }, "old password obsolete");
    writer.submit(SignIn{L"writer", L"newpass111"});
    auto stats = statistics(manager.snapshot().records);
    expect(stats.lost == 1 && stats.found == 0 && stats.open == 1, "dashboard counts valid posts");
    rejected([&] { manager.submit(Suspend{manager.snapshot().me.id, true}); }, "cannot suspend administrator");
}
