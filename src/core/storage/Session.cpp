#include "Session.h"
using namespace std;

namespace trace {
Session::Session(const filesystem::path& path, bool isLocal) : db(path), local(isLocal) {
    Transaction tx(db);
    auto version = db.number("PRAGMA user_version");
    if (version > 5) throw UserError(L"数据文件由较新的拾迹版本创建，请先更新程序");
    if (!version) {
        db.exec(R"sql(
            CREATE TABLE meta(id INTEGER PRIMARY KEY CHECK(id=1), revision INTEGER NOT NULL);
            INSERT INTO meta VALUES(1,1);
            CREATE TABLE users(
                id INTEGER PRIMARY KEY, login TEXT NOT NULL UNIQUE COLLATE NOCASE,
                name TEXT NOT NULL, salt BLOB NOT NULL, digest BLOB NOT NULL,
                admin INTEGER NOT NULL, disabled INTEGER NOT NULL DEFAULT 0
            );
            PRAGMA user_version=1;
        )sql");
    }
    if (version < 2) {
        db.exec(R"sql(
            CREATE TABLE posts(
                id INTEGER PRIMARY KEY, owner INTEGER NOT NULL REFERENCES users,
                kind INTEGER NOT NULL CHECK(kind IN(1,2)), title TEXT NOT NULL, category TEXT NOT NULL,
                color TEXT NOT NULL, brand TEXT NOT NULL, description TEXT NOT NULL, question TEXT NOT NULL,
                location TEXT NOT NULL, floor INTEGER NOT NULL, zone TEXT NOT NULL,
                at INTEGER NOT NULL, route TEXT NOT NULL, status INTEGER NOT NULL DEFAULT 0,
                version INTEGER NOT NULL DEFAULT 1, updated INTEGER NOT NULL
            );
            CREATE INDEX open_by_time ON posts(status,at DESC);
            CREATE INDEX by_publisher ON posts(owner,status);
            CREATE TABLE photos(post INTEGER PRIMARY KEY REFERENCES posts ON DELETE CASCADE, jpeg BLOB NOT NULL);
            CREATE TABLE favorites(user INTEGER REFERENCES users,post INTEGER REFERENCES posts,
                                   PRIMARY KEY(user,post)) WITHOUT ROWID;
            PRAGMA user_version=2;
        )sql");
    }
    if (version < 3) {
        db.exec(R"sql(
            CREATE TABLE claims(
                id INTEGER PRIMARY KEY, target INTEGER NOT NULL REFERENCES posts,
                linked INTEGER REFERENCES posts, applicant INTEGER NOT NULL REFERENCES users,
                proof TEXT NOT NULL, status INTEGER NOT NULL DEFAULT 0, updated INTEGER NOT NULL,
                owner_ok INTEGER NOT NULL DEFAULT 0, applicant_ok INTEGER NOT NULL DEFAULT 0
            );
            CREATE UNIQUE INDEX active_application ON claims(target,applicant) WHERE status IN (0,1);
            CREATE UNIQUE INDEX one_approval ON claims(target) WHERE status=1;
            CREATE INDEX by_applicant ON claims(applicant,updated DESC);
            CREATE INDEX by_related ON claims(linked,status);
            CREATE TABLE messages(
                id INTEGER PRIMARY KEY, claim INTEGER NOT NULL REFERENCES claims, sender INTEGER NOT NULL REFERENCES users,
                at INTEGER NOT NULL, body TEXT NOT NULL
            );
            CREATE INDEX chat_order ON messages(claim,id);
            CREATE TABLE notices(
                id INTEGER PRIMARY KEY, recipient INTEGER NOT NULL REFERENCES users, body TEXT NOT NULL, at INTEGER NOT NULL,
                post INTEGER NOT NULL, claim INTEGER NOT NULL, seen INTEGER NOT NULL DEFAULT 0
            );
            CREATE INDEX inbox ON notices(recipient,id DESC);
            PRAGMA user_version=3;
        )sql");
    }
    if (version < 4) {
        db.exec(R"sql(
          CREATE TABLE reports(
           id INTEGER PRIMARY KEY, post INTEGER NOT NULL REFERENCES posts, reporter INTEGER NOT NULL REFERENCES users,
           created INTEGER NOT NULL, reason TEXT NOT NULL, conclusion TEXT NOT NULL DEFAULT '', resolved INTEGER NOT NULL DEFAULT 0
          );
          CREATE UNIQUE INDEX one_ticket ON reports(post,reporter) WHERE resolved=0;
          PRAGMA user_version=4;
        )sql");
    }
    if (version < 5) {
        // 旧客户端即使在停用和恢复之间没有刷新，也必须重新登录。
        db.exec(
            "ALTER TABLE users ADD COLUMN login_version INTEGER NOT NULL DEFAULT 0; PRAGMA user_version=5;");
    }
    tx.commit();
}
Account Session::current() {
    if (!user) return {};
    Statement q(db, "SELECT id,login,name,admin,disabled,login_version FROM users WHERE id=?");
    q.bind(user);
    bool inactive = !q.next() || q.integer(4);
    if (inactive || q.large(5) != loginVersion) {
        user = 0;
        throw UserError(inactive ? L"此账号已停用，请重新登录" : L"账号状态或密码已变化，请重新登录");
    }
    return {q.integer(0), q.text(1), q.text(2), q.integer(3) != 0, false};
}
Snapshot Session::snapshot(int64_t previous) {
    Transaction tx(db, false);
    Snapshot view;
    view.me = current();
    auto revision = db.number("SELECT revision FROM meta WHERE id=1");
    if (previous != revision) {
        view.revision = revision;
        loadRecords(view);
        if (user) loadInbox(view);
        if (view.me.admin) loadManagement(view);
        view.initialized = db.number("SELECT EXISTS(SELECT 1 FROM users)") != 0;
    }
    tx.commit();
    return view;
}
int Session::submit(const Command& command) {
    const bool login = holds_alternative<SignUp>(command) || holds_alternative<SignIn>(command);
    const bool logout = holds_alternative<SignOut>(command);
    const bool write = !holds_alternative<SignIn>(command) && !logout;
    Transaction tx(db, write);
    if (login)
        require(!user, L"请先退出当前账号");
    else if (!logout)
        require(current().id != 0, L"请先登录");
    int result = visit([this](const auto& request) { return execute(request); }, command);
    if (write) db.exec("UPDATE meta SET revision=revision+1 WHERE id=1");
    // 在同一事务中取回版本，其他终端修改密码后不会沿用旧登录。
    int64_t nextVersion = loginVersion;
    if (login || holds_alternative<ChangeProfile>(command)) {
        Statement q(db, "SELECT login_version FROM users WHERE id=?");
        q.bind(result);
        require(q.next(), L"账号不存在");
        nextVersion = q.large(0);
    }
    tx.commit();
    if (login || logout) user = result;
    loginVersion = logout ? 0 : nextVersion;
    return result;
}
} // namespace trace
