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
    int64_t loginVersion = 0;
    Account current();
    void loadRecords(Snapshot& view);
    std::vector<Record> candidatesFor(const Record& source);
    Record readPost(int id);
    void loadInbox(Snapshot& view);
    void loadManagement(Snapshot& view);
    void closeAffected(int post, int account);
    int execute(const Report& cmd);
    int execute(const Moderate& cmd);
    int execute(const SetVisibility& cmd);
    int execute(const Suspend& cmd);
    void notify(int recipient, const std::wstring& body, int post = 0, int claim = 0);
    void suggest(int id);
    Claim participant(int id);
    void releasePending(int post, int except, ClaimState reason);
    void setState(int id, PostState state);
    void cancel(Claim& claim);
    int execute(const Apply& cmd);
    int execute(const Decide& cmd);
    int execute(const Say& cmd);
    int execute(const ReadNotices& cmd);
    int execute(const SavePost& cmd);
    int execute(const ChangePost& cmd);
    int execute(const Bookmark& cmd);
    int execute(const SignUp& cmd);
    int execute(const SignIn& cmd);
    int execute(const SignOut& cmd);
    int execute(const ChangeProfile& cmd);
};
} // namespace trace
