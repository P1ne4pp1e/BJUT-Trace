#include "../core/Test.h"
#include "storage/Session.h"
#include "lan/Collaboration.h"
#include "domain/Photo.h"
#include <windows.h>
#include <fstream>
#include <chrono>
#include <random>
#include <thread>
using namespace trace;
using namespace std;

int peerTest(const wchar_t* path) {
    wifstream file{filesystem::path(path)};
    wstring address, invitation;
    if (!(file >> address >> invitation)) return 2;
    auto peer = connectHost(address, invitation);
    peer->submit(SignUp{L"study", L"测试客户端", L"test2026"});
    auto post = peer->snapshot().records.at(0);
    auto bytes = peer->photo(post.id);
    if (bytes.size() <= 32768 || decodeImage(bytes, 512).width != 384) return 3;
    peer->submit(Report{post.id, L"跨进程提交的测试反馈"});
    return 0;
}

static void externalPeer(const wstring& address, const wstring& invitation) {
    TempDatabase invite;
    wofstream(invite.path) << address << L" " << invitation << endl;
    wchar_t program[MAX_PATH]{};
    GetModuleFileNameW(nullptr, program, MAX_PATH);
    wstring args = L"\"" + wstring(program) + L"\" --peer \"" + invite.path.wstring() + L"\"";
    STARTUPINFOW info{sizeof(info)};
    PROCESS_INFORMATION peer{};
    if (!CreateProcessW(program, args.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
                        &info, &peer))
        throw runtime_error("could not launch test client");
    CloseHandle(peer.hThread);
    DWORD done = WaitForSingleObject(peer.hProcess, 20000);
    DWORD code = 1;
    GetExitCodeProcess(peer.hProcess, &code);
    CloseHandle(peer.hProcess);
    expect(done == WAIT_OBJECT_0 && code == 0,
           "separate process retrieves multi-packet image and submits feedback");
}
static Bytes largeImage() {
    Bytes bmp(54 + 384 * 384 * 3);
    auto header = [&](int offset, int n) { memcpy(&bmp[offset], &n, 4); };
    bmp[0] = 'B';
    bmp[1] = 'M';
    header(2, int(bmp.size()));
    header(10, 54);
    header(14, 40);
    header(18, 384);
    header(22, 384);
    bmp[26] = 1;
    bmp[28] = 24;
    mt19937 generator(42);
    for (size_t i = 54; i < bmp.size(); ++i)
        bmp[i] = uint8_t(generator());
    return bmp;
}

// 单独运行。覆盖用户最小化窗口或写长核验说明，超过旧的 90 秒空闲上限。
void longIdleTest() {
    TempDatabase file;
    Session host(file.path);
    host.submit(SignUp{L"local", L"主机", L"Strong101"});
    auto server = shareDatabase(file.path, L"127.0.0.1", 0);
    auto client = connectHost(server->address(), server->invitation());
    int id = client->submit(SignUp{L"visitor", L"失主", L"Student00"});
    std::this_thread::sleep_for(std::chrono::seconds(95));
    expect(client->snapshot().me.id == id, "approved peer remains connected during a long edit");
}

void collaborationTests() {
    TempDatabase data;
    Session host(data.path);
    host.submit(SignUp{L"local", L"主机", L"Strong101"});
    auto share = shareDatabase(data.path, L"127.0.0.1", 0);
    auto address = share->address();
    auto code = share->invitation();
    expect(code.size() >= 24, "session-specific invitation generated");
    auto wrong = code;
    wrong.back() = wrong.back() == L'B' ? L'C' : L'B';
    rejected([&] { connectHost(address, wrong); }, "wrong invitation is refused");
    auto mismatched = code;
    mismatched[0] = mismatched[0] == L'0' ? L'1' : L'0';
    rejected([&] { connectHost(address, mismatched); }, "invalid host fingerprint is refused");
    rejected([&] { connectHost(L"127.0.0.1:70000", code); }, "invalid port rejected before connect");
    rejected([&] { shareDatabase(data.path, L"0.0.0.0", 0); }, "host must choose one interface");
    auto a = connectHost(address, code);
    auto b = connectHost(address, code);
    expect(a->snapshot().initialized && !a->snapshot().me.id, "remote starts as guest");
    a->submit(SignUp{L"alice", L"张同学", L"secret101"});
    b->submit(SignUp{L"bob", L"李同学", L"secret102"});
    auto last = b->snapshot().revision;
    Record p;
    p.item = L"带贴纸的耳机";
    p.kind = 1;
    p.day = today() - 1;
    p.category = L"电子数码";
    p.place = placeIndex("library");
    p.level = 2;
    p.zone = zoneIndex("social4");
    p.question = L"盒子上写的是什么？";
    int id = a->submit(SavePost{p, largeImage()});
    externalPeer(address, code);
    expect(host.snapshot().reports.at(0).post == id, "separate process updates live host database");
    auto updated = b->snapshot(last);
    expect(updated.revision != last && updated.records.at(0).question == p.question,
           "two real clients share Chinese record");
    expect(b->snapshot(updated.revision).revision == -1, "idle refresh omits record list");
    {
        auto other = connectHost(address, code);
        other->submit(SignIn{L"alice", L"secret101"});
        auto draft = other->snapshot().records.at(0);
        draft.color = L"白色";
        other->submit(SavePost{draft});
        rejected([&] { a->submit(SavePost{draft}); }, "stale LAN edit cannot overwrite another client");
    }
    auto request = b->submit(Apply{id, 0, L"学而时习之"});
    a->submit(Decide{request, Decision::Approve});
    a->submit(Say{request, L"约在二楼靠窗处"});
    expect(b->snapshot().claims.at(0).messages.front().text == L"约在二楼靠窗处", "peer can see conversation");
    expect(host.snapshot().claims.empty(), "host account does not see private exchange");
    rejected([&] { b->submit(Suspend{1, true}); }, "remote member cannot perform administrator commands");
    b->submit(Decide{request, Decision::Confirm});
    a->submit(Decide{request, Decision::Confirm});
    expect(host.snapshot().records[0].state == PostState::Returned, "local owner sees remote completion");
    auto start = chrono::steady_clock::now();
    share.reset();
    expect(chrono::steady_clock::now() - start < chrono::seconds(2), "sharing stops promptly with idle peers");
    bool offline = false;
    try {
        a->snapshot();
    } catch (const std::exception&) {
        offline = true;
    }
    expect(offline, "stop disconnects old clients");
    share = shareDatabase(data.path, L"127.0.0.1", 0);
    expect(share->invitation() != code, "restart rotates invitation");
    auto again = connectHost(share->address(), share->invitation());
    again->submit(SignIn{L"bob", L"secret102"});
    expect(again->snapshot().claims.at(0).state == ClaimState::Done, "reconnect recovers persistent exchange");
}
