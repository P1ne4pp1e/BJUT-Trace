#include "Map.h"
#include <iostream>
#include <stdexcept>

using namespace std;
using namespace trace;

void check(bool condition, const char* scenario) {
    if (!condition) throw runtime_error(scenario);
    cout << "PASS  " << scenario << '\n';
}

int mapTests() try {
    Network net;
    int west = placeIndex("gate_west_e"), east = placeIndex("gate_w");
    int library = placeIndex("library"), field = placeIndex("field_s");
    int t1 = placeIndex("t1"), t3 = placeIndex("t3");
    check(places.size() == 77, "77 mapped places");
    check(zones.size() == 26, "26 identifiable indoor zones");
    check(net.route(west, east).empty(), "never imply a street crossing");
    check(net.route(east, t1).size() >= 2, "west gate to classroom");
    check(net.route(t1, library).size() >= 2, "classroom to library");
    check(net.route(library, library).size() == 1, "retained identical first/last point");
    check(net.route(library, field).front().x == 625 || net.route(library, field).front().x == 622,
          "library access is on the network");
    int dining = placeIndex("olympic_dining");
    const vector<vector<Point>> legs{net.route(t1, library), net.route(library, dining),
                                     net.route(dining, field)};
    check(distance(playback(legs, 0).point, legs.front().front()) < 1e-6, "start at first access");
    check(playback(legs, .4).stop == 1, "dwell in library between two outdoor paths");
    check(playback(legs, .79).stop == 2, "dwell at the dining hall");
    check(distance(playback(legs, 1).point, legs.back().back()) < 1e-6, "finish at last access");
    check(!playback({}, .5).moving, "no cursor for empty route");
    check(playback({{{2, 3}}, {{2, 3}}}, .5).moving, "shared point has a stable cursor");
    check(playback({{{2, 3}}, {{7, 2}}}, .5).stop == 1, "different accesses, zero outdoor distance");
    check(playback({{{2, 1}, {2, 3}}, {{2, 3}, {2, 5}}}, .5).moving, "joined paths need no dwell");
    check(readTime(L"09:45") == 585 && readTime(L"23:59") == 1439, "local pin times");
    check(readTime(L"00:00") == 0 && readTime(L"24:00") == -1, "time boundaries");
    check(readTime(L"1:103") < 0 && readTime(L"14:60") < 0 && readTime(L"0a:00") < 0, "invalid pin times");
    for (size_t i = 0; i < places.size(); ++i) {
        bool across = places[i].center.x < 334;
        if (net.route(library, int(i)).empty() != across) throw runtime_error("access mismatch");
    }
    check(true, "both campus blocks behave consistently");
    check(search(L"3教").front().place == t3, "classroom numeric alias");
    check(search(L"  图书 馆 ").front().place == library, "normalized search");
    check(search(L"图书馆南门").front().place == library, "south library entrance");
    check(search(L"南门").front().place == placeIndex("gate_s"), "south campus entrance first");
    check(search(L"操场").size() == 2, "ambiguous sports fields");
    check(search(L"期刊阅览").front().level == 3, "search inside the library");
    check(search(L"研讨室").size() >= 3, "seminar room ambiguity");
    check(search(L"旧图书馆").empty(), "no invented alias");
    check(search(L"xxx不存在").empty(), "empty search");
    check(search(L"北区食堂").front().place == placeIndex("service"), "dining hall alias");
    check(distanceTo({3, 4}, {0, 0}, {0, 0}) == 5, "collapsed segment");
    check(distanceTo({4, 2}, {0, 0}, {3, 0}) > 2, "point past segment endpoint");
    check(distanceTo({3, 4}, {0, 0}, {8, 0}) == 4, "perpendicular distance");
    auto data = sampleRecords();
    auto all = visibleRecords(data, Filter{}, {}, net);
    check(all.size() == data.size(), "unfiltered reports");
    Filter f;
    f.kind = 1;
    f.level = 2;
    f.place = library;
    auto ids = visibleRecords(data, f, {}, net);
    check(!ids.empty(), "known floor matches");
    for (int i : ids)
        if (data[i].level != 2 || data[i].place != library || data[i].kind != 1)
            throw runtime_error("floor/filter leak");
    f.level = -2;
    check(!visibleRecords(data, f, {}, net).empty(), "unknown floor can be inspected separately");
    f = {};
    f.along = true;
    check(visibleRecords(data, f, {}, net).empty(), "empty route never suggests global matches");
    f.radius = 0;
    auto along = visibleRecords(data, f, {t1, library}, net);
    check(along.size() < data.size() && !along.empty(), "filter by visited places");
    f.radius = 120;
    auto around = visibleRecords(data, f, {t1, library}, net);
    check(around.size() >= along.size(), "wider search includes exact stops");
    check(!onCampus({330, 410}) && onCampus({620, 777}), "road gap and library footprint");
    for (auto angle : {-35., 0., 30., 148.}) {
        Camera cam{{830, 705}, 0, angle, 55, .86};
        Point p{689, 561};
        auto q = cam.screen(p, 0);
        check(distance(p, cam.ground(q)) < .001, "round-trip projection");
    }
    return 0;
} catch (const exception& e) {
    cerr << "FAIL  " << e.what() << '\n';
    return 1;
}
