#include "Test.h"
#include "storage/Session.h"
#include "domain/Matching.h"
#include "domain/Report.h"
#include <chrono>
#include <fstream>
#include <algorithm>
#include <numeric>
#include <iomanip>

using namespace std;
using namespace trace;
namespace {
template <class F> void measure(ostream& log, const char* name, int samples, F task) {
    using Clock = chrono::steady_clock;
    vector<double> ms;
    task();
    for (int i = 0; i < samples; ++i) {
        auto start = Clock::now();
        task();
        ms.push_back(chrono::duration<double, milli>(Clock::now() - start).count());
    }
    sort(ms.begin(), ms.end());
    log << name << ',' << samples << ',' << accumulate(ms.begin(), ms.end(), 0.) / samples << ','
        << ms[samples / 2] << ',' << ms[samples * 95 / 100] << '\n';
}
} // namespace

// 数据由正式业务接口写入临时库，每轮结果都要正确，不能仅测一个空循环。
void measureData() {
    TempDatabase data;
    Session owner(data.path);
    owner.submit(SignUp{L"finder", L"拾取人", L"test12345"});
    Session student(data.path);
    student.submit(SignUp{L"student", L"失主", L"test67890"});
    Record p;
    p.day = today() - 1;
    p.kind = 1;
    p.minutes = 680;
    p.category = L"电子数码";
    p.color = L"白色";
    p.description = L"在一楼发现，请说明外壳上的图案。";
    constexpr int n = 1500;
    for (int i = 0; i < n; ++i) {
        p.item = i % 2 ? L"白色无线耳机" : L"充电宝";
        p.place = i % int(places.size());
        owner.submit(SavePost{p});
    }
    Record lost;
    lost.day = p.day;
    lost.minutes = 630;
    lost.kind = 2;
    lost.item = L"蓝牙耳机";
    lost.category = p.category;
    lost.color = p.color;
    lost.place = placeIndex("t1");
    lost.route = {lost.place, placeIndex("library"), placeIndex("olympic_dining"), placeIndex("field_s")};
    int lostId = student.submit(SavePost{lost});
    auto dataSet = student.snapshot();
    expect(dataSet.records.size() == n + 1 && dataSet.records.back().id == lostId,
           "load test publishes 1501 items");
    lost = dataSet.records.back();
    ofstream log("data.csv");
    if (!log) throw runtime_error("cannot write data.csv");
    log << "operation,samples,mean_ms,p50_ms,p95_ms\n" << fixed << setprecision(4);
    Network network;
    measure(log, "snapshot", 25, [&] {
        if (student.snapshot().records.size() != n + 1) throw runtime_error("missing posts");
    });
    measure(log, "unchanged", 200, [&] {
        auto idle = student.snapshot(dataSet.revision);
        if (idle.revision != -1 || !idle.records.empty()) throw runtime_error("idle read returns posts");
    });
    Filter f;
    f.item = L"AirPods";
    measure(log, "keyword", 50, [&] {
        if (visibleRecords(dataSet.records, f, {}, network).size() != n / 2 + 1)
            throw runtime_error("bad keyword result");
    });
    f.item.clear();
    f.along = true;
    measure(log, "route", 50, [&] {
        auto along = visibleRecords(dataSet.records, f, lost.route, network);
        if (along.empty() || along.size() >= n) throw runtime_error("bad corridor result");
    });
    measure(log, "rank", 50, [&] {
        auto items = rankMatches(lost, dataSet.records, network);
        if (items.size() != 12 || items.front().score < 80) throw runtime_error("bad ranking");
    });
    measure(log, "statistics", 50, [&] {
        if (statistics(dataSet.records).open != n + 1) throw runtime_error("bad stats");
    });
    log.close();
    expect(bool(log), "data benchmark measured five query types and idle checks");
}
