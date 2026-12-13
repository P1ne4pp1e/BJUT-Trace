#include "Matching.h"
#include <algorithm>
#include <cwctype>
#include <string_view>

using namespace std;
namespace trace {
namespace {
wstring fold(wstring_view s) {
    wstring result;
    for (auto c : s) {
        if (c >= L'！' && c <= L'～') c -= 0xfee0;
        if (iswspace(c) || c == L'　' || c == L'-' || c == L'·') continue;
        result += c >= L'A' && c <= L'Z' ? wchar_t(c + 32) : c;
    }
    return result;
}

using Terms = vector<vector<wstring_view>>;
const Terms objectNames{{L"卡套", L"证件套", L"卡包"},
                        {L"耳机盒", L"充电仓", L"耳机仓", L"充电盒"},
                        {L"校园卡", L"一卡通", L"饭卡", L"学生卡"},
                        {L"学生证"},
                        {L"身份证"},
                        {L"银行卡", L"储蓄卡"},
                        {L"耳机", L"airpods", L"耳麦", L"earbuds", L"freebuds", L"蓝牙耳塞"},
                        {L"笔记本电脑", L"手提电脑", L"macbook", L"电脑"},
                        {L"平板", L"ipad"},
                        {L"水杯", L"水瓶", L"保温杯", L"水壶", L"随行杯", L"保温壶", L"杯子"},
                        {L"雨伞", L"遮阳伞", L"折叠伞", L"晴雨伞", L"长柄伞", L"太阳伞"},
                        {L"充电宝", L"移动电源"},
                        {L"充电线", L"数据线"},
                        {L"充电头", L"充电器", L"电源适配器"},
                        {L"计算器", L"科学计算器"},
                        {L"钥匙", L"钥匙串", L"门钥匙"},
                        {L"钱包", L"钱夹"},
                        {L"手机壳", L"保护壳"},
                        {L"手机", L"iphone"},
                        {L"笔袋", L"文具盒", L"铅笔盒"},
                        {L"眼镜盒", L"眼镜包"},
                        {L"眼镜", L"墨镜"},
                        {L"双肩包", L"书包", L"背包"},
                        {L"u盘", L"优盘", L"闪存盘"},
                        {L"手表", L"腕表"},
                        {L"手环"},
                        {L"羽毛球拍", L"羽球拍"},
                        {L"门禁卡", L"门卡"},
                        {L"公交卡", L"交通卡"},
                        {L"笔记本", L"记事本", L"手账本"},
                        {L"围巾"},
                        {L"帽子", L"棒球帽"}};
const Terms brands{{L"苹果", L"apple"}, {L"华为", L"huawei"},  {L"小米", L"xiaomi"}, {L"索尼", L"sony"},
                   {L"佳能", L"canon"}, {L"三星", L"samsung"}, {L"联想", L"lenovo"}, {L"荣耀", L"honor"},
                   {L"耐克", L"nike"},  {L"阿迪", L"adidas"}};
int tag(const wstring& text, const Terms& terms) {
    for (int i = 0; i < int(terms.size()); ++i)
        for (auto phrase : terms[i])
            if (text.find(phrase) != wstring::npos) return i;
    return -1;
}
wstring colorWord(wstring_view text) {
    if (text.find(L"透明") != wstring::npos) return L"透明";
    auto colors = wstring_view(L"黑白红蓝绿紫黄橙粉棕灰银金米咖");
    for (size_t i = 0; i < text.size(); ++i) {
        auto c = text[i];
        if (colors.find(c) == wstring_view::npos) continue;
        auto phrase = text.substr(i, 2);
        // 避免把“蓝牙”“小米”“金属”等常见物品描述当成颜色。
        if (phrase == L"蓝牙" || phrase == L"金属" || phrase == L"银行" || phrase == L"米家" ||
            (c == L'米' && i && text[i - 1] == L'小'))
            continue;
        return wstring(1, c);
    }
    return {};
}
wstring colorOf(const Record& p) {
    auto key = colorWord(p.color.empty() ? p.item : p.color);
    return key.empty() ? fold(p.color) : key;
}
bool related(const wstring& a, const wstring& b) {
    return !a.empty() && !b.empty() && (a.find(b) != wstring::npos || b.find(a) != wstring::npos);
}
struct Traits {
    wstring item, color, brand;
    int objectTag, brandTag;
    explicit Traits(const Record& p)
        : item(fold(p.item)), color(colorOf(p)), brand(fold(p.brand)), objectTag(tag(item, objectNames)),
          brandTag(tag(brand, brands)) {}
};

int titlePoints(const Traits& a, const Traits& b) {
    if (a.objectTag >= 0 && b.objectTag >= 0) return a.objectTag == b.objectTag ? 25 : -1;
    if (related(a.item, b.item)) return 25;
    // 未收录的新物品名用相邻字对比对，避免只因“黑色”两个字就判为同类。
    for (size_t i = 1; i < a.item.size(); ++i) {
        if (a.item[i] == L'色' || a.item[i - 1] == L'色') continue;
        if (b.item.find(a.item.data() + i - 1, 0, 2) != wstring::npos) return 14;
    }
    return 0;
}
int locationPoints(const Record& a, const Record& b, const Network& net, vector<double>& costs,
                   const vector<bool>& corridor, wstring& reason) {
    if (a.place == b.place) {
        if (a.zone >= 0 && a.zone == b.zone) {
            reason = L"同一分区";
            return 23;
        }
        if (a.level != -2 && b.level != -2 && a.level && b.level) {
            if (a.level != b.level) {
                reason = L"同楼不同层";
                return 6;
            }
            reason = L"同一楼层";
            return 20;
        }
        reason = L"同一地点";
        return a.level == -2 || b.level == -2 ? 16 : 23;
    }
    if (find(a.route.begin(), a.route.end(), b.place) != a.route.end()) {
        reason = L"经过此处";
        return 21;
    }
    if (!corridor.empty() && corridor[b.place]) {
        reason = L"在回忆路线附近";
        return 16;
    }
    auto& distanceSum = costs.at(b.place);
    if (distanceSum < 0) {
        auto path = net.route(a.place, b.place);
        distanceSum = path.empty() ? 1e9 : 0;
        for (size_t i = 1; i < path.size(); ++i)
            distanceSum += distance(path[i - 1], path[i]);
    }
    if (distanceSum <= 215) {
        reason = L"相邻地点";
        return distanceSum <= 100 ? 13 : 7;
    }
    return 0;
}
} // namespace

ItemQuery::ItemQuery(const wstring& text) : needle(fold(text)) {
    // 带数字的型号按原文检索，防止同品牌的其他代次也出现在结果中。
    if (needle.empty() || needle.find_first_of(L"0123456789") != wstring::npos) return;
    object = tag(needle, objectNames);
    brand = tag(needle, brands);
    color = colorWord(needle);
}
bool ItemQuery::matches(const Record& p) const {
    if (needle.empty()) return true;
    auto item = fold(p.item);
    if (item.find(needle) != wstring::npos) return true;
    // 同义词不能吞掉其他明确条件。例如“华为白色耳机”需要同时满足三个条件。
    if ((object >= 0 || brand >= 0) && (object < 0 || object == tag(item, objectNames)) &&
        (brand < 0 || brand == tag(p.brand.empty() ? item : fold(p.brand), brands)) &&
        (color.empty() || color == colorOf(p)))
        return true;
    for (const auto* field : {&p.category, &p.brand, &p.color, &p.description})
        if (fold(*field).find(needle) != wstring::npos) return true;
    return false;
}
bool textMatches(const Record& p, const wstring& query) {
    return ItemQuery(query).matches(p);
}

vector<Match> rankMatches(const Record& source, const vector<Record>& records, const Network& net,
                          size_t limit) {
    vector<Match> result;
    if (!source.isPublic() || !limit || source.place < 0) return result;
    Traits from(source);
    vector<double> costs(places.size(), -1);
    vector<bool> corridor;
    if (!source.route.empty()) corridor = net.corridor(source.route, 65);
    for (auto& p : records) {
        if (!p.isPublic() || p.kind == source.kind || (source.owner && p.owner == source.owner)) continue;
        const int gap = source.kind == 2 ? p.at() - source.at() : source.at() - p.at();
        if (gap < -30 || gap > 30 * 1440) continue;
        Traits to(p);
        int title = titlePoints(from, to);
        if (title < 0) continue;
        bool category = p.category == source.category;
        if (!category && (title < 25 || (p.category != L"其他" && source.category != L"其他"))) continue;
        Match m{p.id, 0, {}};
        auto evidence = [&](int field, int points, const wstring& label) {
            m.points[field] = points;
            m.score += points;
            if (!label.empty()) m.reasons.push_back(label);
        };
        // 权重总和为 100。未填写的属性不加分；数值只用于排序，不是概率。
        if (category) evidence(0, matchWeights[0], title ? L"" : L"分类相同");
        if (title) evidence(1, title, title == 25 ? L"物品相符" : L"名称相近");
        if (!from.color.empty() && !to.color.empty()) {
            if (from.color == to.color)
                evidence(2, matchWeights[2], L"颜色相符");
            else
                evidence(2, -9, L"颜色不同");
        }
        if (!from.brand.empty() && !to.brand.empty()) {
            if (related(from.brand, to.brand) || (from.brandTag >= 0 && from.brandTag == to.brandTag))
                evidence(3, matchWeights[3], L"品牌相符");
            else
                evidence(3, -10, L"品牌不同");
        }
        wstring place;
        const int location = locationPoints(source, p, net, costs, corridor, place);
        evidence(4, location, place);
        if (gap < 0)
            evidence(5, 3, L"需核对时间");
        else if (gap <= 120)
            evidence(5, matchWeights[5], L"相差两小时内");
        else if (gap <= 1440)
            evidence(5, 12, L"相差一天内");
        else
            evidence(5, gap <= 4320 ? 8 : gap <= 10080 ? 5 : 2, L"");
        if (m.score >= 45) result.push_back(std::move(m));
    }
    size_t count = min(limit, result.size());
    partial_sort(result.begin(), result.begin() + count, result.end(), [](const Match& a, const Match& b) {
        return a.score == b.score ? a.id > b.id : a.score > b.score;
    });
    result.resize(count);
    return result;
}
} // namespace trace
