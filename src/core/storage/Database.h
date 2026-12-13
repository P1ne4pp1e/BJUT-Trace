#pragma once
#include "domain/Commands.h"
#include <filesystem>

struct sqlite3;
struct sqlite3_stmt;
namespace trace {
class Database {
public:
    explicit Database(const std::filesystem::path& file);
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    void exec(const char* sql);
    int lastId() const;
    int64_t number(const char* sql);
    sqlite3* handle() const { return db; }

private:
    sqlite3* db = nullptr;
};

// 只使用占位符绑定用户输入，语句和返回值均在调用作用域内释放。
class Statement {
public:
    Statement(Database& db, const char* sql);
    ~Statement();
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    template <class... T> Statement& bind(const T&... values) {
        int i = 0;
        (put(++i, values), ...);
        return *this;
    }
    bool next();
    void run();
    int integer(int i) const;
    int64_t large(int i) const;
    std::wstring text(int i) const;
    Bytes blob(int i) const;

private:
    sqlite3_stmt* stmt = nullptr;
    void put(int i, int value);
    void put(int i, int64_t value);
    void put(int i, const std::wstring& value);
    void put(int i, const Bytes& value);
    void check(int status);
};

// 读事务保持同一份快照，写事务在校验业务状态之前取得写锁。
class Transaction {
public:
    explicit Transaction(Database& db, bool write = true);
    ~Transaction();
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;
    void commit();

private:
    Database& db;
    bool open = true;
};
} // namespace trace
