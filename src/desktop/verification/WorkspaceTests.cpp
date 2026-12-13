#include "Frame.h"
#include "Sheet.h"
#include "storage/Session.h"
#include <fstream>
#include <chrono>

using namespace std;
namespace trace {
void Frame::verifyWorkspace(ostream& log) {
    auto check = [&](bool ok, const string& desc) {
        if (!ok) throw runtime_error("MFC workspace failed: " + desc);
        log << "PASS  " << desc << endl;
    };
    auto login = [](Sheet& d) {
        d.set(401, L"trace.test");
        d.set(402, L"Test2026!");
        d.press(IDOK);
    };
    script = login;
    action(Action::Account);
    script = [](Sheet& d) {
        d.set(403, L"值班同学");
        d.set(402, L"Test2026!");
        d.set(404, L"changed2026!");
        d.set(405, L"changed2026!");
        d.press(IDOK);
    };
    action(Action::Profile);
    check(data.me.name == L"值班同学", "profile update");
    action(Action::Add);
    script = [&](Sheet& d) {
        d.set(303, L"蓝牙耳机");
        d.set(307, L"2099-02-28");
        d.press(IDOK);
        require(!d.error.empty() && d.value(303) == L"蓝牙耳机", L"未拦截将来的日期");
        d.set(307, dateText(today() - 1));
        nextFile = reviewDirectory / L"checks.txt";
        d.press(314);
        require(!d.error.empty(), L"无效照片未被拒绝");
        nextFile = reviewDirectory / L"demo.jpg";
        auto image = exampleImage();
        ofstream(nextFile, ios::binary).write((const char*)image.data(), streamsize(image.size()));
        d.press(314);
        require(d.error.empty(), L"有效照片未能加载");
        d.press(IDOK);
    };
    action(Action::Place, placeIndex("t3"));
    check(records.size() == 1 && previewId == records.at(0).id && preview.width == 960,
          "photo selection, rejection and preview");
    auto id = previewId;
    script = [](Sheet& d) {
        d.set(309, L"白色");
        d.press(IDOK);
    };
    action(Action::Edit);
    check(lookup(id)->color == L"白色" && lookup(id)->version == 2, "edit keeps photo and advances revision");
    workspace.reset();
    workspace = make_unique<Workspace>(scratch->path());
    install(workspace->read(), true);
    check(data.me.id == 0 && lookup(id)->hasPhoto && lookup(id)->color == L"白色",
          "reopen on disk starts guest and retains edit");
    script = [](Sheet& d) {
        d.set(401, L"trace.test");
        d.set(402, L"changed2026!");
        d.press(IDOK);
    };
    action(Action::Account);
    check(data.me.admin, "new password works after reopening");
    action(Action::Record, indexOf(id));
    script = [](Sheet& d) {
        d.press(315);
        d.press(IDOK);
    };
    action(Action::Edit);
    check(!lookup(id)->hasPhoto && previewId == 0, "remove attachment and discard stale preview");
    script = [&](Sheet& d) {
        int index = int(d.SendDlgItemMessage(411, CB_FINDSTRINGEXACT, WPARAM(-1), LPARAM(L"127.0.0.1")));
        require(index >= 0, L"无法选择同机演示");
        d.choose(411, index);
        d.set(412, L"70000");
        d.press(453);
        require(!d.error.empty(), L"未校验端口");
        d.set(412, L"");
        d.capture((reviewDirectory / L"network.png").wstring());
        d.press(453);
        script = [&](Sheet& next) {
            require(next.value(410) == workspace->invitation(), L"邀请信息应可直接复制");
            next.press(IDOK);
        };
    };
    action(Action::Connect);
    check(workspace->mode() == ModeOfUse::Hosting, "share from admin panel on selected loopback");
    auto peer =
        connectHost(workspace->address(), workspace->invitation().substr(workspace->address().size() + 1));
    peer->submit(SignUp{L"remote", L"协作同学", L"test.2026"});
    peer->submit(Apply{id, 0, L"充电盒底部写有一组编号"});
    synchronize(false);
    check(pending.valid() && pending.wait_for(chrono::seconds(5)) == future_status::ready,
          "background synchronization completes");
    synchronize(false);
    check(!data.claims.empty() && data.claims.front().requester == L"协作同学",
          "remote submission updates native host");
    script = [&](Sheet& d) {
        d.press(455);
        script = [](Sheet& q) { q.press(IDOK); };
    };
    action(Action::Connect);
    check(workspace->mode() == ModeOfUse::Local, "stop sharing returns to local mode");
    peer.reset();

    ScratchFile other;
    Workspace otherHost(other.path());
    otherHost.submit(SignUp{L"remotehost", L"另一台测试主机", L"test2026"});
    auto code = otherHost.host(L"127.0.0.1");
    script = [&](Sheet& d) {
        d.set(410, L"邀请无效");
        d.press(452);
        require(!d.error.empty(), L"未提示邀请信息无效");
        d.set(410, code);
        d.press(452);
    };
    action(Action::Connect);
    check(workspace->mode() == ModeOfUse::Joined && records.empty() && !data.me.id,
          "join panel switches to independent database");
    otherHost.stopSharing();
    action(Action::Refresh);
    check(workspace->mode() == ModeOfUse::Local && lookup(id) && !data.me.id,
          "host disconnect recovers local database safely");
}
} // namespace trace
