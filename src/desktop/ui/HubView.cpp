#include "Frame.h"

using namespace std;
namespace trace {
namespace {
struct Section {
    Hub id;
    const wchar_t* title;
    Icon icon;
    const wchar_t* subtitle;
};
constexpr Section sections[]{
    {Hub::Posts, L"我的发布", Icon::Tag, L"查看线索、更新物品信息或标记已经找回。"},
    {Hub::Favorites, L"我的收藏", Icon::Star, L"只显示你仍能查看的线索。"},
    {Hub::Matches, L"智能匹配", Icon::Search, L"按物品特征、相隔时间和校园位置排序，分数仅供核对。"},
    {Hub::Claims, L"我的交接", Icon::Message, L"先核验物品特征，在公共场所交接后由双方分别确认。"},
    {Hub::Inbox, L"消息通知", Icon::Clock, L"最近 200 条匹配提醒、交接进展和处理结果。"},
    {Hub::Statistics, L"线索统计", Icon::Bars, L"统计当前可见的有效线索，已撤下与已下架的记录不计入图表。"},
    {Hub::Reports, L"举报处理", Icon::Eye, L"核对举报内容和原始线索，处理结果将通知举报人。"},
    {Hub::AllPosts, L"线索管理", Icon::Layers, L"下架异常线索或恢复已核实的记录。"},
    {Hub::Accounts, L"账号管理", Icon::Account, L"停用账号会隐藏其线索，并取消进行中的交接。"}};
} // namespace
void Frame::renderHub(Draw& d) {
    d.rect({0, top, width, height - top}, 0xFFF1F6F6);
    bool compact = height < 790;
    double margin = compact ? 18 : 28;
    double maxWidth = min(width - 2 * margin, 1410.);
    double x = (width - maxWidth) / 2, y = top + margin, h = mapH() - 2 * margin;
    double rail = width < 1200 ? 204 : 228;
    double gap = compact ? 16 : 22;
    d.rect({x, y, rail, h}, Paper, 15, Border);
    d.disk({x + 42, y + 42}, 21, Mint);
    d.icon(Icon::Account, {x + 42, y + 42}, Pine, 23);
    d.text(data.me.name, {x + 76, y + 18, rail - 87, 27}, 15.6, Deep, true);
    d.text(data.me.admin ? L"管理员" : L"校园用户", {x + 76, y + 45, rail - 87, 20}, 12.7, Muted);
    d.rect({x + 19, y + 81, rail - 38, 1}, Border);
    double py = y + 96;
    double step = min(49., (h - 190) / (data.me.admin ? 9. : 6.));
    for (auto& item : sections) {
        if (item.id >= Hub::Reports && !data.me.admin) break;
        Box row{x + 11, py, rail - 22, step - 4};
        bool active = item.id == hub;
        if (active || row.has(mouse)) d.rect(row, active ? Mint : Mist, 8);
        auto fg = active ? Pine : Body;
        d.icon(item.icon, {x + 35, row.center().y}, active ? Teal : Muted, 18);
        d.text(item.title, {x + 57, row.y, row.w - 81, row.h}, 14.6, fg, active);
        int count = item.id == Hub::Inbox     ? unread
                    : item.id == Hub::Reports ? int(ranges::count(data.reports, false, &Ticket::resolved))
                                              : 0;
        if (count) {
            auto label = count > 99 ? L"99+" : to_wstring(count);
            Box box{x + rail - 51, row.center().y - 10, 29, 20};
            d.rect(box, Peach, 9);
            d.text(label, box, 11.7, Orange, true, 1);
        }
        hot(row, Action::Hub, int(item.id));
        py += step;
    }
    button(d, {x + 15, y + h - 89, rail - 30, 34}, Action::Profile, 0, L"账号设置", Mist, Body, 13.5, true);
    button(d, {x + 15, y + h - 48, rail - 30, 33}, Action::Logout, 0,
           workspace->mode() == ModeOfUse::Practice ? L"退出体验" : L"退出登录", 0, Muted, 13.2);
    Box paper{x + rail + gap, y, maxWidth - rail - gap, h};
    d.rect(paper, Paper, 15, Border);
    auto& item = sections[int(hub)];
    double left = paper.x + 26, right = paper.x + paper.w - 26;
    d.text(item.title, {left, y + 18, paper.w - 270, 34}, 22, Deep, true);
    d.text(item.subtitle, {left, y + 55, paper.w - 56, 22}, 13, Muted);
    if (hub == Hub::Inbox && unread)
        button(d, {right - 238, y + 18, 115, 34}, Action::ReadAll, 0, L"全部已读", Mint, Pine, 13.5, true,
               Icon::Check);
    if (hub == Hub::Statistics) {
        button(d, {right - 357, y + 18, 108, 34}, Action::Export, 1, L"统计 CSV", Mint, Pine, 13.5, true);
        button(d, {right - 238, y + 18, 115, 34}, Action::Export, 0, L"明细 CSV", Mist, Pine, 13.5, true);
    }
    button(d, {right - 112, y + 18, 112, 34}, Action::Hub, int(Hub::Campus), L"返回地图", Mist, Body, 13.5,
           true, Icon::Back);
    d.rect({left, y + 91, right - left, 1}, Border);
    Box content{left, y + 106, right - left, h - 120};
    if (hub == Hub::Matches)
        hubMatches(d, content);
    else if (hub == Hub::Claims)
        hubClaims(d, content);
    else if (hub == Hub::Statistics)
        hubStats(d, content);
    else
        hubList(d, content);
    if (!message.empty()) {
        double w = min(width - 70, d.measure(message, 14, true) + 42);
        Box prompt{(width - w) / 2, height - 70, w, 41};
        d.rect(prompt, 0xF117393E, 12);
        d.text(message, prompt, 14, Paper, true, 1);
    }
}
void Frame::hubPageBar(Draw& d, Box b, int count, int perPage) {
    hubPages = max(1, (count + perPage - 1) / perPage);
    hubPage = clamp(hubPage, 0, hubPages - 1);
    if (hubPages <= 1) return;
    double y = b.y + b.h - 40;
    d.rect({b.x, y - 10, b.w, 1}, Border);
    button(d, {b.x, y, 76, 32}, Action::Prev, 0, L"上一页", hubPage ? Mist : 0, hubPage ? Pine : Muted, 13,
           true);
    d.text(to_wstring(hubPage + 1) + L"   /   " + to_wstring(hubPages), {b.x + 80, y, b.w - 160, 32}, 13, Body,
           true, 1);
    button(d, {b.x + b.w - 76, y, 76, 32}, Action::Next, 0, L"下一页", hubPage + 1 < hubPages ? Mist : 0,
           hubPage + 1 < hubPages ? Pine : Muted, 13, true);
}
void Frame::hubEmpty(Draw& d, Box b, const wstring& title, const wstring& subtitle) {
    auto mid = b.center();
    d.disk({mid.x, mid.y - 61}, 30, Mint);
    d.icon(sections[int(hub)].icon, {mid.x, mid.y - 61}, Teal, 29);
    d.text(title, {b.x, mid.y - 9, b.w, 32}, 19, Deep, true, 1);
    d.text(subtitle, {b.x, mid.y + 32, b.w, 25}, 14, Muted, false, 1);
    if (hub == Hub::Posts || (hub == Hub::Matches && !sourceId))
        button(d, {mid.x - 76, mid.y + 81, 152, 41}, Action::Add, 0, L"发布线索", Pine, Paper, 14, true,
               Icon::Plus);
}
void Frame::hubList(Draw& d, Box b) {
    const int count = int(rows.size());
    const double row = height < 780 ? 66 : 78;
    int perPage = max(1, int((b.h - 54) / row));
    hubPageBar(d, b, count, perPage);
    if (!count) {
        bool publish = hub == Hub::Posts;
        hubEmpty(d, b,
                 hub == Hub::Reports     ? L"没有待处理的举报"
                 : hub == Hub::Inbox     ? L"暂时没有新消息"
                 : hub == Hub::Favorites ? L"还没有可查看的收藏"
                                         : L"还没有发布线索",
                 publish ? L"登记一条寻物或招领后，就能查看智能匹配。" : L"有新的记录时会显示在这里。");
        return;
    }
    double x = b.x, right = x + b.w, y = b.y;
    for (int offset = hubPage * perPage; offset < min(count, (hubPage + 1) * perPage); ++offset, y += row) {
        int index = rows[offset];
        Box area{x - 8, y, b.w + 16, row - 2};
        if (area.has(mouse)) d.rect(area, Mist, 9);
        double mid = area.center().y;
        if (hub == Hub::Inbox) {
            auto& note = data.notices[index];
            d.disk({x + 13, mid}, 5, note.read ? Border : Orange);
            d.text(note.text, {x + 37, mid - 25, b.w - 87, 26}, 14.5, Deep, !note.read);
            d.text(dateTime(note.at), {x + 37, mid + 3, b.w - 87, 22}, 12.8, Muted);
            d.icon(Icon::Arrow, {right - 14, mid}, Muted, 18);
            hot(area, Action::SeeNotice, note.id);
        } else if (hub == Hub::Accounts) {
            auto& a = data.accounts[index];
            d.disk({x + 22, mid}, 20, a.disabled ? Fog : Mint);
            d.icon(Icon::Account, {x + 22, mid}, a.disabled ? Muted : Pine, 20);
            d.text(a.name, {x + 60, mid - 24, b.w - 324, 26}, 15, Deep, true);
            d.text(a.login, {x + 60, mid + 2, b.w - 324, 22}, 13, Muted);
            d.text(a.admin      ? L"管理员"
                   : a.disabled ? L"已停用"
                                : L"正常",
                   {right - 234, mid - 15, 100, 30}, 14, a.disabled ? Orange : Teal, true, 1);
            if (!a.admin)
                button(d, {right - 105, mid - 17, 105, 34}, Action::Suspend, a.id,
                       a.disabled ? L"恢复账号" : L"停用账号", a.disabled ? Mint : Peach,
                       a.disabled ? Teal : Orange, 13, true);
        } else if (hub == Hub::Reports) {
            auto& t = data.reports[index];
            auto p = lookup(t.post);
            d.text((t.resolved ? L"已处理    " : L"待核对    ") + (p ? p->item : L"线索已移除"),
                   {x + 8, mid - 25, b.w - 281, 25}, 15, Deep, true);
            d.text(dateTime(t.at) + L"   ·   " + t.reason, {x + 8, mid + 3, b.w - 284, 23}, 13.2, Muted);
            if (p)
                button(d, {right - 225, mid - 17, 103, 34}, Action::OpenPost, p->id, L"查看原文", Mist, Body,
                       13, true);
            button(d, {right - 111, mid - 17, 111, 34}, Action::Moderate, t.id,
                   t.resolved ? L"处理记录" : L"处理举报", t.resolved ? Mist : Mint, Pine, 13, true);
        } else {
            const auto& p = records[index];
            bool found = p.kind == 1;
            Box badge{x + 2, mid - 15, 50, 30};
            d.rect(badge, found ? Mint : Peach, 8);
            d.text(found ? L"招领" : L"寻物", badge, 13, found ? Teal : Orange, true, 1);
            d.text(p.item, {x + 68, mid - 26, b.w - 335, 28}, 15.5, Deep, true);
            d.text(dateTime(p.at()) + L"   ·   " + positionText(p), {x + 68, mid + 3, b.w - 337, 23}, 13,
                   Muted);
            d.text(stateName(p.state), {right - 245, mid - 15, 91, 30}, 13.7,
                   p.state == PostState::Open ? Teal : Muted, true, 1);
            hot(area, Action::OpenPost, p.id);
            if (hub == Hub::Posts && p.state == PostState::Open)
                button(d, {right - 125, mid - 18, 125, 36}, Action::Suggest, p.id, L"智能匹配", Mint, Pine,
                       13.6, true, Icon::Search);
            else if (hub == Hub::AllPosts && (p.state == PostState::Open || p.state == PostState::Handoff ||
                                              p.state == PostState::Hidden)) {
                bool hidden = p.state == PostState::Hidden;
                button(d, {right - 114, mid - 17, 114, 34}, Action::Visibility, p.id,
                       hidden ? L"恢复线索" : L"下架线索", hidden ? Mint : Peach, hidden ? Pine : Orange, 13,
                       true);
            } else if (hub == Hub::Favorites)
                button(d, {right - 114, mid - 17, 114, 34}, Action::Favorite, p.id, L"取消收藏", Mist, Body, 13,
                       true);
            else
                d.icon(Icon::Arrow, {right - 14, mid}, Muted, 18);
        }
        if (!area.has(mouse)) d.rect({x, y + row - 1, b.w, .85}, Border);
    }
}
void Frame::hubMatches(Draw& d, Box b) {
    auto source = lookup(sourceId);
    if (!source) {
        hubEmpty(d, b, L"没有进行中的线索", L"发布后，系统会查找与它对应的招领或寻物。");
        return;
    }
    double x = b.x, w = b.w, y = b.y;
    double right = x + w;
    d.rect({x, y, w, 99}, Mint, 12);
    d.disk({x + 40, y + 48}, 22, Pine);
    d.icon(source->kind == 2 ? Icon::Search : Icon::Tag, {x + 40, y + 48}, Paper, 22);
    d.text((source->kind == 2 ? L"寻物    " : L"招领    ") + source->item, {x + 80, y + 17, w - 367, 32}, 17,
           Deep, true);
    d.text(dateTime(source->at()) + L"   ·   " + positionText(*source), {x + 80, y + 52, w - 367, 26}, 13.5,
           Body);
    if (!source->route.empty())
        button(d, {right - 260, y + 30, 117, 38}, Action::ViewRoute, sourceId, L"回顾路线", Paper, Pine, 13,
               true, Icon::Route);
    button(d, {right - 133, y + 30, 115, 38}, Action::Source, 0, L"切换线索", Pine, Paper, 13, true,
           Icon::Down);
    y += 115;
    if (suggestions.empty()) {
        hubEmpty(d, {x, y, w, b.h - 115}, L"暂时没有相符的线索",
                 L"试试补充颜色、品牌或路线。出现高分线索时会收到通知。");
        return;
    }
    d.text(L"可能相关   ·   " + to_wstring(suggestions.size()) + L" 条", {x, y, w - 210, 29}, 15.5, Deep, true);
    d.text(L"满分 100 分，按相关度排列", {right - 225, y, 225, 29}, 13, Muted, false, 2);
    y += 38;
    double line = height < 785 ? 100 : 117;
    int perPage = max(1, int((b.h - 207) / line));
    hubPageBar(d, b, int(suggestions.size()), perPage);
    for (int i = hubPage * perPage; i < min(int(suggestions.size()), (hubPage + 1) * perPage); ++i, y += line) {
        auto& match = suggestions[i];
        auto p = lookup(match.id);
        if (!p) continue;
        Box item{x, y, w, line - 10};
        if (item.has(mouse)) d.rect(item, Mist, 11);
        double mid = item.center().y;
        d.disk({x + 42, mid}, 31, match.score >= 65 ? Mint : BlueIce);
        d.text(to_wstring(match.score), {x + 12, mid - 24, 60, 29}, 22, match.score >= 65 ? Pine : Blue, true,
               1);
        d.text(L"匹配分", {x + 12, mid + 5, 60, 18}, 10.6, Body, false, 1);
        d.text(p->item, {x + 99, mid - 39, w - 269, 26}, 16, Deep, true);
        d.text(dateTime(p->at()) + L"   ·   " + positionText(*p), {x + 99, mid - 12, w - 254, 23}, 13, Muted);
        double tx = x + 99;
        for (const auto& reason : match.reasons) {
            auto tw = d.measure(reason, 12.2, true) + 19;
            if (tx + tw > right - 128) break;
            Box tag{tx, mid + 18, tw, 23};
            bool warning = reason.find(L"不同") != wstring::npos || reason.find(L"需") != wstring::npos;
            d.rect(tag, warning ? Peach : BlueIce, 6);
            d.text(reason, tag, 12.2, warning ? Orange : Blue, true, 1);
            tx += tw + 7;
        }
        hot(item, Action::Follow, p->id);
        button(d, {right - 117, mid - 34, 112, 36}, Action::Follow, p->id, L"核对线索", Pine, Paper, 13.6, true,
               Icon::Arrow);
        button(d, {right - 117, mid + 7, 112, 30}, Action::Score, p->id, L"评分明细", Mist, Pine, 13, true,
               Icon::Bars);
        hot({x + 8, mid - 33, 68, 66}, Action::Score, p->id);
        d.rect({x, y + line - 5, w, 1}, Border);
    }
}
} // namespace trace
