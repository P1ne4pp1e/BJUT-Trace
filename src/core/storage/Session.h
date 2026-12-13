#pragma once
#include "Database.h"

namespace trace {
class Session final : public Endpoint {
public:
    explicit Session(const std::filesystem::path& path, bool local = true);
    int submit(const Command& command) override;
    Bytes photo(int id) override;
    Snapshot snapshot(int64_t previous = -1) override;

private:
    Database db;
    bool local;
    int user = 0;
    Account current();
    void loadRecords(Snapshot& view);
    Record readPost(int id);
    int execute(const SavePost& cmd);
    int execute(const ChangePost& cmd);
    int execute(const Bookmark& cmd);
    int execute(const SignUp& cmd);
    int execute(const SignIn& cmd);
    int execute(const SignOut& cmd);
    int execute(const ChangeProfile& cmd);
};
} // namespace trace
