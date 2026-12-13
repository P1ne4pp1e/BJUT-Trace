#include "Database.h"
#include <windows.h>
#include <winsqlite/winsqlite3.h>

using namespace std;
namespace trace {
[[noreturn]] static void fail(sqlite3* db, const char* action) {
    int code = db ? sqlite3_errcode(db) : SQLITE_NOMEM;
    if (code == SQLITE_BUSY || code == SQLITE_LOCKED) throw UserError(L"数据正在更新，请稍后重试");
    throw runtime_error(string(action) + ": " + (db ? sqlite3_errmsg(db) : "out of memory"));
}

Database::Database(const filesystem::path& file) {
    if (!file.parent_path().empty()) filesystem::create_directories(file.parent_path());
    auto path = utf8(file.wstring());
    try {
        if (sqlite3_open_v2(path.c_str(), &db,
                            SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
                            nullptr) != SQLITE_OK)
            fail(db, "open database");
        sqlite3_busy_timeout(db, 5000);
        exec("PRAGMA foreign_keys=ON; PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL; PRAGMA "
             "trusted_schema=OFF;");
    } catch (...) {
        if (db) sqlite3_close_v2(db);
        throw;
    }
}
Database::~Database() {
    sqlite3_close_v2(db);
}
void Database::exec(const char* sql) {
    if (sqlite3_exec(db, sql, nullptr, nullptr, nullptr) != SQLITE_OK) fail(db, "database command");
}
int Database::lastId() const {
    return int(sqlite3_last_insert_rowid(db));
}
int64_t Database::number(const char* sql) {
    Statement st(*this, sql);
    if (!st.next()) throw runtime_error("expected a scalar result");
    return st.large(0);
}
Statement::Statement(Database& db, const char* sql) {
    if (sqlite3_prepare_v2(db.handle(), sql, -1, &stmt, nullptr) != SQLITE_OK)
        fail(db.handle(), "prepare statement");
}
Statement::~Statement() {
    sqlite3_finalize(stmt);
}
void Statement::check(int status) {
    if (status != SQLITE_OK) fail(sqlite3_db_handle(stmt), "bind statement");
}
void Statement::put(int i, int value) {
    check(sqlite3_bind_int(stmt, i, value));
}
void Statement::put(int i, int64_t value) {
    check(sqlite3_bind_int64(stmt, i, value));
}
void Statement::put(int i, const wstring& value) {
    string s = utf8(value);
    check(sqlite3_bind_text(stmt, i, s.c_str(), int(s.size()), SQLITE_TRANSIENT));
}
void Statement::put(int i, const Bytes& value) {
    check(sqlite3_bind_blob(stmt, i, value.data(), int(value.size()), SQLITE_TRANSIENT));
}
bool Statement::next() {
    int status = sqlite3_step(stmt);
    if (status == SQLITE_ROW) return true;
    if (status != SQLITE_DONE) fail(sqlite3_db_handle(stmt), "execute statement");
    return false;
}
void Statement::run() {
    if (next()) throw runtime_error("unexpected row from write statement");
}
int Statement::integer(int i) const {
    return sqlite3_column_int(stmt, i);
}
int64_t Statement::large(int i) const {
    return sqlite3_column_int64(stmt, i);
}
wstring Statement::text(int i) const {
    auto p = sqlite3_column_text(stmt, i);
    return p ? wide(string(reinterpret_cast<const char*>(p), sqlite3_column_bytes(stmt, i))) : wstring();
}
Bytes Statement::blob(int i) const {
    auto p = static_cast<const uint8_t*>(sqlite3_column_blob(stmt, i));
    return p ? Bytes(p, p + sqlite3_column_bytes(stmt, i)) : Bytes{};
}
Transaction::Transaction(Database& dbRef, bool write) : db(dbRef) {
    db.exec(write ? "BEGIN IMMEDIATE" : "BEGIN");
}
Transaction::~Transaction() {
    if (open && sqlite3_exec(db.handle(), "ROLLBACK", nullptr, nullptr, nullptr) != SQLITE_OK)
        OutputDebugStringW(L"数据库回滚失败，请检查本地磁盘和数据库状态\n");
}
void Transaction::commit() {
    db.exec("COMMIT");
    open = false;
}
} // namespace trace
