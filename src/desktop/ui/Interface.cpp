#include "Frame.h"
#include <numeric>
#include "Sheet.h"

using namespace std;
namespace trace {
void Frame::hot(Box b, Action a, int arg) {
    hits.push_back({a, arg, b});
}

void Frame::button(Draw& d, Box b, Action a, int arg, const wstring& title, Ink bg, Ink fg, double font,
                   bool bold, Icon icon) {
    if (bg) d.rect(b, bg, min(9., b.h * .34));
    if (b.has(mouse)) d.rect(b, bg == Pine ? 0x28FFFFFF : 0x11094F52, min(9., b.h * .34));
    bool hasIcon = icon != Icon::Home;
    double x = b.x;
    if (hasIcon) {
        double shift = title.empty() ? 0 : (d.measure(title, font, bold) + 7) * .5;
        d.icon(icon, {b.center().x - shift, b.center().y}, fg, min(19., b.h * .63));
        x += 22;
    }
    d.text(title, {x, b.y - .3, b.w - (x - b.x), b.h}, font, fg, bold, 1);
    hot(b, a, arg);
}

void Frame::segments(Draw& d, Box b, Action a, int current, const vector<wstring>& titles) {
    d.rect(b, Mist, 10);
    double step = (b.w - 6) / double(titles.size());
    for (int i = 0; i < int(titles.size()); ++i) {
        Box cell{b.x + 3 + step * i, b.y + 3, step, b.h - 6};
        bool selectedCell = current == i;
        if (selectedCell) d.rect(cell, Paper, 7, Border, .85);
        button(d, cell, a, i, titles[i], 0, selectedCell ? Pine : Muted, 13, selectedCell);
    }
}

void Frame::header(Draw& d) {
    d.rect({0, 0, width, top}, Paper);
    d.rect({0, top - 1, width, 1}, Border);
    d.logo({41, 35});
    d.text(L"拾迹", {71, 8, 65, 49}, 24, Pine, true);
    d.rect({140, 21, 1, 28}, Border);
    d.text(L"北京工业大学", {157, 10, 115, 27}, 15, Deep, true);
    d.text(L"平乐园校区", {157, 34, 110, 24}, 12.5, Muted);
    hot({15, 9, 242, 51}, Action::Browse);
    double start = std::clamp(width * .5 - 206, 264., width - 728);
    auto tab = [&](int i, Mode id, Action cmd, Icon icon, const wstring& title) {
        Box b{start + 124 * i, 14, 116, 42};
        bool active = mode == id && hub == Hub::Campus;
        button(d, b, cmd, 0, title, active ? Mint : 0, active ? Pine : Body, 15, active, icon);
    };
    tab(0, Mode::Browse, Action::Browse, Icon::Map, L"校园地图");
    tab(1, Mode::Route, Action::Route, Icon::Route, L"沿途寻物");
    tab(2, Mode::Heat, Action::Heat, Icon::Bars, L"线索分布");
    auto use = workspace->mode();
    bool practice = use == ModeOfUse::Practice;
    auto badge = practice                    ? L"体验中"
                 : use == ModeOfUse::Local   ? L"本机"
                 : use == ModeOfUse::Hosting ? L"共享中"
                                             : L"已连接";
    button(d, {width - 355, 17, 38, 36}, Action::Hint, 0, L"?", 0, Body, 16, true);
    button(d, {width - 314, 17, 79, 36}, Action::Connect, 0, badge, practice ? Peach : Mist,
           practice ? Orange : Pine, 13, true, Icon::Down);
    button(d, {width - 227, 17, 83, 36}, Action::Account, 0, data.me.id ? L"我的" : L"登录",
           hub != Hub::Campus ? Mint : 0, Pine, 14, true, Icon::Account);
    if (unread > 0) d.disk({width - 151, 21}, 4.7, Orange, Paper, 1.1);
    button(d, {width - 133, 15, 114, 41}, adding ? Action::PinCancel : Action::Add, 0,
           adding ? L"取消发布" : L"发布线索", Pine, Paper, 14, true, adding ? Icon::Cross : Icon::Plus);
}

void Frame::routePanel(Draw& d, double& y) {
    const double left = mapW() + 22, w = panel - 44;
    d.text(L"沿途寻物", {left, y, w - 86, 29}, 21, Deep, true);
    if (!stops.empty()) button(d, {left + w - 64, y, 64, 28}, Action::ClearStops, 0, L"清空", Mist, Body, 13);
    y += 34;
    d.text(demo ? L"示例路线 · 清空后可自己选点" : L"依次点选经过的地点，最多 6 处", {left, y, w, 21}, 12.8,
           Muted);
    y += 29;
    if (stops.empty()) {
        button(d, {left, y, w, 38}, Action::DemoStops, 0, L"载入示例路线", BlueIce, Blue, 14, true);
        y += 46;
    }
    for (int i = 0; i < int(stops.size()); ++i) {
        double step = height < 765 ? 26 : 31;
        Box row{left, y, w, step};
        if (row.has(mouse)) d.rect(row, BlueIce, 6);
        if (i + 1 < int(stops.size()))
            d.path({{left + 11, y + step * .5}, {left + 11, y + step * 1.5}}, 0xFF9BB7F7, 2);
        d.disk({left + 11, y + step * .5}, 10, Blue);
        d.text(to_wstring(i + 1), {left + 1, y - .6, 20, step}, 12.3, Paper, true, 1);
        d.text(places[stops[i]].name, {left + 34, y, w - 72, step}, 14, Body, true);
        hot({left, y, w - 34, step}, Action::Locate, stops[i]);
        button(d, {left + w - 27, y + 1, 26, step - 2}, Action::RemoveStop, i, L"", 0, Muted, 13, false,
               Icon::Cross);
        y += step;
    }
    y += 9;
    segments(d, {left, y, w, 34}, Action::Radius, radius, {L"仅停留点", L"沿途", L"扩大范围"});
    y += 42;
}

void Frame::sidebar(Draw& d) {
    d.rect({mapW(), top, panel, mapH()}, Paper);
    d.rect({mapW(), top, 1, mapH()}, 0xFFD7E3E4);
    double x = mapW() + 22, y = top + 23, w = panel - 44;
    if (!query.empty()) {
        d.text(L"搜索结果", {x, y, w - 65, 32}, 21, Deep, true);
        button(d, {x + w - 59, y + 1, 59, 30}, Action::ClearSearch, 0, L"关闭", Mist, Body, 13);
        d.text(L"共 " + to_wstring(matches.size()) + L" 项", {x, y + 37, w, 24}, 13, Muted);
        listPanel(d, y + 75, height - 14);
        return;
    }
    if (adding) {
        d.text(L"选择发生地点", {x, y, w, 36}, 21, Deep, true);
        d.text(L"点选建筑、地图标签或搜索地点。", {x, y + 51, w, 25}, 14, Body);
        d.text(L"楼层和馆内分区可在下一步补充。", {x, y + 80, w, 25}, 14, Body);
        button(d, {x, y + 131, w, 42}, Action::PublishForm, 0, L"直接填写表单", Mint, Pine, 14, true,
               Icon::Plus);
        button(d, {x, y + 184, w, 39}, Action::PinCancel, 0, L"取消", Mist, Body);
        return;
    }
    if (detail >= 0) {
        detailPanel(d, y);
        return;
    }

    double end = height - 12;
    bool route = mode == Mode::Route;
    bool heat = mode == Mode::Heat;
    bool focused = !indoor && selected.place >= 0;
    if (route) {
        routePanel(d, y);
    } else if (indoor) {
        button(d, {x - 4, y - 4, 108, 29}, Action::Back, 0, L"返回校园", 0, Teal, 14, true, Icon::Back);
        y += 35;
        d.text(L"逸夫图书馆", {x, y, w - 55, 31}, 21, Deep, true);
        d.text(L"馆内", {x + w - 57, y + 2, 57, 28}, 13, Teal, true, 2);
        y += 42;
        double col = (w - 12) / 4;
        int i = 0;
        for (int f : {0, 1, 2, 3, 4, -1, 5, -2}) {
            Box cell{x + (i % 4) * (col + 4), y + (i / 4) * 38, col, 33};
            button(d, cell, Action::Floor, f,
                   f == 0    ? L"分层"
                   : f == -2 ? L"不详"
                             : levelName(f),
                   f == selected.level ? Pine : Mist, f == selected.level ? Paper : Body, 13, true);
            ++i;
        }
        y += 80;
        if (selected.level >= 1 && selected.level <= 4) {
            if (selected.zone >= 0) {
                d.rect({x, y, w, 34}, Mint, 8);
                d.text(zones[selected.zone].name, {x + 10, y, w - 48, 34}, 13, Pine, true);
                button(d, {x + w - 34, y, 34, 34}, Action::Unselect, 0, L"", 0, Pine, 13, false, Icon::Cross);
            } else {
                button(d, {x, y, w, 34}, Action::AreaList, 0, areaList ? L"查看本层线索" : L"选择馆内区域",
                       Mint, Pine, 13, true, Icon::Layers);
            }
            y += 42;
        } else {
            auto note = selected.level == 0    ? L"点击楼板或层号进入，1–4 层有分区图"
                        : selected.level == -2 ? L"仅显示未注明楼层的馆内线索"
                                               : L"该层仅有局部资料，暂不绘制分区";
            d.text(note, {x, y, w, 22}, 12.3, Muted);
            y += 32;
        }
        if (areaList) {
            listPanel(d, y, height - 18);
            return;
        }
    } else if (focused) {
        int id = selected.place;
        button(d, {x - 4, y - 4, 109, 29}, Action::Unselect, 0, L"全部地点", 0, Teal, 14, true, Icon::Back);
        y += 36;
        d.text(places[id].name, {x, y, w - 32, 31}, 20, Deep, true);
        button(d, {x + w - 32, y - 1, 32, 32}, Action::Locate, id, L"", Mist, Teal, 15, true, Icon::Fit);
        y += 34;
        d.text(L"平乐园校区  /  " + places[id].group, {x, y, w, 21}, 13, Muted);
        y += 31;
        if (id == placeIndex("library")) {
            button(d, {x, y, w, 38}, Action::Library, 0, L"馆内分层", Pine, Paper, 14, true, Icon::Layers);
            y += 45;
        }
        button(d, {x, y, w, 36}, Action::AddStop, id, L"从这里开始回顾路线", BlueIce, Blue, 13, true,
               Icon::Route);
        y += 49;
    } else {
        d.text(heat ? L"线索分布" : L"校园线索", {x, y, w - 85, 31}, 21, Deep, true);
        d.text(to_wstring(shown.size()) + L" 条", {x + w - 78, y + 2, 78, 27}, 14, Muted, true, 2);
        y += 41;
        if (heat) {
            d.text(L"按地点汇总，颜色越深记录越多", {x, y, w, 22}, 13, Muted);
            y += 31;
        }
    }
    segments(d, {x, y, w, 36}, Action::FilterKind, kind, {L"全部", L"招领", L"寻物"});
    y += 46;
    d.icon(Icon::Clock, {x + 9, y + 13}, Muted, 15);
    for (int t = 0; t < 3; ++t) {
        button(d, {x + 21 + 47 * t, y, 45, 27}, Action::FilterTime, t,
               array<wstring, 3>{L"全天", L"上午", L"下午"}[t], t == period ? Mint : 0,
               t == period ? Pine : Muted, 12.4, t == period);
    }
    auto title = filtersSet()                   ? L"已筛选"
                 : (route || indoor || focused) ? to_wstring(shown.size()) + L" 条"
                                                : L"筛选";
    button(d, {x + w - 77, y, 77, 27}, Action::Filters, 0, title, filtersSet() ? BlueIce : Mist,
           filtersSet() ? Blue : Body, 12.5, true, Icon::Filter);
    y += 37;
    d.rect({x, y, w, 1}, Border);
    listPanel(d, y + 4, end);
}

void Frame::listPanel(Draw& d, double y, double end) {
    double left = mapW() + 22, w = panel - 44;
    bool findMode = !query.empty(), areas = !findMode && areaList;
    bool heat = !findMode && mode == Mode::Heat;
    vector<int> list;
    if (findMode) {
        for (int i = 0; i < int(matches.size()); ++i)
            list.push_back(i);
    } else if (areas) {
        for (int i = 0; i < int(zones.size()); ++i)
            if (zones[i].level == selected.level) list.push_back(i);
    } else if (heat) {
        for (int i = 0; i < int(totals.size()); ++i)
            if (totals[i]) list.push_back(i);
        stable_sort(list.begin(), list.end(), [&](int a, int b) { return totals[a] > totals[b]; });
    } else
        list = shown;
    double row = heat || areas ? 53 : height < 770 ? 59 : 69;
    int perPage = max(1, int((end - y - 42) / row));
    pages = max(1, (int(list.size()) + perPage - 1) / perPage);
    page = clamp(page, 0, pages - 1);
    if (list.empty()) {
        if (!findMode && !areas && !heat && !indoor && mode == Mode::Browse && selected.place < 0 &&
            records.empty() && !filtersSet() && !kind && !period) {
            double py = y + std::clamp((end - y - 282.) * .42, 28., 92.);
            auto mid = left + w / 2;
            d.disk({mid, py + 19}, 29, Mint);
            d.icon(Icon::Pin, {mid, py + 19}, Teal, 30);
            d.text(L"还没有公开线索", {left, py + 62, w, 32}, 18, Deep, true, 1);
            d.text(L"选一个地点，发布寻物或招领", {left, py + 102, w, 25}, 13, Muted, false, 1);
            button(d, {left + 5, py + 150, w - 10, 42}, Action::Add, 0, L"发布第一条线索", Pine, Paper, 14,
                   true, Icon::Plus);
            if (workspace->mode() == ModeOfUse::Local)
                button(d, {left + 5, py + 202, w - 10, 42}, Action::Practice, 0, L"体验多账号演示", Mint, Pine,
                       14, true, Icon::Play);
            button(d, {left + 5, py + 257, w - 10, 34}, Action::Connect, 0, L"局域网协作", 0, Body, 13, false,
                   Icon::Route);
            return;
        }
        if (end - y < 113) {
            d.text(L"当前范围暂无记录", {left, y + 4, w, 35}, 14, Muted, false, 1);
            return;
        }
        double mid = min(end - 62, y + 90);
        d.disk({left + w / 2, mid - 19}, 21, Mist);
        d.icon(Icon::Search, {left + w / 2, mid - 19}, Muted, 22);
        bool needsStops = mode == Mode::Route && stops.empty() && !findMode;
        wstring title = findMode ? L"未找到匹配项" : needsStops ? L"先选择经过的地点" : L"当前范围暂无记录";
        auto tip = findMode     ? L"可以试试“三教”或“期刊阅览区”"
                   : needsStops ? L"也可以搜索地点加入路线"
                                : L"试试切换时间、类型或范围";
        d.text(title, {left, mid + 10, w, 26}, 15, Body, true, 1);
        d.text(tip, {left, mid + 38, w, 22}, 12, Muted, false, 1);
        return;
    }
    for (int j = page * perPage; j < min(int(list.size()), (page + 1) * perPage); ++j) {
        int i = list[j];
        Box item{left - 9, y + 1, w + 18, row - 2};
        bool active = item.has(mouse);
        if (active) d.rect(item, Mist, 10);
        if (heat || areas) {
            int count = heat ? totals[i] : int(count_if(shown.begin(), shown.end(), [&](int index) {
                return records[index].zone == i;
            }));
            auto title = heat ? places[i].name : zones[i].name;
            d.text(title, {left, y, w - 72, row - 8}, 14.5, Body, true);
            d.text(to_wstring(count) + L" 条", {left + w - 63, y, 63, row - 8}, 13, Body, false, 2);
            double maxTotal = heat ? double(totals[list.front()]) : 4.;
            d.rect({left, y + row - 10, w, 4}, Mist, 2);
            d.rect({left, y + row - 10, w * min(1., count / maxTotal), 4},
                   heat ? (count >= 3   ? 0xFFD35030
                           : count >= 2 ? 0xFFEF8641
                                        : 0xFFF5B652)
                        : Teal,
                   2);
            hot(item, heat ? Action::Locate : Action::Zone, i);
        } else if (findMode) {
            auto& result = matches[i];
            d.disk({left + 18, y + row / 2}, 17, Mist);
            d.icon(result.level ? Icon::Layers : Icon::Building, {left + 18, y + row * .5}, Teal);
            auto subtitle = result.level ? L"逸夫图书馆 · " + levelName(result.level)
                            : result.label == places[result.place].name ? places[result.place].group
                                                                        : places[result.place].name;
            if (result.record >= 0)
                subtitle = dateTime(records[result.record].at()).substr(5) + L" · " + subtitle;
            d.text(result.label, {left + 49, y + row * .5 - 24, w - 74, 24}, 14.7, Deep, true);
            d.text(subtitle, {left + 49, y + row * .5 + 1, w - 74, 21}, 12.8, Muted);
            d.icon(mode == Mode::Route ? Icon::Plus : Icon::Arrow, {left + w - 9, y + row * .5}, Muted, 16);
            hot(item, Action::Result, i);
        } else {
            auto& rec = records[i];
            bool found = rec.kind == 1;
            Ink accent = found ? Teal : Orange;
            Box label{left, y + row * .5 - 13, 42, 26};
            d.rect(label, found ? Mint : Peach, 7);
            d.text(found ? L"招领" : L"寻物", label, 12.4, accent, true, 1);
            d.text(rec.item, {left + 54, y + row * .5 - 24, w - 108, 25}, 14.7, Deep, true);
            auto where = positionText(rec);
            if (indoor && rec.zone >= 0) where = levelName(rec.level) + L" · " + zones[rec.zone].name;
            d.text(where, {left + 54, y + row * .5 + 1, w - 103, 22}, 12.6, Muted);
            d.text(clockText(rec.minutes), {left + w - 51, y + row * .5 - 23, 51, 24}, 12.6, Muted, false, 2);
            d.text(dateText(rec.day).substr(5), {left + w - 52, y + row * .5 + 1, 52, 20}, 11.9, Muted, false,
                   2);
            if (!active) d.rect({left, y + row - 1, w, .8}, 0xFFEBF1F0);
            hot(item, Action::Record, i);
        }
        y += row;
    }
    if (pages > 1) {
        double fy = min(end - 34, y + 12);
        button(d, {left, fy, 74, 32}, Action::Prev, 0, L"上一页", page ? Mist : 0, page ? Body : 0xFFADBDBC,
               13);
        d.text(to_wstring(page + 1) + L"  /  " + to_wstring(pages), {left + 78, fy, w - 156, 32}, 13, Body,
               false, 1);
        button(d, {left + w - 74, fy, 74, 32}, Action::Next, 0, L"下一页", page + 1 < pages ? Mist : 0,
               page + 1 < pages ? Body : 0xFFADBDBC, 13);
    }
}

} // namespace trace
