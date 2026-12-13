#include "Session.h"
namespace trace {
void Session::loadManagement(Snapshot& view) {
    Statement users(db, "SELECT id,login,name,admin,disabled FROM users ORDER BY id");
    while (users.next())
        view.accounts.push_back(
            {users.integer(0), users.text(1), users.text(2), users.integer(3) != 0, users.integer(4) != 0});
    Statement reports(
        db,
        "SELECT id,post,reporter,created,reason,conclusion,resolved FROM reports ORDER BY resolved,id DESC");
    while (reports.next())
        view.reports.push_back({reports.integer(0), reports.integer(1), reports.integer(2), reports.integer(3),
                                reports.text(4), reports.text(5), reports.integer(6) != 0});
}

int Session::execute(const Report& cmd) {
    auto p = readPost(cmd.post);
    require(p.owner != user && p.isPublic(), L"请选择其他人公开的线索");
    require(!Statement(db, "SELECT 1 FROM reports WHERE post=? AND reporter=? AND resolved=0")
                 .bind(cmd.post, user)
                 .next(),
            L"管理员正在处理本条举报");
    auto reason = checked(cmd.reason, 3, 200, L"请提供 3 至 200 字的举报说明");
    Statement(db, "INSERT INTO reports(post,reporter,created,reason) VALUES(?,?,?,?)")
        .bind(cmd.post, user, nowMinutes(), reason)
        .run();
    int id = db.lastId();
    Statement admins(db, "SELECT id FROM users WHERE admin=1");
    while (admins.next())
        notify(admins.integer(0), L"「" + p.item + L"」收到举报，请在管理中核对", cmd.post);
    return id;
}
int Session::execute(const Moderate& cmd) {
    require(current().admin, L"只有管理员可以处理举报");
    Statement q(db, "SELECT post,reporter FROM reports WHERE id=? AND resolved=0");
    q.bind(cmd.ticket);
    require(q.next(), L"举报已处理或不存在");
    auto post = readPost(q.integer(0));
    auto reason = checked(cmd.reason, 2, 200, L"请填写 2 至 200 字的处理意见");
    if (cmd.hide && post.state != PostState::Hidden) execute(SetVisibility{post.id, true, reason});
    auto body = std::wstring(cmd.hide ? L"下架线索 · " : L"已核对 · ") + reason;
    Statement(db, "UPDATE reports SET resolved=1,conclusion=? WHERE id=?").bind(body, cmd.ticket).run();
    notify(q.integer(1), L"「" + post.item + L"」举报处理结果  " + body);
    return cmd.ticket;
}
int Session::execute(const SetVisibility& cmd) {
    require(current().admin, L"只有管理员可以下架或恢复线索");
    auto reason = checked(cmd.reason, 2, 200, L"请填写 2 至 200 字的处理意见");
    auto post = readPost(cmd.post);
    if (cmd.hide) {
        require(post.state == PostState::Open || post.state == PostState::Handoff,
                L"仅可下架进行中或待交接的线索");
        closeAffected(cmd.post, 0);
        setState(cmd.post, PostState::Hidden);
    } else {
        require(post.state == PostState::Hidden, L"只能恢复已下架的线索");
        setState(cmd.post, PostState::Open);
    }
    notify(post.owner, L"「" + post.item + (cmd.hide ? L"」已下架 · " : L"」已恢复 · ") + reason, post.id);
    return post.id;
}
int Session::execute(const Suspend& cmd) {
    require(current().admin, L"只有管理员可以管理账号");
    Statement q(db, "SELECT admin,disabled FROM users WHERE id=?");
    q.bind(cmd.account);
    require(q.next() && !q.integer(0), L"账号不存在或为管理员");
    require((q.integer(1) != 0) != cmd.disabled, L"账号状态已变化，请刷新");
    if (cmd.disabled) closeAffected(0, cmd.account);
    Statement(db, "UPDATE users SET disabled=?,login_version=login_version+1 WHERE id=?")
        .bind(int(cmd.disabled), cmd.account)
        .run();
    return cmd.account;
}
} // namespace trace
