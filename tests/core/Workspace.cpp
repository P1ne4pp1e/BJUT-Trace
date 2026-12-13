#include "Test.h"
#include "service/Workspace.h"
#include "domain/Matching.h"
#include <algorithm>

using namespace trace;
using namespace std;

void workspaceTests() {
    TempDatabase file;
    auto localPath = file.path;
    localPath += L".db";
    {
        Workspace direct(localPath, Bytes{});
        auto demo = direct.read();
        expect(direct.mode() == ModeOfUse::Practice && demo.me.login == L"lin" && demo.records.size() == 19,
               "direct demo starts as the lost-item author");
        expect(!filesystem::exists(localPath), "direct demo leaves the production path untouched");
    }
    Workspace home(file.path);
    expect(home.mode() == ModeOfUse::Local && !home.read().initialized,
           "normal startup has no sample accounts");
    rejected([&] { home.host(L"127.0.0.1"); }, "guest cannot start sharing");
    home.submit(SignUp{L"keeper", L"本地值班员", L"demo-test"});
    auto view = home.demo();
    expect(home.mode() == ModeOfUse::Practice && view.records.size() == 19 && view.me.login == L"lin",
           "isolated example with active lost-item account");
    auto found = view.records.front();
    auto lost = ranges::find_if(view.records, [](auto& r) { return !r.route.empty(); });
    expect(lost != view.records.end() && lost->kind == 2 && lost->owner == view.me.id,
           "practice includes a private route");
    auto ranked = rankMatches(*lost, view.records, Network());
    expect(!ranked.empty() && ranked.front().id == found.id && ranked.front().score >= 80,
           "practice route surfaces the library headphones");
    rejected([&] { home.host(L"127.0.0.1"); }, "practice cannot be shared");
    auto request = home.submit(Apply{found.id, lost->id, L"右耳背面有小星星贴纸"});
    auto peer = home.switchDemo(1);
    expect(peer.me.login == L"zhou" && peer.claims.front().id == request.id,
           "switch example account to review proof");
    peer = home.switchDemo(2);
    expect(peer.me.admin && peer.claims.empty(), "practice administrator is not a participant");
    auto local = home.local();
    expect(!local.me.id && local.accounts.empty() && local.records.empty(), "leave demo clears private view");
    rejected([&] { home.switchDemo(1); }, "practice selector unavailable in normal database");
    auto old = home.submit(SignIn{L"keeper", L"demo-test"});
    expect(old.view.me.admin && old.view.accounts.size() == 1,
           "local administrator and their database survive mode change");
    auto code = home.host(L"127.0.0.1");
    TempDatabase peerFile;
    Workspace visitor(peerFile.path);
    auto joined = visitor.join(code);
    expect(visitor.mode() == ModeOfUse::Joined && joined.initialized && !joined.me.id,
           "join using a single invitation");
    rejected([&] { home.demo(); }, "host must stop sharing before demo");
    visitor.submit(SignUp{L"fresh", L"客户端", L"test1234"});
    expect(home.read().accounts.size() == 2, "remote registration updates host");
    expect(!visitor.local().initialized, "return from session leaves separate local file untouched");
    home.stopSharing();
    rejected([&] { visitor.join(L"  无效邀请 "); }, "invalid invitation gives an actionable error");
    expect(visitor.mode() == ModeOfUse::Local, "failed join leaves original mode");
    home.submit(SignOut{});
    home.submit(SignIn{L"fresh", L"test1234"});
    rejected([&] { home.host(L"127.0.0.1"); }, "only local admin can share");
}
