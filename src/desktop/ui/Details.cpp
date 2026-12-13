#include "Frame.h"
#include "Sheet.h"

using namespace std;
namespace trace {
void Frame::detailPanel(Draw& d, double y) {
    const auto& r = records.at(detail);
    double x = mapW() + 22, w = panel - 44;
    bool found = r.kind == 1, mine = data.me.id == r.owner, active = r.state == PostState::Open;
    bool favorite = ranges::find(data.favorites, r.id) != data.favorites.end();
    bool compact = height < 800;
    button(d, {x - 6, y - 4, 110, 30}, Action::DetailBack, 0,
           previousHub == Hub::Campus ? L"返回列表" : L"返回我的", 0, Teal, 14, true, Icon::Back);
    if (!mine && active)
        button(d, {x + w - 86, y - 4, 86, 31}, Action::Favorite, r.id, favorite ? L"已收藏" : L"收藏",
               favorite ? Peach : Mist, favorite ? Orange : Body, 13, true, Icon::Star);
    y += compact ? 36 : 47;
    Box tag{x, y, 51, 27};
    d.rect(tag, found ? Mint : Peach, 7);
    d.text(found ? L"招领" : L"寻物", tag, 13, found ? Teal : Orange, true, 1);
    d.text(stateName(r.state) + L"   ·   #" + to_wstring(r.id), {x + 61, y, w - 61, 27}, 13, Muted);
    y += 34;
    d.text(r.item, {x, y, w, 35}, 21, Deep, true);
    hot({x, y, w, 35}, Action::Info);
    y += compact ? 39 : 48;
    if (r.hasPhoto && previewId == r.id) {
        auto h = clamp((height - 533.) * .68, 92., 218.);
        Box photo{x, y, w, h};
        d.rect(photo, Mist, 10);
        drawPhoto(d, photo, preview);
        hot(photo, Action::Photo, r.id);
        y += h + (compact ? 9 : 18);
    }
    auto line = [&](Icon icon, const wstring& text, bool browse = false) {
        d.icon(icon, {x + 10, y + 13}, Muted, 17);
        d.text(text, {x + 30, y, w - (browse ? 52 : 30), 26}, 13.5, browse ? Teal : Body, browse);
        if (browse) {
            d.icon(Icon::Arrow, {x + w - 8, y + 13}, Teal, 14);
            hot({x, y, w, 26}, Action::Result, -1);
        }
        y += compact ? 27 : 33;
    };
    line(Icon::Clock, dateTime(r.at()) + (found ? L"  拾取" : L"  遗失"));
    line(Icon::Pin, positionText(r), !indoor && r.level != 0);
    line(Icon::Tag,
         r.category + (r.color.empty() ? L"" : L" · " + r.color) + (r.brand.empty() ? L"" : L" · " + r.brand));
    line(Icon::Account, r.author + (mine ? L"   ·   我的发布" : L""));
    double bottom = height - 118;
    if (bottom - y > 128) {
        y += 10;
        d.rect({x, y, w, 1}, Border);
        y += 16;
        d.text(r.description.empty() ? L"未填写公开描述" : r.description, {x, y, w, 25}, 13.5, Body);
        y += 28;
        if (!r.question.empty()) {
            d.text(L"核验  ·  " + r.question, {x, y, w, 23}, 13, Muted);
            y += 27;
        }
    }
    y = min(y + 4, bottom - 38);
    button(d, {x, y, w, 32}, Action::Info, 0, L"查看完整信息", Mist, Body, 13, true, Icon::Eye);
    if (mine && !r.route.empty() && bottom - y > 82)
        button(d, {x, y + 41, w, 32}, Action::ViewRoute, r.id, L"回顾我的路线", BlueIce, Blue, 13, true,
               Icon::Route);
    if (mine && active) {
        button(d, {x, bottom, w, 41}, Action::Suggest, r.id, L"查看智能匹配", Pine, Paper, 14, true,
               Icon::Search);
        auto third = (w - 12) / 3;
        button(d, {x, bottom + 52, third, 36}, Action::Edit, 0, L"编辑", Mist, Pine, 13, true);
        button(d, {x + third + 6, bottom + 52, third, 36}, Action::PostStatus, int(PostAction::Finish),
               L"已找回", Mint, Pine, 13, true);
        button(d, {x + third * 2 + 12, bottom + 52, third, 36}, Action::PostStatus, int(PostAction::Withdraw),
               L"撤下", Peach, Orange, 13, true);
    } else if (active) {
        auto related = ranges::find_if(data.claims, [&](auto& c) {
            return c.target == r.id && c.applicant == data.me.id && c.state == ClaimState::Pending;
        });
        if (related != data.claims.end())
            button(d, {x, bottom, w, 41}, Action::OpenClaim, related->id, L"查看我的申请", Pine, Paper, 14,
                   true, Icon::Message);
        else
            button(d, {x, bottom, w, 41}, Action::Apply, r.id, found ? L"申请认领" : L"我捡到了", Pine, Paper,
                   14, true, Icon::Check);
        button(d, {x, bottom + 52, w, 34}, Action::Report, r.id, L"举报这条线索", 0, Muted, 13);
    } else if (mine && r.state == PostState::Withdrawn)
        button(d, {x, bottom, w, 41}, Action::PostStatus, int(PostAction::Reopen), L"重新发布", Pine, Paper, 14,
               true);
    else if (r.state == PostState::Handoff)
        button(d, {x, bottom, w, 41}, Action::Hub, int(Hub::Claims), L"查看交接", Pine, Paper, 14, true);
    else
        d.text(L"该线索已结束或暂停公开", {x, bottom, w, 38}, 14, Muted, false, 1);
}
} // namespace trace
