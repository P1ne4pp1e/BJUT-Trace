#include "Session.h"
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>

using namespace std;
namespace trace {
static Bytes saltBytes() {
    Bytes salt(16);
    if (BCryptGenRandom(nullptr, salt.data(), ULONG(salt.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
        throw runtime_error("secure random source unavailable");
    return salt;
}
static Bytes hashPassword(const wstring& password, Bytes salt) {
    require(password.size() >= 8 && password.size() <= 72 && trim(password).size() >= 8,
            L"密码需为 8 至 72 个字符");
    auto raw = utf8(password);
    Bytes result(32);
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0)
        throw runtime_error("SHA-256 unavailable");
    // 每个用户独立随机盐，数据库不保存明文密码。
    auto status =
        BCryptDeriveKeyPBKDF2(alg, reinterpret_cast<PUCHAR>(raw.data()), ULONG(raw.size()), salt.data(),
                              ULONG(salt.size()), 210000, result.data(), ULONG(result.size()), 0);
    SecureZeroMemory(raw.data(), raw.size());
    BCryptCloseAlgorithmProvider(alg, 0);
    if (status < 0) throw runtime_error("password derivation failed");
    return result;
}
static bool matches(const wstring& password, const Bytes& salt, const Bytes& stored) {
    auto hash = hashPassword(password, salt);
    if (stored.size() != hash.size()) return false;
    unsigned difference = 0;
    for (size_t i = 0; i < stored.size(); ++i)
        difference |= stored[i] ^ hash[i];
    return difference == 0;
}
int Session::execute(const SignUp& cmd) {
    auto login = checked(cmd.login, 3, 32, L"登录名需为 3 至 32 位");
    for (wchar_t c : login)
        require((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'.' ||
                    c == L'-' || c == L'_',
                L"登录名可使用字母、数字、点、减号和下划线");
    auto name = checked(cmd.name, 1, 16, L"昵称需为 1 至 16 个字符");
    require(!Statement(db, "SELECT 1 FROM users WHERE login=?").bind(login).next(), L"该登录名已被使用");
    bool first = !db.number("SELECT EXISTS(SELECT 1 FROM users)");
    require(!first || local, L"请先在主机上创建管理员账号");
    auto salt = saltBytes();
    auto digest = hashPassword(cmd.password, salt);
    Statement(db, "INSERT INTO users(login,name,salt,digest,admin) VALUES(?,?,?,?,?)")
        .bind(login, name, salt, digest, int(first))
        .run();
    return db.lastId();
}
int Session::execute(const SignIn& cmd) {
    Statement q(db, "SELECT id,salt,digest,disabled FROM users WHERE login=?");
    q.bind(checked(cmd.login, 3, 32, L"请填写登录名"));
    require(q.next() && matches(cmd.password, q.blob(1), q.blob(2)), L"登录名或密码不正确");
    require(!q.integer(3), L"此账号已停用");
    return q.integer(0);
}
int Session::execute(const SignOut&) {
    return 0;
}
int Session::execute(const ChangeProfile& cmd) {
    auto name = checked(cmd.name, 1, 16, L"昵称需为 1 至 16 个字符");
    if (!cmd.newPassword.empty()) {
        Statement q(db, "SELECT salt,digest FROM users WHERE id=?");
        q.bind(user);
        require(q.next() && matches(cmd.currentPassword, q.blob(0), q.blob(1)), L"当前密码不正确");
        auto salt = saltBytes();
        Statement(db, "UPDATE users SET salt=?,digest=?,login_version=login_version+1 WHERE id=?")
            .bind(salt, hashPassword(cmd.newPassword, salt), user)
            .run();
    }
    Statement(db, "UPDATE users SET name=? WHERE id=?").bind(name, user).run();
    return user;
}
} // namespace trace
