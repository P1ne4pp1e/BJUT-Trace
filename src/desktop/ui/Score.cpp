#include "Frame.h"
#include "Sheet.h"

using namespace std;
namespace trace {
namespace {
wstring readable(const wstring& value) {
    return value.empty() ? L"未填写" : value;
}
wstring where(const Record& r) {
    if (r.zone >= 0) return L"图书馆 " + levelName(r.level) + L" " + zones[r.zone].name;
    return positionText(r);
}
} // namespace

void Frame::showScore(int id) {
    auto it = ranges::find(suggestions, id, &Match::id);
    auto mine = lookup(sourceId), other = lookup(id);
    require(it != suggestions.end() && mine && other, L"线索有变化，请重新查看匹配");
    Sheet box(this, L"评分明细", 720, 566, L"根据两条线索的公开信息和你自己的路线计算。分值仅供核对。");
    constexpr array<const wchar_t*, 6> items{L"分类", L"物品", L"颜色", L"品牌", L"地点", L"时间"};
    auto fields = [](const Record& p) {
        return array<wstring, 6>{p.category,        p.item,   readable(p.color),
                                 readable(p.brand), where(p), dateTime(p.at()).substr(5)};
    };
    auto a = fields(*mine), b = fields(*other);
    auto total = to_wstring(it->score) + L" 分";
    auto location = it->points[4];
    wstring note = location == 21                                  ? L"经过路线中的一站"
                   : location == 16 && mine->place != other->place ? L"在路线附近"
                                                                   : L"";
    box.custom = [&](Draw& d) {
        d.rect({573, 24, 117, 46}, Mint, 12);
        d.text(total, {573, 24, 117, 46}, 21, Pine, true, 1);
        d.rect({27, 97, 666, 38}, Mist, 8);
        d.text(L"依据", {40, 97, 64, 38}, 13, Muted, true);
        d.text(L"我的线索    #" + to_wstring(mine->id), {111, 97, 179, 38}, 13, Body, true);
        d.text(L"候选线索    #" + to_wstring(other->id), {312, 97, 179, 38}, 13, Body, true);
        d.text(L"得分 / 满分", {511, 97, 166, 38}, 13, Muted, true, 2);
        for (size_t i = 0; i < items.size(); ++i) {
            double y = 137. + i * 49.;
            int value = it->points[i];
            auto ink = value > 0 ? Teal : value == 0 ? Muted : Orange;
            d.text(items[i], {40, y, 60, 47}, 14, Deep, true);
            d.text(a[i], {111, y, 184, 47}, 13.5, Body);
            d.text(b[i], {312, y, 184, 47}, 13.5, Body);
            d.rect({514, y + 21, 72, 6}, Mist, 3);
            if (value) d.rect({514, y + 21, 72. * abs(value) / matchWeights[i], 6}, ink, 3);
            d.text(to_wstring(value) + L" / " + to_wstring(matchWeights[i]), {593, y, 84, 47}, 14, ink, true,
                   2);
            d.rect({30, y + 48, 660, 1}, Border);
        }
        wstring detail = note.empty() ? L"" : L"位置加分 · " + note + L"。";
        d.text(detail + L"缺少信息不加分，颜色或品牌不同会扣分。", {30, 447, 660, 26}, 13, Muted);
    };
    box.button(IDOK, {574, 501, 116, 39}, L"返回匹配", Pine, Paper);
    form(box);
}
} // namespace trace
