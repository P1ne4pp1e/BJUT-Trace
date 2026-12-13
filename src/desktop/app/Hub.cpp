#include "Frame.h"
#include "Sheet.h"
#include <set>

using namespace std;
namespace trace {
void Frame::resetHub() {
    hub = previousHub = Hub::Campus;
    hubPage = 0;
    hubPages = 1;
    linkedId = 0;
    rows.clear();
    if (searchBox.GetSafeHwnd()) searchBox.ShowWindow(SW_SHOWNA);
    redraw(false);
}

void Frame::openHub(Hub target, int arg) {
    if (target == Hub::Campus) {
        resetHub();
        return;
    }
    if (!authorize()) return;
    if (target >= Hub::Reports && !data.me.admin) throw UserError(L"此操作需要管理员权限");
    bool returning = previousHub == target && !arg;
    adding = playing = help = false;
    detail = -1;
    clearSearch();
    preview = {};
    previewId = 0;
    searchBox.ShowWindow(SW_HIDE);
    hub = target;
    hubPage = returning ? savedPage : 0;
    previousHub = Hub::Campus;
    linkedId = 0;
    if (target == Hub::Matches && arg) sourceId = arg;
    if (target == Hub::Claims && arg) {
        claimId = arg;
        claimFilter = 0;
    }
    updateHub();
    redraw(false);
}

void Frame::openPost(int id, int source) {
    int index = indexOf(id);
    require(index >= 0, L"线索已结束或暂停公开，请在交接记录中查看相关进展");
    Hub from = hub;
    int fromPage = hubPage;
    changeMode(Mode::Browse);
    previousHub = from;
    savedPage = fromPage;
    linkedId = source;
    displayRecord(index);
}
void Frame::updateHub() {
    if (hub == Hub::Campus) return;
    rows.clear();
    if (hub == Hub::Claims) {
        for (int i = 0; i < int(data.claims.size()); ++i) {
            auto& c = data.claims[i];
            if (claimFilter == 1 && c.owner != data.me.id) continue;
            if (claimFilter == 2 && c.applicant != data.me.id) continue;
            if (claimFilter == 3 && c.state != ClaimState::Approved && c.state != ClaimState::Pending) continue;
            rows.push_back(i);
        }
        if (ranges::none_of(rows, [&](int i) { return data.claims[i].id == claimId; })) {
            claimId = rows.empty() ? 0 : data.claims[rows.front()].id;
        }
    } else if (hub == Hub::Matches) {
        auto from = lookup(sourceId);
        auto available = [&](const Record& r) { return r.owner == data.me.id && r.state == PostState::Open; };
        if (!from || !available(*from)) {
            auto first =
                ranges::find_if(records, [&](const Record& r) { return available(r) && !r.route.empty(); });
            if (first == records.end()) first = ranges::find_if(records, available);
            sourceId = first == records.end() ? 0 : first->id;
            from = lookup(sourceId);
        }
        suggestions = from ? rankMatches(*from, records, network) : vector<Match>{};
    } else if (hub == Hub::Statistics) {
        stats = statistics(records);
    } else if (hub == Hub::Inbox || hub == Hub::Reports || hub == Hub::Accounts) {
        size_t n = hub == Hub::Inbox     ? data.notices.size()
                   : hub == Hub::Reports ? data.reports.size()
                                         : data.accounts.size();
        for (int i = 0; i < int(n); ++i)
            rows.push_back(i);
    } else {
        set<int> favorites(data.favorites.begin(), data.favorites.end());
        for (int i = 0; i < int(records.size()); ++i) {
            auto& r = records[i];
            if (hub == Hub::AllPosts || (hub == Hub::Posts && r.owner == data.me.id) ||
                (hub == Hub::Favorites && favorites.contains(r.id)))
                rows.push_back(i);
        }
    }
}
void Frame::hubCommand(Action what, int arg) {
    switch (what) {
    case Action::Refresh: synchronize(true); break;
    case Action::Hub: openHub(Hub(arg)); break;
    case Action::OpenPost: openPost(arg); break;
    case Action::Score: showScore(arg); break;
    case Action::Follow: openPost(arg, sourceId); break;
    case Action::Favorite: {
        if (!authorize()) break;
        bool enable = ranges::find(data.favorites, arg) == data.favorites.end();
        send(Bookmark{arg, enable});
        notice(enable ? L"已加入收藏" : L"已取消收藏");
        break;
    }
    case Action::Apply:
        if (authorize()) startApplication(arg, linkedId);
        break;
    case Action::Report:
        if (authorize()) reportPost(arg);
        break;
    case Action::Suggest: openHub(Hub::Matches, arg); break;
    case Action::ViewRoute: {
        auto p = lookup(arg);
        require(p && p->owner == data.me.id && p->route.size() >= 2, L"没有可回顾的路线");
        auto path = p->route;
        changeMode(Mode::Route);
        demo = false;
        stops = std::move(path);
        refreshPath();
        break;
    }
    case Action::Source: {
        vector<int> ids;
        vector<wstring> titles;
        int selectedSource = 0;
        for (auto& r : records)
            if (r.owner == data.me.id && r.state == PostState::Open) {
                if (r.id == sourceId) selectedSource = int(ids.size());
                ids.push_back(r.id);
                titles.push_back((r.kind == 1 ? L"招领   " : L"寻物   ") + r.item + L"  ·  " +
                                 dateTime(r.at()) + L"   #" + to_wstring(r.id));
            }
        require(!ids.empty(), L"请先发布一条寻物或招领");
        Sheet box(this, L"选择匹配线索", 540, 272, L"可更换为自己发布的任何一条进行中的线索。");
        box.combo(410, {30, 105, 480, 39}, titles, selectedSource);
        box.footer(L"查看匹配");
        box.accept = [&] { sourceId = ids.at(box.choice(410)); };
        if (form(box) == IDOK) openHub(Hub::Matches, sourceId);
        break;
    }
    case Action::OpenClaim:
        if (hub == Hub::Claims)
            claimId = arg;
        else
            openHub(Hub::Claims, arg);
        break;
    case Action::ClaimFilter:
        claimFilter = arg;
        claimId = hubPage = 0;
        updateHub();
        break;
    case Action::Decide: {
        Decision decision = Decision(arg);
        auto title = decision == Decision::Approve   ? L"通过核验"
                     : decision == Decision::Confirm ? L"确认已交接"
                     : decision == Decision::Decline ? L"拒绝申请"
                                                     : L"取消申请或交接";
        auto text = decision == Decision::Approve   ? L"关联线索将暂停公开，其他待处理的申请会结束。"
                    : decision == Decision::Confirm ? L"请仅在物品已交还时确认。双方都确认后，线索会结束。"
                    : decision == Decision::Decline ? L"本次申请和对话将结束，线索仍保留。"
                                                    : L"本次对话将结束，尚在交接的线索将恢复公开。";
        if (confirm(title, text, L"确定", decision == Decision::Decline || decision == Decision::Cancel)) {
            send(Decide{claimId, decision});
            notice(L"交接状态已更新");
        }
        break;
    }
    case Action::SendChat: sendChat(); break;
    case Action::Conversation: {
        auto c = claim(claimId);
        if (!c) break;
        wstring text = L"核验说明 · " + c->requester + L"\r\n" + c->proof;
        for (auto& m : c->messages)
            text += L"\r\n\r\n" + dateTime(m.at) + L"  ·  " +
                    (m.sender == c->owner ? c->publisher : c->requester) + L"\r\n" + m.text;
        showText(c->title + L" · 完整对话", text);
        break;
    }
    case Action::ReadAll:
        send(ReadNotices{});
        notice(L"通知已全部标为已读");
        break;
    case Action::SeeNotice: openNotice(arg); break;
    case Action::Moderate: {
        auto it = ranges::find(data.reports, arg, &Ticket::id);
        if (it != data.reports.end()) moderate(it->id, it->post);
        break;
    }
    case Action::Visibility: moderate(0, arg); break;
    case Action::Suspend: {
        auto it = ranges::find(data.accounts, arg, &Account::id);
        if (it == data.accounts.end() || !data.me.admin) break;
        bool disabled = it->disabled;
        if (confirm((disabled ? L"恢复账号 · " : L"停用账号 · ") + it->name,
                    disabled ? L"该用户可以再次登录，进行中的线索将恢复显示。"
                             : L"该账号将不能登录，线索不再公开，进行中的交接将取消。",
                    disabled ? L"恢复" : L"停用", !disabled)) {
            send(Suspend{arg, !disabled});
            notice(disabled ? L"账号已恢复" : L"账号已停用");
        }
        break;
    }
    case Action::Export: exportStats(arg != 0); break;
    case Action::Ranking: {
        const auto& items = arg ? stats.locations : stats.categories;
        wstring lines;
        int rank = 0;
        for (const auto& [label, count] : items)
            lines += to_wstring(++rank) + L"    " + label + L"    ·    " + to_wstring(count) + L" 条\r\n";
        showText(arg ? L"地点排行" : L"分类排行", lines);
        break;
    }
    default: break;
    }
}
} // namespace trace
