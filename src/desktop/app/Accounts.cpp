#include "Frame.h"
#include "Sheet.h"

using namespace std;
namespace trace {
namespace {
constexpr int Toggle = 450, TryExample = 451, JoinSession = 452, HostSession = 453, Copy = 454, End = 455;
void copyText(HWND owner, const wstring& text) {
    auto n = (text.size() + 1) * sizeof(wchar_t);
    auto block = GlobalAlloc(GMEM_MOVEABLE, n);
    require(block != nullptr, L"无法复制，请手动选择邀请信息");
    auto p = GlobalLock(block);
    if (!p) {
        GlobalFree(block);
        throw UserError(L"无法复制邀请信息");
    }
    memcpy(p, text.c_str(), n);
    GlobalUnlock(block);
    bool ok = false;
    if (OpenClipboard(owner)) {
        ok = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, block);
        CloseClipboard();
    }
    if (!ok) {
        GlobalFree(block);
        throw UserError(L"剪贴板正被占用，请重试");
    }
}
} // namespace

bool Frame::authorize() {
    if (!data.me.id) accountDialog();
    return data.me.id != 0;
}

void Frame::accountDialog() {
    bool signup = !data.initialized;
    for (;;) {
        auto use = workspace->mode();
        const auto title = signup ? L"创建账号" : L"登录拾迹";
        const auto tip = !data.initialized          ? L"这是本机的第一个账号，将负责管理线索和协作。"
                         : use == ModeOfUse::Joined ? L"登录局域网主机上的账号，本机资料不会上传。"
                                                    : L"账号只在本机有效。需要协作时，可从顶部的本机入口加入。";
        double h = signup ? 494. : 386.;
        Sheet box(this, title, 492, h, tip);
        box.label({30, 92, 432, 23}, L"登录名", 14, Deep, true);
        box.edit(401, {30, 120, 432, 38}, L"", L"3–32 位字母、数字、点、减号或下划线", 32);
        if (signup) {
            box.label({30, 168, 432, 23}, L"昵称", 14, Deep, true);
            box.edit(403, {30, 194, 432, 38}, L"", L"显示在公开线索中，最多 16 字", 16);
        }
        double y = signup ? 244 : 174;
        box.label({30, y, 433, 23}, L"密码", 14, Deep, true);
        box.edit(402, {30, y + 28, 432, 38}, L"", L"8–72 个字符", 72, true);
        if (signup) box.edit(404, {30, y + 76, 432, 38}, L"", L"再次输入密码", 72, true);
        box.button(Toggle, {30, h - 65, 157, 39}, signup ? L"已有账号，去登录" : L"没有账号，去注册", Mint,
                   Pine);
        box.footer(signup ? L"创建并登录" : L"登录");
        box.changed = [&](int id) {
            if (id == Toggle) box.finish(Toggle);
        };
        box.accept = [&] {
            if (signup) {
                require(box.value(402) == box.value(404), L"两次输入的密码不一致");
                send(SignUp{box.value(401), box.value(403), box.value(402)});
            } else
                send(SignIn{box.value(401), box.value(402)});
        };
        int result = form(box);
        if (result == Toggle) {
            signup = !signup;
            continue;
        }
        if (result == IDOK) notice(L"已登录 · " + data.me.name);
        return;
    }
}
void Frame::profileDialog() {
    Sheet box(this, L"账号设置", 490, 500,
              L"登录名  " + data.me.login + (data.me.admin ? L"   ·   管理员" : L""));
    box.label({30, 91, 420, 23}, L"公开昵称", 14, Deep, true);
    box.edit(403, {30, 121, 430, 38}, data.me.name, L"", 16);
    if (workspace->mode() != ModeOfUse::Practice) {
        box.label({30, 182, 430, 24}, L"修改密码", 14, Deep, true);
        box.label({126, 182, 300, 24}, L"无需修改时留空", 13, Muted);
        box.edit(402, {30, 214, 430, 38}, L"", L"当前密码", 72, true);
        box.edit(404, {30, 266, 430, 38}, L"", L"新密码，8–72 个字符", 72, true);
        box.edit(405, {30, 318, 430, 38}, L"", L"再次输入新密码", 72, true);
    } else
        box.label({30, 188, 430, 40}, L"体验账号通过角色切换进入，无需设置密码。");
    box.footer(L"保存");
    box.accept = [&] {
        ChangeProfile cmd{box.value(403), L"", L""};
        if (workspace->mode() != ModeOfUse::Practice) {
            cmd.currentPassword = box.value(402);
            cmd.newPassword = box.value(404);
            require(cmd.newPassword == box.value(405), L"两次新密码不一致");
            require(cmd.currentPassword.empty() || !cmd.newPassword.empty(), L"请填写新密码");
        }
        send(cmd);
    };
    if (form(box) == IDOK) notice(L"账号设置已保存");
}
void Frame::signOut() {
    if (workspace->mode() == ModeOfUse::Practice) {
        leaveWorkspace();
        return;
    }
    if (!confirm(L"退出当前账号",
                 workspace->mode() == ModeOfUse::Hosting ? L"退出时会停止共享，所有客户端将断开。"
                                                         : L"个人线索和交接记录仍会保留，登录后可继续处理。",
                 L"退出登录"))
        return;
    send(SignOut{});
    notice(L"已退出登录");
}
void Frame::enterPractice() {
    if (data.me.id && !confirm(L"进入体验模式", L"将退出本机账号。体验使用独立的临时数据，退出体验后清除。",
                               L"开始体验", false))
        return;
    auto photo = exampleImage();
    install(runJob(this, [&] { return workspace->demo(photo); }), true);
    notice(L"已进入体验 · 点「我的」查看耳机匹配，点「体验中」切换身份");
}
void Frame::switchUser(int user) {
    install(runJob(this, [&] { return workspace->switchDemo(user); }), true);
    notice(L"已切换到" + data.me.name + L" · 点「我的」查看交接");
}
void Frame::leaveWorkspace() {
    auto modeNow = workspace->mode();
    if (modeNow == ModeOfUse::Hosting) {
        if (!confirm(L"关闭局域网共享", L"所有连接将断开。主机上的账号与线索会继续保留。", L"停止共享")) return;
        runJob(this, [&] { workspace->stopSharing(); });
        ++generation;
        notice(L"共享已关闭");
        return;
    }
    if (!confirm(modeNow == ModeOfUse::Practice ? L"退出体验模式" : L"离开局域网",
                 modeNow == ModeOfUse::Practice ? L"退出后会清理本次体验的所有修改，正式资料不受影响。"
                                                : L"协作记录保存在主机，返回本机后需要重新登录。",
                 L"返回本机"))
        return;
    install(runJob(this, [&] { return workspace->local(); }), true);
    notice(L"已返回本机");
}
void Frame::connectionDialog() {
    const auto use = workspace->mode();
    if (use == ModeOfUse::Practice) {
        Sheet box(this, L"切换体验身份", 520, 407, L"体验记录相互可见。退出体验后清除，不会写入本机正式库。");
        const array<wstring, 3> roles{L"林同学   ·   寻找白色蓝牙耳机", L"周同学   ·   在图书馆捡到耳机",
                                      L"失物招领处   ·   管理账号和举报"};
        for (int i = 0; i < 3; ++i) {
            bool chosen = data.me.login == array<wstring, 3>{L"lin", L"zhou", L"desk"}[i];
            box.button(460 + i, {30, 96 + i * 64., 460, 52}, roles[i] + (chosen ? L"   ·   当前" : L""),
                       chosen ? Mint : Mist);
        }
        box.button(End, {30, 338, 120, 39}, L"退出体验", Peach, Orange);
        box.button(IDCANCEL, {386, 338, 104, 39}, L"取消");
        box.changed = [&](int id) { box.finish(id); };
        auto result = form(box);
        if (result == End)
            leaveWorkspace();
        else if (result >= 460 && result <= 462)
            switchUser(result - 460);
        return;
    }
    if (use == ModeOfUse::Hosting || use == ModeOfUse::Joined) {
        bool host = use == ModeOfUse::Hosting;
        const auto target = workspace->address();
        Sheet box(this, host ? L"正在共享本机数据" : L"已加入局域网", 544, host ? 349. : 232.,
                  L"连接地址   " + target);
        if (host) {
            box.label({30, 92, 480, 22}, L"邀请信息包含连接凭据，请只提供给信任的同学。", 14, Body, true);
            box.edit(410, {30, 126, 484, 74}, workspace->invitation(), L"", 160, false, true, true);
            box.button(Copy, {30, 217, 150, 36}, L"复制邀请信息", Mint, Pine);
        } else
            box.label({30, 91, 485, 32}, L"操作直接保存到主机。断开连接后，本机资料仍独立保留。");
        box.button(End, {30, host ? 284. : 167., 130, 39}, host ? L"停止共享" : L"断开连接", Peach, Orange);
        box.button(IDOK, {398, host ? 284. : 167., 116, 39}, L"完成", Pine, Paper);
        box.changed = [&](int id) {
            if (id == End) box.finish(End);
            if (id == Copy) {
                copyText(box.m_hWnd, workspace->invitation());
                box.set(Copy, L"已复制");
            }
        };
        if (form(box) == End) leaveWorkspace();
        return;
    }
    Sheet box(this, L"数据与协作", 572, 503, L"默认保存在本机。局域网协作使用主机上的账号和线索。");
    box.label({30, 95, 505, 24}, L"加入局域网", 15, Deep, true);
    box.edit(410, {30, 126, 512, 73}, L"", L"", 160, false, true);
    box.label({30, 204, 505, 26}, L"粘贴主机的完整邀请信息。加入成功后将退出当前本机账号。", 13, Muted);
    box.button(JoinSession, {30, 242, 156, 39}, L"加入主机", Pine, Paper);
    box.label({30, 301, 512, 24}, L"共享本机数据库", 15, Deep, true);
    auto addresses = localAddresses();
    box.combo(411, {30, 337, 210, 38}, addresses, 0);
    box.edit(412, {250, 337, 120, 38}, L"", L"自动端口", 5);
    box.button(HostSession, {382, 337, 160, 38}, L"开启共享", Mint, Pine);
    box.label({30, 378, 512, 20},
              data.me.admin ? L"请选择可信的本机网卡。127.0.0.1 仅用于同机演示。"
                            : L"首个本机账号是管理员。请使用管理员账号开启共享。",
              12.6, Muted);
    box.button(TryExample, {30, 438, 156, 39}, L"进入体验模式", BlueIce, Blue);
    box.button(IDCANCEL, {428, 438, 114, 39}, L"关闭");
    box.init = [&] { box.enable(HostSession, data.me.admin); };
    box.changed = [&](int id) {
        if (id == TryExample) {
            box.finish(id);
            return;
        }
        if (id == JoinSession) {
            auto code = box.value(410);
            try {
                install(runJob(&box, [&] { return workspace->join(code); }), true);
            } catch (const UserError&) {
                throw;
            } catch (const exception& ex) {
                OutputDebugStringA(ex.what());
                throw UserError(L"无法建立加密连接，请向主机获取新邀请后重试");
            }
            box.finish(id);
        }
        if (id == HostSession) {
            auto text = trim(box.value(412));
            auto ip = addresses.at(box.choice(411));
            int port = 0;
            if (!text.empty()) {
                require(text.find_first_not_of(L"0123456789") == wstring::npos, L"端口只能包含数字");
                port = stoi(text);
                require(port > 0 && port <= 65535, L"端口应在 1 到 65535 之间，或留空自动分配");
            }
            runJob(&box, [&] { workspace->host(ip, port); });
            ++generation;
            box.finish(id);
        }
    };
    int chosen = form(box);
    if (chosen == TryExample) enterPractice();
    if (chosen == JoinSession) notice(L"已连接至 " + workspace->address() + L" · 请登录或注册");
    if (chosen == HostSession) connectionDialog();
}
} // namespace trace
