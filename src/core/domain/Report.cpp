#include "Report.h"
#include <map>
#include <algorithm>

using namespace std;
namespace trace {
Statistics statistics(const vector<Record>& records) {
    Statistics stats;
    map<wstring, int> groups, location;
    for (const auto& p : records) {
        if (p.authorDisabled || p.state == PostState::Withdrawn || p.state == PostState::Hidden) continue;
        ++(p.kind == 1 ? stats.found : stats.lost);
        stats.open += p.state == PostState::Open;
        stats.handoff += p.state == PostState::Handoff;
        stats.returned += p.state == PostState::Returned;
        ++groups[p.category];
        ++location[places.at(p.place).name];
    }
    auto rank = [](const auto& items, auto& result) {
        result.assign(items.begin(), items.end());
        stable_sort(result.begin(), result.end(), [](auto& a, auto& b) { return a.second > b.second; });
    };
    rank(groups, stats.categories);
    rank(location, stats.locations);
    return stats;
}

static string cell(const wstring& source) {
    wstring text = L"\"";
    // 电子表格会将部分前缀识别成公式。所有来自用户的字段都作为纯文本写入。
    auto s = trim(source);
    if (!s.empty() && wstring_view(L"=+-@＝＋－＠").find(s[0]) != wstring_view::npos) text += L'\'';
    for (auto c : s) {
        if (c == L'"') text += L'"';
        text += c;
    }
    return utf8(text + L"\"");
}

string exportCsv(const vector<Record>& records) {
    string output = "\xEF\xBB\xBF"
                    "编号,类型,物品,分类,颜色,品牌,时间,地点,状态\r\n";
    for (const auto& p : records) {
        output += to_string(p.id) + "," + (p.kind == 1 ? "招领" : "寻物") + ",";
        for (const auto& s : {p.item, p.category, p.color, p.brand, dateTime(p.at()), positionText(p)})
            output += cell(s) + ",";
        output += cell(stateName(p.state)) + "\r\n";
    }
    return output;
}
} // namespace trace
