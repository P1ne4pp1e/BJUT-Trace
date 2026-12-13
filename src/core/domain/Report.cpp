#include "Report.h"
#include <map>
#include <algorithm>

using namespace std;
namespace trace {
// 表格与图表使用相同的有效线索范围，包括管理员查看的记录。
static bool counted(const Record& post) {
    return !post.authorDisabled && post.state != PostState::Withdrawn && post.state != PostState::Hidden;
}
Statistics statistics(const vector<Record>& records) {
    Statistics stats;
    map<wstring, int> groups, location;
    for (const auto& p : records) {
        if (!counted(p)) continue;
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
        if (!counted(p)) continue;
        output += to_string(p.id) + "," + (p.kind == 1 ? "招领" : "寻物") + ",";
        for (const auto& s : {p.item, p.category, p.color, p.brand, dateTime(p.at()), positionText(p)})
            output += cell(s) + ",";
        output += cell(stateName(p.state)) + "\r\n";
    }
    return output;
}

string exportStatistics(const Statistics& stats) {
    string output = "\xEF\xBB\xBF"
                    "维度,项目,线索数\r\n";
    output += "类型,寻物," + to_string(stats.lost) + "\r\n";
    output += "类型,招领," + to_string(stats.found) + "\r\n";
    output += "状态,进行中," + to_string(stats.open) + "\r\n";
    output += "状态,待交接," + to_string(stats.handoff) + "\r\n";
    output += "状态,已找回," + to_string(stats.returned) + "\r\n";
    for (const auto& [name, n] : stats.categories)
        output += "分类," + cell(name) + "," + to_string(n) + "\r\n";
    for (const auto& [name, n] : stats.locations)
        output += "地点," + cell(name) + "," + to_string(n) + "\r\n";
    return output;
}
} // namespace trace
