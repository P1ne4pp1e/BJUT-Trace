#include "Frame.h"
using namespace std;
namespace trace {
void Frame::hubClaims(Draw& d, Box b) {
    double left = b.x, y = b.y, right = b.x + b.w;
    double col = clamp(b.w * .32, 238., 348.);
    segments(d, {left, y, col, 37}, Action::ClaimFilter, claimFilter, {L"全部", L"收到", L"发出", L"进行中"});
    auto current = claim(claimId);
    if (!current) {
        hubPage = 0;
        hubPages = 1;
        hubEmpty(d, {left, y + 50, b.w, b.h - 50}, L"暂无符合条件的申请",
                 L"通过地图或智能匹配提交申请后，可在此跟进。");
        return;
    }
    double step = height < 800 ? 77 : 90;
    int perPage = max(1, int((b.h - 105) / step));
    // 按稳定编号回到所在页。新留言重排、调整窗口或从通知跳转时保留正确的选中项。
    claimsPerPage = perPage;
    auto selectedRow = ranges::find_if(rows, [&](int index) { return data.claims[index].id == claimId; });
    if (selectedRow != rows.end()) hubPage = int(selectedRow - rows.begin()) / perPage;
    hubPageBar(d, {b.x, b.y, col, b.h}, int(rows.size()), perPage);
    double py = y + 52;
    for (int row = hubPage * perPage; row < min(int(rows.size()), (hubPage + 1) * perPage); ++row, py += step) {
        auto& c = data.claims[rows[row]];
        bool active = c.id == claimId;
        Box card{left, py, col, step - 7};
        d.rect(card, active ? Mint : card.has(mouse) ? Mist : Paper, 9, active ? 0xFFA4D7D1 : Border);
        d.text(c.title, {left + 14, py + 9, col - 97, 25}, 14.6, Deep, true);
        d.text(claimName(c.state), {left + col - 86, py + 9, 72, 25}, 12.5,
               c.state == ClaimState::Pending ? Orange : Teal, true, 2);
        auto peer = (c.owner == data.me.id ? L"收到 · " + c.requester : L"发给 · " + c.publisher);
        d.text(peer + L"   " + dateTime(c.updated).substr(5), {left + 14, py + step - 43, col - 25, 25}, 12.5,
               Body);
        hot(card, Action::OpenClaim, c.id);
    }
    double x = left + col + 38, w = right - x, end = y + b.h - 4;
    d.rect({x - 20, y + 1, 1, b.h - 5}, Border);
    auto& c = *current;
    bool owner = c.owner == data.me.id;
    bool approved = c.state == ClaimState::Approved;
    bool pendingClaim = c.state == ClaimState::Pending;
    bool done = c.state == ClaimState::Done;
    bool mine = owner ? c.ownerOK : c.applicantOK;
    bool theirs = owner ? c.applicantOK : c.ownerOK;
    auto peer = owner ? c.requester : c.publisher;
    d.text(c.title, {x, y, w - 94, 30}, 18, Deep, true);
    Box status{right - 79, y + 1, 79, 28};
    d.rect(status, pendingClaim ? Peach : Mint, 8);
    d.text(claimName(c.state), status, 13, pendingClaim ? Orange : Teal, true, 1);
    wstring subtitle = (owner ? L"申请人  " : L"发布人  ") + peer + L"   ·   线索 #" + to_wstring(c.target);
    if (c.linked) subtitle += L"  ↔  #" + to_wstring(c.linked);
    d.text(subtitle, {x, y + 35, w, 23}, 13.1, Muted);
    y += 71;
    Box proof{x, y, w, 78};
    d.rect(proof, 0xFFF1F6F9, 9);
    d.text(L"核验说明   ·   仅双方可见", {x + 13, y + 8, w - 135, 26}, 12.9, Body, true);
    d.text(c.proof, {x + 13, y + 37, w - 26, 30}, 14.1, Deep);
    hot(proof, Action::Conversation);
    button(d, {right - 108, y + 7, 95, 27}, Action::Conversation, 0, L"查看全文", Paper, Pine, 12.5, true);
    y += 92;
    button(d, {right - 115, y, 114, 31}, Action::Conversation, 0, L"完整对话", Mist, Body, 13, true,
           Icon::Message);
    d.text(L"留言   ·   " + to_wstring(c.messages.size()), {x, y, w - 133, 31}, 15, Deep, true);
    y += 43;
    double footer = end - 105;
    if (c.messages.empty()) {
        d.text(L"双方可以留言补充细节。", {x, y, w, 33}, 13.5, Muted);
    } else {
        auto lines = max(1, int((footer - y - 4) / 50));
        auto first = max(0, int(c.messages.size()) - lines);
        for (int i = first; i < int(c.messages.size()); ++i, y += 50) {
            auto& msg = c.messages[i];
            bool me = msg.sender == data.me.id;
            auto label = (me ? L"我" : peer) + L"   ·   " + dateTime(msg.at).substr(5);
            d.text(label, {x + 1, y, w - 3, 18}, 12, me ? Teal : Muted, true);
            d.text(msg.text, {x + 1, y + 19, w - 3, 24}, 14.2, Deep);
            hot({x, y, w, 46}, Action::Conversation);
        }
    }
    d.rect({x, footer, w, 1}, Border);
    wstring hint;
    if (approved) {
        hint = mine     ? L"你已确认，等待对方确认。"
               : theirs ? L"对方已确认。收到物品后，请确认交接。"
                        : L"核验已通过。请在实际交接后确认。";
    } else if (pendingClaim)
        hint = owner ? L"请核实对方提供的特征，再决定是否通过。" : L"已提交申请，等待发布人核验。";
    else
        hint = done ? L"双方已确认交接，关联线索已结束。" : L"本次申请已结束，对话已保留。";
    d.text(hint, {x, footer + 9, w, 26}, 13, done ? Teal : Body, true);
    double by = footer + 47;
    if (pendingClaim || approved) {
        button(d, {x, by, 108, 39}, Action::SendChat, 0, L"留言", Mint, Pine, 14, true, Icon::Message);
        if (approved) {
            button(d, {right - 229, by, 106, 39}, Action::Decide, int(Decision::Cancel), L"取消交接", Peach,
                   Orange, 13, true);
            if (!mine)
                button(d, {right - 112, by, 112, 39}, Action::Decide, int(Decision::Confirm), L"确认交接", Pine,
                       Paper, 14, true);
            else
                d.text(L"已确认", {right - 112, by, 112, 39}, 14, Teal, true, 1);
        } else if (owner) {
            button(d, {right - 226, by, 100, 39}, Action::Decide, int(Decision::Decline), L"拒绝", Peach,
                   Orange, 14, true);
            button(d, {right - 114, by, 114, 39}, Action::Decide, int(Decision::Approve), L"通过核验", Pine,
                   Paper, 14, true);
        } else
            button(d, {right - 112, by, 112, 39}, Action::Decide, int(Decision::Cancel), L"撤回申请", Peach,
                   Orange, 13, true);
    } else
        button(d, {x, by, 132, 39}, Action::Hub, int(Hub::Posts), L"查看我的发布", Mint, Pine, 13, true);
}
void Frame::hubStats(Draw& d, Box b) {
    double x = b.x, y = b.y, w = b.w;
    double col = (w - 4 * 12) / 5;
    bool compact = b.h < 510;
    double h = compact ? 86 : 112;
    const struct Metric {
        const wchar_t* title;
        int n;
        Ink bg, fg;
    } metrics[] = {{L"寻物", stats.lost, Peach, Orange},
                   {L"招领", stats.found, Mint, Teal},
                   {L"进行中", stats.open, BlueIce, Blue},
                   {L"待交接", stats.handoff, Mist, Body},
                   {L"已找回", stats.returned, Pine, Paper}};
    int i = 0;
    for (auto& item : metrics) {
        double left = x + i++ * (col + 12);
        d.rect({left, y, col, h}, item.bg, 13);
        d.text(item.title, {left + 16, y + h * .12, col - 28, 25}, 14, item.fg, true);
        d.text(to_wstring(item.n), {left + 16, y + h * .42, col - 25, 39}, 27, item.fg, true);
    }
    y += h + 22;
    double half = (w - 42) * .5;
    auto list = [&](int group, double left, const wstring& name, const vector<pair<wstring, int>>& ranked,
                    Ink fg) {
        d.text(name, {left, y, half - 120, 32}, 16.5, Deep, true);
        int n = min(int(ranked.size()), clamp(int((b.y + b.h - y - 58) / 43), 1, 10));
        if (n)
            button(d, {left + half - 106, y, 106, 30}, Action::Ranking, group,
                   L"全部 " + to_wstring(ranked.size()) + L" 项", Mist, Pine, 13, true);
        if (!n) d.text(L"暂无数据", {left, y + 44, half, 26}, 14, Muted);
        for (int j = 0; j < n; ++j) {
            auto& [label, total] = ranked[j];
            double row = y + 46 + j * 43.;
            d.text(label, {left, row, half - 67, 22}, 13.5, Body, true);
            d.text(to_wstring(total) + L" 条", {left + half - 63, row, 63, 22}, 13, fg, true, 2);
            d.rect({left, row + 27, half, 5}, Fog, 2.5);
            d.rect({left, row + 27, half * total / ranked.front().second, 5}, fg, 2.5);
        }
    };
    list(0, x, L"物品分类", stats.categories, Teal);
    list(1, x + half + 42, L"高频地点", stats.locations, Blue);
}
} // namespace trace
