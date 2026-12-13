#include "Test.h"
#include "storage/Session.h"
#include <algorithm>
#include <future>

using namespace trace;
using namespace std;

static Record getPost(const Snapshot& s, int id) {
    for (auto& r : s.records)
        if (r.id == id) return r;
    throw runtime_error("missing post");
}
static Claim getClaim(const Snapshot& s, int id) {
    for (auto& c : s.claims)
        if (c.id == id) return c;
    throw runtime_error("missing claim");
}

void claimTests() {
    TempDatabase data;
    Session a(data.path), b(data.path), c(data.path), visitor(data.path);
    a.submit(SignUp{L"owner", L"发布人", L"passwordA"});
    b.submit(SignUp{L"finder", L"同学乙", L"passwordB"});
    c.submit(SignUp{L"other", L"同学丙", L"passwordC"});
    Record p;
    p.day = today() - 1;
    p.minutes = 909;
    p.place = placeIndex("t3");
    p.item = L"黑色充电宝";
    p.kind = 1;
    p.category = L"电子数码";
    p.question = L"请说明侧面贴纸";
    int found = a.submit(SavePost{p});
    p.kind = 2;
    p.minutes = 850;
    int lost = b.submit(SavePost{p});
    rejected([&] { a.submit(Apply{found, 0, L"自己的物品"}); }, "no self claims");
    rejected([&] { c.submit(Apply{found, lost, L"对方账号的记录"}); }, "no linking another user's post");
    rejected([&] { b.submit(Apply{found, 0, L" "}); }, "blank proof rejected");
    int first = b.submit(Apply{found, lost, L"侧面有一张蓝色的猫贴纸"});
    rejected([&] { b.submit(Apply{found, lost, L"重复核验"}); }, "no duplicate claims");
    expect(c.snapshot().claims.empty() && visitor.snapshot().claims.empty(),
           "proof visible to participants only");
    expect(getClaim(a.snapshot(), first).proof.find(L"猫") != wstring::npos, "author can check private proof");
    int another = c.submit(Apply{found, 0, L"猜测物品外观"});
    rejected([&] { c.submit(Decide{first, Decision::Approve}); }, "outsider cannot approve");
    rejected([&] { b.submit(Decide{first, Decision::Approve}); }, "applicant cannot approve");
    a.submit(Decide{first, Decision::Approve});
    expect(getClaim(c.snapshot(), another).state == ClaimState::Declined, "other claims released on approval");
    expect(getPost(a.snapshot(), found).state == PostState::Handoff &&
               getPost(b.snapshot(), lost).state == PostState::Handoff,
           "two linked posts locked together");
    expect(visitor.snapshot().records.empty(), "no offers for items awaiting exchange");
    rejected([&] { c.submit(Say{first, L"拦截交接"}); }, "chat restricted to both parties");
    a.submit(Say{first, L"放学后在三教门口见面"});
    expect(getClaim(b.snapshot(), first).messages.back().text.find(L"三教") != wstring::npos,
           "private chat received");
    expect(!b.snapshot().notices.empty() && !b.snapshot().notices.front().read, "unread event for peer");
    b.submit(ReadNotices{});
    expect(b.snapshot().notices.front().read, "read state persists");
    b.submit(Decide{first, Decision::Confirm});
    rejected([&] { b.submit(Decide{first, Decision::Confirm}); }, "one device cannot confirm twice");
    expect(getPost(b.snapshot(), lost).state == PostState::Handoff, "only one confirmation keeps reservation");
    a.submit(Decide{first, Decision::Confirm});
    expect(getPost(a.snapshot(), found).state == PostState::Returned &&
               getPost(b.snapshot(), lost).state == PostState::Returned &&
               getClaim(b.snapshot(), first).state == ClaimState::Done,
           "both confirm closes both reports");
    rejected([&] { b.submit(Decide{first, Decision::Cancel}); }, "completed exchange cannot be undone");
    rejected([&] { b.submit(Say{first, L"已关闭对话"}); }, "closed exchange chat read only");

    int next = b.submit(SavePost{p});
    int application = a.submit(Apply{next, 0, L"我捡到了，电量显示 36%"});
    b.submit(Decide{application, Decision::Approve});
    a.submit(Decide{application, Decision::Cancel});
    expect(getPost(visitor.snapshot(), next).state == PostState::Open, "cancel releases reserved item");
    int pending = c.submit(Apply{next, 0, L"门口拾到同款"});
    b.submit(ChangePost{next, getPost(b.snapshot(), next).version, PostAction::Withdraw});
    expect(getClaim(c.snapshot(), pending).state == ClaimState::Cancelled, "withdraw cancels pending claims");

    int target = b.submit(SavePost{p});
    int ac = a.submit(Apply{target, 0, L"校门附近拾到"});
    int cc = c.submit(Apply{target, 0, L"三教附近拾到"});
    Session secondDevice(data.path);
    secondDevice.submit(SignIn{L"finder", L"passwordB"});
    auto approve = [](Session& session, int id) {
        try {
            session.submit(Decide{id, Decision::Approve});
            return true;
        } catch (const UserError&) {
            return false;
        }
    };
    auto task = async(launch::async, approve, ref(secondDevice), ac);
    auto other = approve(b, cc);
    expect(task.get() != other, "simultaneous approvals permit exactly one handoff");
}
