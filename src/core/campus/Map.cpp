#include "Map.h"
#include "domain/Matching.h"
#include <algorithm>
#include <cwctype>
#include <functional>
#include <limits>
#include <queue>
#include <stdexcept>

using namespace std;
namespace trace {
#include "data.inc"

double distance(Point a, Point b) {
    return hypot(a.x - b.x, a.y - b.y);
}

double distanceTo(Point p, Point a, Point b) {
    const Point ab = b - a, ap = p - a;
    const double d = ab.x * ab.x + ab.y * ab.y;
    if (d < 1e-8) return distance(p, a);
    const double t = clamp((ap.x * ab.x + ap.y * ab.y) / d, 0., 1.);
    return distance(p, a + ab * t);
}

static bool inside(const vector<Point>& polygon, Point p) {
    bool found = false;
    for (size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++) {
        Point a = polygon[i], b = polygon[j];
        if ((a.y > p.y) != (b.y > p.y) && p.x < a.x + (b.x - a.x) * (p.y - a.y) / (b.y - a.y)) found = !found;
    }
    return found;
}

bool onCampus(Point p) {
    return inside(mainArea, p) || inside(westArea, p);
}

int placeIndex(const string& key) {
    for (int i = 0; i < int(places.size()); ++i)
        if (places[i].key == key) return i;
    throw invalid_argument("Unknown place: " + key);
}
int zoneIndex(const string& key) {
    for (int i = 0; i < int(zones.size()); ++i)
        if (zones[i].key == key) return i;
    throw invalid_argument("Unknown library zone: " + key);
}

wstring levelName(int level) {
    if (level == -2) return L"楼层不详";
    if (level == -1) return L"B1";
    return level == 0 ? L"全部楼层" : to_wstring(level) + L"F";
}

static wstring normalized(const wstring& input) {
    wstring result;
    for (wchar_t c : input)
        if (!iswspace(c) && c != L'　') result += wchar_t(towlower(c));
    return result;
}

vector<Result> search(const wstring& input) {
    const wstring query = normalized(input);
    vector<Result> exact, partial;
    auto add = [&](Location loc, const wstring& label, const wstring& aliases) {
        auto name = normalized(label);
        if (name == query)
            exact.push_back({loc, label});
        else if (name.find(query) != wstring::npos || normalized(aliases).find(query) != wstring::npos)
            partial.push_back({loc, label});
    };
    for (int i = 0; i < int(places.size()); ++i) {
        const auto& p = places[i];
        if (query == L"南门" && p.key == "library") continue;
        add({i}, p.name, p.aliases);
    }
    int lib = placeIndex("library");
    if (query == L"南门") partial.push_back({{lib}, L"逸夫图书馆 · 南门附近"});
    for (int i = 0; i < int(zones.size()); ++i) {
        auto& z = zones[i];
        add({lib, z.level, i}, z.name, levelName(z.level) + (z.key == "seminar" ? L"研讨室" : L""));
    }
    add({lib, -1}, L"自修室与研讨室", L"B1 B101 地下");
    add({lib, 3}, L"三层研讨室", L"3F");
    add({lib, 5}, L"五层业务区", L"5F 资源建设部 信息技术部");
    exact.insert(exact.end(), partial.begin(), partial.end());
    return exact;
}

Point Camera::screen(Point p, double height) const {
    const double a = yaw * numbers::pi / 180, e = pitch * numbers::pi / 180;
    Point d = p - center;
    return {scale * (d.x * cos(a) - d.y * sin(a)),
            scale * ((d.x * sin(a) + d.y * cos(a)) * sin(e) - (height - z) * cos(e))};
}

Point Camera::ground(Point q) const {
    const double a = yaw * numbers::pi / 180, e = pitch * numbers::pi / 180;
    double x = q.x / scale, y = (q.y / scale - z * cos(e)) / sin(e);
    return center + Point{x * cos(a) + y * sin(a), -x * sin(a) + y * cos(a)};
}

Network::Network() : graph(nodes.size()) {
    for (auto [a, b] : links) {
        double d = distance(nodes[a], nodes[b]);
        graph[a].emplace_back(b, d);
        graph[b].emplace_back(a, d);
    }
}

vector<Point> Network::route(int start, int end) const {
    // 同一地点有多个示意接入点，只在路网上寻找最短的一对，室内路径留白。
    using Entry = pair<double, int>;
    priority_queue<Entry, vector<Entry>, greater<Entry>> queue;
    vector<double> best(nodes.size(), numeric_limits<double>::infinity());
    vector<int> parent(nodes.size(), -1);
    for (int access : places.at(start).access) {
        best[access] = 0;
        queue.emplace(0, access);
    }
    auto& exits = places.at(end).access;
    while (!queue.empty()) {
        auto [dist, u] = queue.top();
        queue.pop();
        if (dist > best[u]) continue;
        if (find(exits.begin(), exits.end(), u) != exits.end()) {
            vector<Point> path;
            for (int it = u; it >= 0; it = parent[it])
                path.push_back(nodes[it]);
            reverse(path.begin(), path.end());
            return path;
        }
        for (auto [v, w] : graph[u]) {
            if (dist + w >= best[v]) continue;
            best[v] = dist + w;
            parent[v] = u;
            queue.emplace(best[v], v);
        }
    }
    return {};
}

Playback playback(const vector<vector<Point>>& legs, double progress) {
    if (legs.empty()) return {};
    double length = 0;
    int gaps = 0;
    auto needPause = [&](size_t i) { return i && distance(legs[i - 1].back(), legs[i].front()) > 1e-6; };
    for (size_t i = 0; i < legs.size(); ++i) {
        const auto& leg = legs[i];
        if (leg.empty()) return {};
        if (needPause(i)) ++gaps;
        for (size_t j = 1; j < leg.size(); ++j)
            length += distance(leg[j - 1], leg[j]);
    }
    // 进度条表示经过顺序。两段路在不同接入点断开时，留出停留段，不插值穿楼。
    const double dwell = max(1., length / 6);
    if (progress <= 0) return {legs.front().front(), -1, true};
    double remaining = progress * (length + gaps * dwell);
    for (size_t i = 0; i < legs.size(); ++i) {
        if (needPause(i)) {
            if (remaining < dwell) return {{}, int(i), false};
            remaining -= dwell;
        }
        const auto& leg = legs[i];
        for (size_t j = 1; j < leg.size(); ++j) {
            double step = distance(leg[j - 1], leg[j]);
            if (step > 0 && remaining < step)
                return {leg[j - 1] + (leg[j] - leg[j - 1]) * (remaining / step), -1, true};
            remaining -= step;
        }
    }
    return {legs.back().back(), -1, true};
}

int readTime(const wstring& time) {
    if (time.size() != 5 || time[2] != L':') return -1;
    for (int i : {0, 1, 3, 4})
        if (time[i] < L'0' || time[i] > L'9') return -1;
    int h = (time[0] - L'0') * 10 + (time[1] - L'0');
    int m = (time[3] - L'0') * 10 + (time[4] - L'0');
    return h < 24 && m < 60 ? h * 60 + m : -1;
}

vector<Record> sampleRecords() {
    vector<Record> records;
    auto put = [&](const string& key, int type, const wstring& item, int time, int level = 0,
                   const string& zone = "") {
        int area = zone.empty() ? -1 : zoneIndex(zone);
        if (area >= 0 && zones[area].level != level) throw logic_error("Inconsistent library record");
        records.push_back({{placeIndex(key), level, area}, type, item, time / 100 * 60 + time % 100});
    };
    put("library", 1, L"白色无线耳机", 1642, 2, "social4");
    put("field_s", 2, L"深蓝色运动水壶", 1618);
    put("t3", 1, L"银灰色校园卡套", 1550);
    put("t1", 1, L"折叠雨伞", 1525);
    put("moon", 2, L"米色帆布袋", 1502);
    put("gym", 1, L"羽毛球拍套", 1441);
    put("library", 2, L"黑色计算器", 1417, 3, "periodical");
    put("t4", 2, L"手绘速写本", 1402);
    put("west", 1, L"门禁卡套", 1323);
    put("olympic_dining", 1, L"不锈钢水杯", 1310);
    put("field_n", 1, L"黑色护腕", 1250);
    put("service", 2, L"绿色保温杯", 1232);
    put("science", 2, L"灰色数码收纳包", 1211);
    put("library", 1, L"白色充电线", 1130, -2);
    put("t3", 1, L"蓝色笔袋", 1112);
    put("library", 1, L"透明文件夹", 1048, 4, "seminar");
    put("library", 2, L"折叠眼镜盒", 930, 1, "lecture");
    put("gate_s", 1, L"黑色钥匙包", 810);
    return records;
}

static bool nearLeg(const vector<Point>& leg, int place, double radius) {
    if (leg.empty()) return false;
    for (int access : places[place].access) {
        if (distance(nodes[access], leg.front()) <= radius) return true;
        for (size_t j = 1; j < leg.size(); ++j)
            if (distanceTo(nodes[access], leg[j - 1], leg[j]) <= radius) return true;
    }
    return false;
}

vector<bool> Network::corridor(const vector<int>& stops, double radius) const {
    // 一个地点通常有多条线索，只需按地点算一次与路线的距离。
    vector<bool> included(places.size(), false);
    for (int stop : stops)
        included.at(stop) = true;
    if (radius <= 0) return included;
    for (size_t i = 1; i < stops.size(); ++i) {
        auto leg = route(stops[i - 1], stops[i]);
        if (leg.empty()) continue;
        for (int p = 0; p < int(places.size()); ++p)
            if (!included[p] && (places[p].center.x < 334) == (leg.front().x < 334))
                included[p] = nearLeg(leg, p, radius);
    }
    return included;
}

vector<int> visibleRecords(const vector<Record>& records, const Filter& f, const vector<int>& stops,
                           const Network& net) {
    vector<bool> along;
    if (f.along) along = net.corridor(stops, f.radius);
    const ItemQuery keyword(f.item);
    vector<int> result;
    for (int i = 0; i < int(records.size()); ++i) {
        auto& rec = records[i];
        if (!rec.isPublic() || rec.day < f.fromDay || rec.day > f.toDay) continue;
        if (!f.category.empty() && f.category != rec.category) continue;
        if (f.kind && f.kind != rec.kind) continue;
        if (f.place >= 0 && f.place != rec.place) continue;
        if (f.level && f.level != rec.level) continue;
        if (f.zone >= 0 && f.zone != rec.zone) continue;
        if (rec.minutes < f.after || rec.minutes > f.before) continue;
        if (!keyword.matches(rec)) continue;
        if (f.along && !along.at(rec.place)) continue;
        result.push_back(i);
    }
    stable_sort(result.begin(), result.end(), [&](int a, int b) { return records[a].at() > records[b].at(); });
    return result;
}

wstring positionText(Location loc) {
    wstring s = loc.place >= 0 ? places[loc.place].name : L"全校区";
    if (loc.level) s += L" · " + levelName(loc.level);
    if (loc.zone >= 0) s += L" · " + zones[loc.zone].name;
    return s;
}

wstring clockText(int minutes) {
    return (minutes < 600 ? L"0" : L"") + to_wstring(minutes / 60) + L":" + (minutes % 60 < 10 ? L"0" : L"") +
           to_wstring(minutes % 60);
}
} // namespace trace
