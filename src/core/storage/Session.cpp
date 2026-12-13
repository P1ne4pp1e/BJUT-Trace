#include "Session.h"
using namespace std;

namespace trace {
Session::Session(const filesystem::path& path, bool isLocal) : db(path), local(isLocal) {
    Transaction tx(db);
    auto version = db.number("PRAGMA user_version");
    if (version > 2) throw UserError(L"数据文件由较新的拾迹版本创建，请先更新程序");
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
    tx.commit();
}
Account Session::current() {
    if (!user) return {};
    Statement q(db, "SELECT id,login,name,admin,disabled FROM users WHERE id=?");
    q.bind(user);
    if (!q.next() || q.integer(4)) {
        user = 0;
        throw UserError(L"此账号已停用，请重新登录");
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
    tx.commit();
    if (login || logout) user = result;
    return result;
}
} // namespace trace
