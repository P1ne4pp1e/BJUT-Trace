#include "Test.h"
#include "storage/Session.h"
#include <windows.h>

using namespace trace;

TempDatabase::TempDatabase() {
    wchar_t temp[MAX_PATH];
    if (!GetTempFileNameW(std::filesystem::temp_directory_path().c_str(), L"bjt", 0, temp))
        throw std::runtime_error("temporary database creation failed");
    path = temp;
}
TempDatabase::~TempDatabase() {
    std::error_code ec;
    for (auto suffix : {L"", L"-wal", L"-shm"}) {
        std::filesystem::remove(path.wstring() + suffix, ec);
        if (ec) std::cerr << "temporary db cleanup: " << ec.message() << '\n';
    }
}

void accountTests() {
    TempDatabase data;
    {
        Session owner(data.path);
        expect(owner.snapshot().me.id == 0, "empty database opens for guest browsing");
        owner.submit(SignUp{L"Lin.01", L"林同学", L"pass123!"});
        auto user = owner.snapshot().me;
        expect(user.id && user.admin && user.name == L"林同学", "first local user initializes management");
        owner.submit(SignOut{});
        expect(!owner.snapshot().me.id, "sign out removes the active identity");
    }
    Session second(data.path);
    rejected([&] { second.submit(SignUp{L"lin.01", L"重名", L"try12345"}); },
             "login names are case insensitive");
    rejected([&] { second.submit(SignIn{L"lin.01", L"wrongpass"}); },
             "wrong password fails without signing in");
    second.submit(SignIn{L"lin.01", L"pass123!"});
    expect(second.snapshot().me.name == L"林同学", "credentials survive process restart");
    Session peer(data.path);
    peer.submit(SignUp{L"peer", L"唐同学", L"other123"});
    expect(!peer.snapshot().me.admin, "second user is an ordinary member");
    rejected(
        [&] {
            Session another(data.path);
            another.submit(SignUp{L"abc", L" ", L"secret123"});
        },
        "empty nickname is rejected");
}
