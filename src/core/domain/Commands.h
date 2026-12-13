#pragma once
#include "Map.h"
#include <cstdint>
#include <stdexcept>
#include <variant>

namespace trace {
using Bytes = std::vector<uint8_t>;
std::string utf8(const std::wstring& value);
std::wstring wide(const std::string& value);
std::wstring trim(const std::wstring& value);

// 可直接向用户展示的校验错误。数据库诊断、文件路径等留在本机。
class UserError : public std::runtime_error {
public:
    explicit UserError(const std::wstring& message) : std::runtime_error(utf8(message)), text(message) {}
    std::wstring text;
};

void require(bool test, const wchar_t* message);
std::wstring checked(const std::wstring& input, size_t lower, size_t upper, const wchar_t* error);

// 日序号与分钟分别保存，所有客户端均按北京时间展示。
int nowMinutes();
int today();
int parseDay(const std::wstring& date);
std::wstring dateText(int day);
std::wstring dateTime(int minute);
std::wstring stateName(PostState state);
const std::vector<std::wstring>& categories();

struct Account {
    int id = 0;
    std::wstring login, name;
    bool admin = false;
    bool disabled = false;
};

enum class ClaimState { Pending, Approved, Declined, Cancelled, Done };
std::wstring claimName(ClaimState state);
struct Message {
    int sender = 0, at = 0;
    std::wstring text;
};
struct Claim {
    int id = 0, target = 0, linked = 0, owner = 0, applicant = 0, updated = 0;
    std::wstring title, proof, publisher, requester;
    ClaimState state = ClaimState::Pending;
    bool ownerOK = false, applicantOK = false;
    std::vector<Message> messages;
};
struct Notice {
    int id = 0, at = 0, post = 0, claim = 0;
    bool read = false;
    std::wstring text;
};
struct Ticket {
    int id = 0, post = 0, reporter = 0, at = 0;
    std::wstring reason, conclusion;
    bool resolved = false;
};
struct Snapshot {
    int64_t revision = -1; // 版本相同就不传输列表
    Account me;
    bool initialized = false;
    std::vector<Record> records;
    std::vector<int> favorites;
    std::vector<Claim> claims;
    std::vector<Notice> notices;
    std::vector<Account> accounts;
    std::vector<Ticket> reports;
};

struct SignUp {
    std::wstring login, name, password;
};
struct SignIn {
    std::wstring login, password;
};
struct SignOut {};
struct ChangeProfile {
    std::wstring name, currentPassword, newPassword;
};

struct SavePost {
    Record post;
    Bytes image{};
    bool removePhoto = false;
};
enum class PostAction { Withdraw, Reopen, Finish };
struct ChangePost {
    int id, version;
    PostAction action;
};
struct Bookmark {
    int id;
    bool enable;
};

struct Apply {
    int target, linked;
    std::wstring proof;
};
enum class Decision { Approve, Decline, Cancel, Confirm };
struct Decide {
    int claim;
    Decision action;
};
struct Say {
    int claim;
    std::wstring message;
};
struct ReadNotices {
    int id = 0;
};
struct Report {
    int post;
    std::wstring reason;
};
struct Moderate {
    int ticket;
    bool hide;
    std::wstring reason;
};
struct SetVisibility {
    int post;
    bool hide;
    std::wstring reason;
};
struct Suspend {
    int account;
    bool disabled;
};
using Command = std::variant<SignUp, SignIn, SignOut, ChangeProfile, SavePost, ChangePost, Bookmark, Apply,
                             Decide, Say, ReadNotices, Report, Moderate, SetVisibility, Suspend>;

// 本地与协作端使用同一组操作。账号在连接内保存，调用者不能传入操作者编号。
class Endpoint {
public:
    virtual ~Endpoint() = default;
    virtual int submit(const Command& command) = 0;
    virtual Bytes photo(int id) = 0;
    virtual Snapshot snapshot(int64_t previous = -1) = 0;
};
} // namespace trace
