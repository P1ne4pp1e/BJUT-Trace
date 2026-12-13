#include "Frame.h"
#include <numeric>

using namespace std;
namespace trace {
void Frame::labels(Draw& d) {
    struct Anchor {
        int index, priority, count, mixed;
        Point point;
    };
    vector<Anchor> order;
    double reference = min(mapW() / 1860., mapH() / 1060.);
    double ratio = camera.scale / reference;
    int priority = ratio < 1.34 ? 1 : ratio < 1.8 ? 2 : ratio < 2.4 ? 3 : 4;
    int focus = detail >= 0 ? records[detail].place : selected.place;
    for (int i = 0; i < int(places.size()); ++i) {
        const Place& p = places[i];
        if (mode == Mode::Route && find(stops.begin(), stops.end(), i) != stops.end()) continue;
        if (!totals[i] && i != focus && (!showLabels || p.rank > priority || mode == Mode::Heat)) continue;
        Point pos = project(p.center, p.height);
        if (pos.x < -1 || pos.x > mapW() || pos.y < top + 3 || pos.y > height) continue;
        // 从已有帧读出前景编号，避免把被挡住的广场标签画到屋顶上。
        if (!flat && i != focus && !totals[i]) {
            int visible = scene.hoverId(int(pos.x * unit / pixelStep), int((pos.y - top) * unit / pixelStep));
            if (visible && visible != i + 1) continue;
        }
        int rank = i == focus ? -100 : totals[i] ? p.rank - 18 - totals[i] : p.rank;
        order.push_back({i, rank, totals[i], signs[i], pos});
    }
    stable_sort(order.begin(), order.end(), [](auto& a, auto& b) { return a.priority < b.priority; });
    vector<Box> occupied{{14, top + 13, 325, 61},
                         {mapW() - 127, top + 12, 112, 51},
                         {mapW() - 68, height - 265, 65, 255},
                         {12, height - 69, 278, 63}};
    if (mode == Mode::Route) occupied.push_back({mapW() * .5 - 216, height - 78, 432, 70});
    if (mode == Mode::Route) {
        for (int stop : stops) {
            auto& p = places[stop];
            auto q = project(p.center, p.height);
            occupied.push_back({q.x - 19, q.y - 22, 38, 44});
        }
    }
    for (auto& a : order) {
        auto& p = places[a.index];
        bool active = a.index == focus;
        bool counted = a.count > 0;
        bool name = showLabels && (p.rank <= priority || active || (counted && ratio > 1.3));
        if (mode == Mode::Heat) name = showLabels && (ratio > 1.25 || a.count >= 2);
        if (mode == Mode::Route && ratio < 1.3 && p.rank > 0) name = false;
        if (active) name = true;
        if (!name && !counted) continue;
        Ink hue = a.mixed == 1 ? Teal : a.mixed == 2 ? Orange : Pine;
        if (mode == Mode::Heat) hue = a.count >= 3 ? 0xFFB94830 : a.count == 2 ? 0xFFCF631E : 0xFFC6821F;
        double font = active ? 14. : 12.6;
        double size = counted ? (mode == Mode::Heat ? min(40., 21. + a.count * 4) : 25.) : 0;
        auto& pin = pinCache.at(a.index);
        auto& measured = active ? pin.activeWidth : pin.normalWidth;
        if (name && !measured) measured = d.measure(p.name, font, true);
        double w = name ? measured + 19 + size : size;
        double h = max(size, active ? 32. : 26.);
        Box cell{};
        bool canPlace = false;
        bool minimal = false;
        for (int pass = 0; pass < 2 && !canPlace; ++pass) {
            if (pass) {
                if (!name || active || !counted) break;
                name = false;
                minimal = true;
                w = size;
                h = size;
            }
            for (auto shift : array<Point, 5>{{{0, -19}, {0, 9}, {w * .39, -28}, {-w * .39, -28}, {0, 35}}}) {
                cell = {a.point.x + shift.x - w * .5, a.point.y + shift.y - h * .5, w, h};
                if (cell.x < 5 || cell.x + w > mapW() - 6 || cell.y < top + 4 || cell.y + h > height - 5)
                    continue;
                if (none_of(occupied.begin(), occupied.end(), [&](Box b) { return b.overlaps(cell.pad(3)); })) {
                    canPlace = true;
                    break;
                }
            }
        }
        if (!canPlace) {
            if (counted && a.point.y > top + 80 && a.point.y < height - 75) {
                d.disk(a.point, 5, hue, Paper, 1.8);
                hot({a.point.x - 6, a.point.y - 6, 12, 12}, Action::Place, a.index);
            }
            continue;
        }
        occupied.push_back(cell);
        if (distance(a.point, cell.center()) > h * .6) {
            d.path({a.point, cell.center()}, Paper, 3.4);
            d.path({a.point, cell.center()}, active ? Pine : 0xAA527577, 1.2);
            d.disk(a.point, 2.8, counted ? hue : Pine, Paper, 1);
        }
        int state = (name ? 1 : 0) | (active ? 2 : 0) | (minimal ? 4 : 0);
        drawTile(d, pin.tile, state, cell.pad(4), [&](Draw& canvas) {
            if (name) {
                Ink bg = active ? Pine : 0xF8FFFFFF;
                canvas.rect({cell.x, cell.y + 1.4, w, h + .9}, 0x2827484D, 9);
                canvas.rect(cell, bg, 9, active ? Paper : 0x6CC8D5D2, 1);
                canvas.text(p.name, {cell.x + size, cell.y - .6, w - size, h}, font, active ? Paper : Deep,
                            true, 1);
            }
            if (counted) {
                Point dot{cell.x + size * .5 + (name ? 2.4 : 0), cell.center().y};
                if (a.mixed == 3 && mode != Mode::Heat) hue = 0xFF384963;
                double r = size * .5 - (name ? 2.1 : .2);
                if (a.mixed != 2 || mode == Mode::Heat)
                    canvas.disk(dot, r, hue, Paper, name ? 1.2 : 2);
                else
                    canvas.rect({dot.x - r, dot.y - r, r * 2, r * 2}, hue, 6, Paper, 2);
                canvas.text(to_wstring(a.count), {dot.x - r - 1, dot.y - r - .55, 2 * r + 2, 2 * r},
                            minimal ? 12 : 12.6, Paper, true, 1);
            }
        });
        hot(cell.pad(1), Action::Place, a.index);
    }
    if (!dragging && !snapshot && hover && hover <= int(places.size()) && hitAt(mouse).action == Action::None &&
        inView(mouse)) {
        auto title = places[hover - 1].name;
        if (totals[hover - 1]) title += L" · " + to_wstring(totals[hover - 1]) + L" 条";
        double w = d.measure(title, 13, true) + 24;
        Box b{clamp(mouse.x + 14, 8., mapW() - w - 10), clamp(mouse.y + 15, top + 8., height - 46), w, 32};
        d.rect(b, 0xF014353B, 8);
        d.text(title, b, 13, Paper, true, 1);
    }
}

void Frame::indoorLabels(Draw& d) {
    if (selected.level < 1 || selected.level > 4) {
        for (int f = 1; f <= 4; ++f) {
            int n = floorTotals[f];
            Point anchorPt = project({50, 85}, (f - 1) * 67.);
            double x = max(58., center().x - camera.scale * 94 - 129);
            if (anchorPt.y < top + 90 || anchorPt.y > height - 75) continue;
            Box b{x, anchorPt.y - 19, 112, 38};
            d.path({{x + 110, anchorPt.y}, {max(x + 110, anchorPt.x - camera.scale * 54), anchorPt.y}},
                   0x9B7B9D9D, 1.4, true);
            d.shadow(b, 10);
            d.rect(b, b.has(mouse) ? Mint : Paper, 10);
            d.text(levelName(f), {x + 11, b.y - .4, 35, b.h}, 16.8, Pine, true);
            d.text(to_wstring(n) + L" 条", {x + 46, b.y, 41, b.h}, 13, Body, true);
            d.icon(Icon::Arrow, {x + 95, anchorPt.y}, Teal, 15);
            hot(b, Action::Floor, f);
        }
        return;
    }
    vector<int> items;
    for (int i = 0; i < int(zones.size()); ++i)
        if (zones[i].level == selected.level) items.push_back(i);
    stable_sort(items.begin(), items.end(), [&](int a, int b) {
        return project(zones[a].anchor, 2.2).y < project(zones[b].anchor, 2.2).y;
    });
    double edge[2]{top + 83, top + 83};
    for (int i : items) {
        auto& z = zones[i];
        auto p = project(z.anchor, 2.2);
        bool active = selected.zone == i;
        int count = zoneTotals[i];
        if (p.x < 0 || p.x > mapW() || p.y < top + 8 || p.y > height - 12) continue;
        bool right = p.x > center().x;
        double w = d.measure(z.name, 13.2, true) + 24 + (count ? 23 : 0);
        double x = right ? min(mapW() - w - 74, center().x + camera.scale * 55 + 36)
                         : max(20., center().x - camera.scale * 55 - w - 36);
        double y = clamp(max(p.y - 16, edge[right]), top + 78, height - 85);
        edge[right] = y + 39;
        Box b{x, y, w, 32};
        Ink accent = active ? Pine : Teal;
        if (showLabels || active || count) {
            double startX = right ? x : x + w;
            d.path({p, {startX + (right ? -17 : 17), y + 16}, {startX, y + 16}}, Paper, 3.4);
            d.path({p, {startX + (right ? -17 : 17), y + 16}, {startX, y + 16}}, 0xD348797B, 1.35);
            d.rect(b, active ? Pine : b.has(mouse) ? Mint : Paper, 9, active ? Paper : Border);
            d.text(z.name, {x + 4, y, w - (count ? 29 : 8), 32}, 13.2, active ? Paper : Deep, true, 1);
            if (count) {
                d.disk({x + w - 16, y + 16}, 10, active ? Paper : Teal);
                d.text(to_wstring(count), {x + w - 26, y + 5.5, 20, 20}, 12, active ? Pine : Paper, true, 1);
            }
            hot(b, Action::Zone, i);
        }
        d.disk(p, active ? 8 : 4.5, accent, Paper, 2);
        hot({p.x - 9, p.y - 9, 18, 18}, Action::Zone, i);
    }
}

void Frame::drawPath(Draw& d) {
    const auto progress = playback(legs, play);
    double flatten = sin(camera.pitch * numbers::pi / 180.);
    for (const auto& leg : legs) {
        if (leg.empty()) continue;
        vector<Point> pixels;
        for (auto p : leg)
            pixels.push_back(project(p, 1.));
        if (radius > 0) {
            // 先在地面坐标系中画出同一筛选半径，再压缩到当前俯角。
            auto saved = d.g.Save();
            d.g.ScaleTransform(1.f, float(flatten));
            auto band = pixels;
            for (auto& pt : band)
                pt.y /= flatten;
            double widthOnMap = camera.scale * routeRadius();
            if (band.size() == 1)
                d.disk(band.front(), widthOnMap, 0x29335FE6);
            else
                d.path(band, 0x29335FE6, widthOnMap * 2);
            d.g.Restore(saved);
        }
        d.path(pixels, Paper, 6.8);
        d.path(pixels, Blue, 3.8, true);
        for (auto pt : {pixels.front(), pixels.back()})
            d.disk(pt, 3.4, Blue, Paper, 1.5);
    }
    for (int i = 0; i < int(stops.size()); ++i) {
        const auto& place = places[stops[i]];
        Point pt = project(place.center, place.height);
        if (progress.stop == i) {
            d.disk(pt, 25, 0x40375ECA, Paper, 2.);
            d.disk(pt, 22, 0x30375ECA, Blue, 1.6);
        }
        d.disk(pt, 15.4, Blue, Paper, 2.5);
        d.text(to_wstring(i + 1), {pt.x - 14, pt.y - 15.4, 28, 30}, 14, Paper, true, 1);
        hot({pt.x - 15, pt.y - 15, 30, 30}, Action::Locate, stops[i]);
    }
    if (progress.moving) {
        auto cursor = project(progress.point, 1.);
        d.disk(cursor, 12, 0x605C82F6);
        d.disk(cursor, 6.5, 0xFF2354DC, Paper, 2.7);
    }
}

void Frame::legend(Draw& d) {
    double y = height - 39;
    if (mode == Mode::Route && stops.size() > 1) {
        double w = min(408., mapW() - 180);
        double left = mapW() * .5 - w * .5;
        Box bar{left, height - 75, w, 56};
        d.shadow(bar, 14);
        d.rect(bar, Paper, 14);
        button(d, {left + 9, bar.y + 9, 38, 38}, Action::Play, 0, L"", Blue, Paper, 15, true,
               playing ? Icon::Pause : Icon::Play);
        int stop = playback(legs, play).stop;
        wstring label = L"推测路段 · 仅回顾顺序";
        if (stop >= 0) {
            const auto& place = places[stops[stop]];
            label = place.name + (place.key == "library" ? L"停留 · 馆内路径未知" : L"停留 · 路段分开显示");
        }
        d.text(label, {left + 60, bar.y + 3, w - 138, 24}, 12.6, Body, true);
        d.text(to_wstring(int(round(play * 100))) + L"%", {left + w - 77, bar.y + 3, 58, 24}, 12.7, Blue, true,
               2);
        Box seek{left + 62, bar.y + 28, w - 84, 21};
        d.rect({seek.x, seek.y + 8, seek.w, 5}, BlueIce, 2.5);
        d.rect({seek.x, seek.y + 8, seek.w * play, 5}, Blue, 2.5);
        d.disk({seek.x + seek.w * play, seek.y + 10.5}, 6.5, Blue, Paper, 1.7);
        hot(seek, Action::Seek);
        return;
    }
    if (indoor || mode == Mode::Route) {
        auto note = mode == Mode::Route                          ? L"选取至少两处地点即可回放"
                    : selected.level >= 1 && selected.level <= 4 ? L"馆内分区示意 · 选择标签查看记录"
                                                                 : L"点选楼板查看分区 · 层间距为示意";
        d.rect({19, y - 16, 253, 35}, 0xF3FFFFFF, 10);
        d.text(note, {29, y - 16, 233, 35}, 12.4, Body, false, 1);
        return;
    }
    bool heat = mode == Mode::Heat;
    d.rect({19, y - 17, heat ? 240. : 246., 37}, 0xF9FFFFFF, 9, 0x489DB8B9);
    if (!heat) {
        d.disk({38, y + 1.5}, 5.1, Teal);
        d.rect({101, y - 3.5, 10, 10}, Orange, 2.6);
        d.disk({176, y + 1.5}, 5.1, 0xFF384963);
        d.text(L"招领", {51, y - 16, 44, 35}, 13, Body);
        d.text(L"寻物", {119, y - 16, 44, 35}, 13, Body);
        d.text(L"两者都有", {188, y - 16, 68, 35}, 13, Body);
    } else {
        for (int i = 0; i < 3; ++i) {
            d.disk({38 + i * 71., y + 1.5}, 5.5, array<Ink, 3>{0xFFF5B652, 0xFFEF8641, 0xFFD35030}[i]);
            d.text(array<wstring, 3>{L"1 条", L"2 条", L"3 条及以上"}[i], {50 + i * 71., y - 16, 70, 35}, 12.6,
                   Body);
        }
    }
    if (mapW() > 806)
        d.text(L"校园示意图  ·  无测绘比例", {mapW() - 292, height - 57, 206, 35}, 12, Body, false, 2);
}

void Frame::mapTools(Draw& d) {
    Box sb{20, top + 20, 302, 46};
    drawTile(d, toolCache[0], int(GetFocus() == &searchBox), sb.pad(9), [&](Draw& canvas) {
        canvas.shadow(sb, 12);
        canvas.rect(sb, Paper, 12, GetFocus() == &searchBox ? Teal : 0x2D96AAAA);
        canvas.icon(Icon::Search, {42, top + 43}, Muted, 21);
        if (snapshot)
            canvas.text(query.empty() ? L"搜索地点、楼层或物品" : query, {63, top + 21, 221, 43}, 14.3, Muted);
        if (!query.empty())
            button(canvas, {285, top + 25, 32, 36}, Action::ClearSearch, 0, L"", 0, Muted, 13, false,
                   Icon::Cross);
    });
    Box view{mapW() - 126, top + 20, 106, 42};
    drawTile(d, toolCache[1], int(flat), view.pad(9), [&](Draw& canvas) {
        canvas.shadow(view, 11);
        canvas.rect(view, Paper, 11);
        button(canvas, {view.x + 4, view.y + 4, 48, 34}, Action::View2, 0, L"2D", flat ? Pine : Paper,
               flat ? Paper : Body, 14, true);
        button(canvas, {view.x + 54, view.y + 4, 48, 34}, Action::View3, 0, L"3D", flat ? Paper : Pine,
               flat ? Body : Paper, 14, true);
    });
    double x = mapW() - 41, y = height - 260;
    Box tools{x - 21, y, 42, 239};
    drawTile(d, toolCache[2], int(showLabels), tools.pad(9), [&](Draw& canvas) {
        canvas.shadow(tools, 12);
        canvas.rect(tools, Paper, 12);
        canvas.text(L"N", {x - 12, y + 1, 24, 15}, 10.5, Body, true, 1);
        hot({x - 21, y, 42, 52}, Action::Compass);
        int index = 0;
        for (auto [actionId, icon] : array<pair<Action, Icon>, 4>{{{Action::ZoomIn, Icon::Plus},
                                                                   {Action::ZoomOut, Icon::Minus},
                                                                   {Action::Home, Icon::Fit},
                                                                   {Action::Labels, Icon::Eye}}}) {
            auto start = y + 54 + index * 46;
            canvas.path({{x - 11, start}, {x + 11, start}}, Border, .9);
            button(canvas, {x - 18, start + 4, 36, 38}, actionId, 0, L"", 0,
                   !showLabels && actionId == Action::Labels ? 0xFFB3C5BE : Body, 14, false, icon);
            ++index;
        }
    });
    Point compass{x, y + 29};
    double a = camera.yaw * numbers::pi / 180.;
    auto needle = [&](double r, double s) {
        return compass + Point{cos(a) * r + sin(a) * s, sin(a) * r - cos(a) * s};
    };
    d.fill({needle(0, 13), needle(-5.6, -1), needle(5.6, -1)}, 0xFFD4573D);
    d.fill({needle(0, -13), needle(-5.6, -1), needle(5.6, -1)}, 0xFF628387);
    legend(d);
    wstring hint = message;
    if (hint.empty()) {
        if (adding)
            hint = L"点选建筑或附近地点，继续发布";
        else if (mode == Mode::Route && !demo && stops.empty())
            hint = L"在图上点选起点";
        else if (indoor && (selected.level == -1 || selected.level == 5 || selected.level == -2))
            hint = L"此处仅显示 1–4 层分层参照";
    }
    if (!hint.empty()) {
        double w = d.measure(hint, 13.4, true) + 36;
        Box prompt{mapW() * .5 - w * .5, top + 22 + (mapW() < w + 660 ? 56. : 0.), w, 40};
        d.rect(prompt, 0xF117393E, 12);
        d.text(hint, prompt, 13.4, Paper, true, 1);
    }
    if (help) {
        double left = mapW() * .5 - 201, upper = top + mapH() * .5 - 160;
        d.shadow({left, upper, 402, 320}, 16);
        d.rect({left, upper, 402, 320}, Paper, 16);
        d.text(L"地图操作", {left + 24, upper + 17, 277, 34}, 20, Deep, true);
        button(d, {left + 346, upper + 15, 36, 36}, Action::Hint, 0, L"", Mist, Body, 13, false, Icon::Cross);
        const vector<pair<wstring, wstring>> lines = {{L"左键单击 / 拖动", L"选择地点 / 平移地图"},
                                                      {L"右键拖动 / 滚轮", L"旋转视角 / 缩放"},
                                                      {L"Ctrl + F", L"搜索地点或物品"},
                                                      {L"2 / 3 / Home", L"俯视 / 三维 / 还原视角"},
                                                      {L"L / R / 空格", L"图书馆 / 路线 / 播放暂停"},
                                                      {L"Esc", L"返回上一级或取消操作"}};
        for (auto& [title, value] : lines) {
            upper += 35;
            d.text(title, {left + 25, upper + 24, 154, 35}, 13.5, Teal, true);
            d.text(value, {left + 180, upper + 24, 211, 35}, 13.5, Body);
        }
        d.text(L"Ctrl + N 发布线索，F5 刷新。点「我的」处理交接。", {left + 25, upper + 64, 355, 31}, 13,
               Muted);
    }
}
} // namespace trace
