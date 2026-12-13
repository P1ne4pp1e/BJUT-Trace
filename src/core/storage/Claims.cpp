#include "Session.h"
#include "domain/Matching.h"
#include <algorithm>
#include <unordered_map>

using namespace std;
namespace trace {
namespace {
constexpr auto selectClaim = R"sql(
    SELECT c.id,c.target,coalesce(c.linked,0),p.owner,c.applicant,c.updated,
           p.title,c.proof,u.name,v.name,c.status,c.owner_ok,c.applicant_ok
    FROM claims c JOIN posts p ON p.id=c.target
         JOIN users u ON u.id=p.owner JOIN users v ON v.id=c.applicant
)sql";
Claim readClaim(Statement& s) {
    Claim c;
    c.id = s.integer(0);
    c.target = s.integer(1);
    c.linked = s.integer(2);
    c.owner = s.integer(3);
    c.applicant = s.integer(4);
    c.updated = s.integer(5);
    c.title = s.text(6);
    c.proof = s.text(7);
    c.publisher = s.text(8);
    c.requester = s.text(9);
    c.state = ClaimState(s.integer(10));
    c.ownerOK = s.integer(11) != 0;
    c.applicantOK = s.integer(12) != 0;
    return c;
}
} // namespace
void Session::loadInbox(Snapshot& view) {
    // 即使是管理员也只能读取自己参与的核验答案和会话。
    Statement q(db,
                (string(selectClaim) + " WHERE (p.owner=? OR c.applicant=?) ORDER BY c.updated DESC,c.id DESC")
                    .c_str());
    q.bind(user, user);
    unordered_map<int, size_t> index;
    while (q.next()) {
        index.emplace(q.integer(0), view.claims.size());
        view.claims.push_back(readClaim(q));
    }
    if (!index.empty()) {
        Statement m(db, R"sql(SELECT m.claim,m.sender,m.at,m.body FROM messages m
            JOIN claims c ON c.id=m.claim JOIN posts p ON p.id=c.target
            WHERE c.applicant=? OR p.owner=? ORDER BY m.id)sql");
        m.bind(user, user);
        while (m.next())
            view.claims[index.at(m.integer(0))].messages.push_back({m.integer(1), m.integer(2), m.text(3)});
    }
    Statement notes(
        db, "SELECT id,at,post,claim,seen,body FROM notices WHERE recipient=? ORDER BY id DESC LIMIT 200");
    notes.bind(user);
    while (notes.next())
        view.notices.push_back({notes.integer(0), notes.integer(1), notes.integer(2), notes.integer(3),
                                notes.integer(4) != 0, notes.text(5)});
}
void Session::notify(int recipient, const wstring& body, int post, int claim) {
    Statement(db, "INSERT INTO notices(recipient,body,at,post,claim) VALUES(?,?,?,?,?)")
        .bind(recipient, body, nowMinutes(), post, claim)
        .run();
}
void Session::suggest(int id) {
    auto source = readPost(id);
    auto candidates = candidatesFor(source);
    if (candidates.empty()) return;
    auto matches = rankMatches(source, candidates, Network(), 5);
    int count = 0;
    for (auto& m : matches) {
        if (m.score < 65) continue;
        ++count;
        auto other = readPost(m.id);
        notify(other.owner, L"「" + other.item + L"」有新的相似线索，点此查看", id);
    }
    if (count) notify(user, L"「" + source.item + L"」有 " + to_wstring(count) + L" 条相似线索", id);
}
Claim Session::participant(int id) {
    Statement q(db, (string(selectClaim) + " WHERE c.id=? AND (p.owner=? OR c.applicant=?)").c_str());
    q.bind(id, user, user);
    require(q.next(), L"申请不存在或无权访问");
    return readClaim(q);
}
// 下架或停用时也要把另一方的物品还给对方。只改一个状态会留下无法完成的预约。
void Session::closeAffected(int post, int account) {
    vector<Claim> affected;
    Statement q(db, (string(selectClaim) + R"sql( WHERE c.status IN (0,1)
        AND (c.target=? OR c.linked=? OR p.owner=? OR c.applicant=?))sql")
                        .c_str());
    q.bind(post, post, account, account);
    while (q.next())
        affected.push_back(readClaim(q));
    for (auto& c : affected)
        cancel(c);
}
void Session::setState(int id, PostState state) {
    if (!id) return;
    Statement(db, "UPDATE posts SET status=?,updated=?,version=version+1 WHERE id=?")
        .bind(int(state), nowMinutes(), id)
        .run();
}
void Session::releasePending(int post, int except, ClaimState reason) {
    if (!post) return;
    Statement q(db, R"sql(SELECT c.id,c.applicant,p.owner,p.title FROM claims c JOIN posts p ON p.id=c.target
                  WHERE (c.target=? OR c.linked=?) AND c.id<>? AND c.status=0)sql");
    q.bind(post, post, except);
    while (q.next()) {
        auto text = L"「" + q.text(3) + L"」状态已变化，本次申请已结束";
        for (int i : {1, 2})
            if (q.integer(i) != user) notify(q.integer(i), text, 0, q.integer(0));
    }
    Statement(db, "UPDATE claims SET status=?,updated=? WHERE (target=? OR linked=?) AND id<>? AND status=0")
        .bind(int(reason), nowMinutes(), post, post, except)
        .run();
}
int Session::execute(const Apply& cmd) {
    auto p = readPost(cmd.target);
    require(p.owner != user && p.state == PostState::Open, L"只能申请他人进行中的线索");
    require(!Statement(db, "SELECT 1 FROM users WHERE id=? AND disabled=1").bind(p.owner).next(),
            L"对方账号已停用");
    auto proof = checked(cmd.proof, 4, 300, L"请提供 4 至 300 字的核验说明");
    if (cmd.linked) {
        auto mine = readPost(cmd.linked);
        require(mine.owner == user && mine.kind != p.kind && mine.state == PostState::Open,
                L"只能关联自己正在寻找或招领的对应线索");
    }
    require(!Statement(db, "SELECT 1 FROM claims WHERE status IN (0,1) AND applicant=? AND target=?")
                 .bind(user, p.id)
                 .next(),
            L"已提交过申请，请在我的交接中查看");
    Statement(db, "INSERT INTO claims(target,linked,applicant,proof,updated) VALUES(?,NULLIF(?,0),?,?,?)")
        .bind(p.id, cmd.linked, user, proof, nowMinutes())
        .run();
    int id = db.lastId();
    notify(p.owner, L"「" + p.item + L"」收到新的核验申请", p.id, id);
    return id;
}
void Session::cancel(Claim& c) {
    if (c.state == ClaimState::Approved) {
        setState(c.target, PostState::Open);
        setState(c.linked, PostState::Open);
    }
    c.state = ClaimState::Cancelled;
    Statement(db, "UPDATE claims SET status=?,updated=? WHERE id=?")
        .bind(int(c.state), nowMinutes(), c.id)
        .run();
    for (int party : {c.owner, c.applicant})
        if (party != user) notify(party, L"「" + c.title + L"」本次申请已取消", c.target, c.id);
}

int Session::execute(const Decide& cmd) {
    Claim c = participant(cmd.claim);
    const bool owner = user == c.owner;
    const int peer = owner ? c.applicant : c.owner;
    wstring body;
    switch (cmd.action) {
    case Decision::Cancel:
        require(c.state == ClaimState::Approved || (c.state == ClaimState::Pending && !owner),
                L"只能撤回自己的待核验申请或取消进行中的交接");
        cancel(c);
        return c.id;
    case Decision::Approve:
    case Decision::Decline:
        require(owner && c.state == ClaimState::Pending, L"仅发布人可以处理待核验的申请");
        if (cmd.action == Decision::Decline) {
            c.state = ClaimState::Declined;
            body = L"核验未通过";
            break;
        }
        // 与操作人、状态检查同一写事务。两端都要锁定，不能让关联线索再次交接。
        for (int post : {c.target, c.linked}) {
            if (!post) continue;
            require(readPost(post).state == PostState::Open, L"相关线索已结束或正在交接");
            setState(post, PostState::Handoff);
            releasePending(post, c.id, ClaimState::Declined);
        }
        c.state = ClaimState::Approved;
        body = L"核验通过，请协商交接地点";
        break;
    case Decision::Confirm: {
        require(c.state == ClaimState::Approved, L"只有通过核验的申请才能确认交接");
        bool& mine = owner ? c.ownerOK : c.applicantOK;
        require(!mine, L"你已确认，请等待对方");
        mine = true;
        if (c.ownerOK && c.applicantOK) {
            c.state = ClaimState::Done;
            setState(c.target, PostState::Returned);
            setState(c.linked, PostState::Returned);
            body = L"双方已确认，交接完成";
        } else
            body = L"对方已确认交接，请在实际交接后确认";
        break;
    }
    default: throw UserError(L"未知的申请操作");
    }
    Statement(db, "UPDATE claims SET status=?,updated=?,owner_ok=?,applicant_ok=? WHERE id=?")
        .bind(int(c.state), nowMinutes(), int(c.ownerOK), int(c.applicantOK), c.id)
        .run();
    notify(peer, L"「" + c.title + L"」" + body, c.target, c.id);
    return c.id;
}
int Session::execute(const Say& cmd) {
    Claim c = participant(cmd.claim);
    require(c.state == ClaimState::Approved || c.state == ClaimState::Pending, L"本次对话已结束");
    auto text = checked(cmd.message, 1, 300, L"消息需为 1 至 300 字");
    Statement(db, "INSERT INTO messages(claim,sender,at,body) VALUES(?,?,?,?)")
        .bind(c.id, user, nowMinutes(), text)
        .run();
    Statement(db, "UPDATE claims SET updated=? WHERE id=?").bind(nowMinutes(), c.id).run();
    notify(user == c.owner ? c.applicant : c.owner, L"「" + c.title + L"」收到新留言", c.target, c.id);
    return c.id;
}
int Session::execute(const ReadNotices& cmd) {
    Statement(db, "UPDATE notices SET seen=1 WHERE recipient=? AND seen=0 AND (?=0 OR id=?)")
        .bind(user, cmd.id, cmd.id)
        .run();
    return 0;
}
} // namespace trace
